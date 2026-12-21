// xr_input.cpp — M3 Touch controller input seam (see xr_input.h).
#include "linkpoint_oculus/xr_input.h"

#include <cmath>

namespace lpoculus {

namespace {

bool finite_pose_numbers(const ControllerPose& pose) {
    return finite3(pose.position) && std::isfinite(pose.orientation[0]) &&
           std::isfinite(pose.orientation[1]) &&
           std::isfinite(pose.orientation[2]) &&
           std::isfinite(pose.orientation[3]);
}

uint32_t legal_buttons(int hand) {
    return hand == kLeftHand ? kLeftHandButtons : kRightHandButtons;
}

}  // namespace

bool valid_controller_pose(const ControllerPose& pose) {
    if (!finite_pose_numbers(pose)) return false;
    // Tracked without valid is impossible under OpenXR — refuse it
    // rather than letting a caller trust a pose the runtime never
    // actually located.
    if (pose.position_tracked && !pose.position_valid) return false;
    if (pose.orientation_tracked && !pose.orientation_valid) return false;
    return true;
}

bool valid_controller_state(int hand, const ControllerState& state) {
    if (hand != kLeftHand && hand != kRightHand) return false;
    if (!valid_controller_pose(state.pose)) return false;
    if (!std::isfinite(state.thumbstick_x) || !std::isfinite(state.thumbstick_y) ||
        !std::isfinite(state.trigger) || !std::isfinite(state.squeeze))
        return false;
    if (state.thumbstick_x < -1.0 || state.thumbstick_x > 1.0 ||
        state.thumbstick_y < -1.0 || state.thumbstick_y > 1.0)
        return false;
    if (state.trigger < 0.0 || state.trigger > 1.0 || state.squeeze < 0.0 ||
        state.squeeze > 1.0)
        return false;
    // No button bits outside this hand's legal set.
    if ((state.buttons_down & ~legal_buttons(hand)) != 0) return false;
    return true;
}

bool apply_deadzone(double x, double y, double deadzone, double out[2]) {
    if (!out) return false;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(deadzone)) return false;
    if (deadzone < 0.0 || deadzone >= 0.9) return false;
    const double mag = std::hypot(x, y);
    if (mag < deadzone || mag == 0.0) {
        out[0] = 0.0;
        out[1] = 0.0;
        return true;
    }
    // Rescale so full deflection still reads as 1.0; direction kept.
    const double scaled = (mag - deadzone) / (1.0 - deadzone);
    out[0] = (x / mag) * scaled;
    out[1] = (y / mag) * scaled;
    return true;
}

bool aim_ray(const ControllerPose& pose, double origin[3], double direction[3]) {
    if (!origin || !direction) return false;
    if (!pose.position_valid || !pose.orientation_valid) return false;
    if (!finite_pose_numbers(pose)) return false;
    const double kForward[3] = {1.0, 0.0, 0.0};
    if (!rotate_vector(pose.orientation, kForward, direction)) return false;
    origin[0] = pose.position[0];
    origin[1] = pose.position[1];
    origin[2] = pose.position[2];
    return true;
}

bool valid_input_config(const InputConfig& cfg) {
    if (!std::isfinite(cfg.deadzone) || !std::isfinite(cfg.snap_turn_degrees) ||
        !std::isfinite(cfg.snap_turn_threshold) ||
        !std::isfinite(cfg.teleport_squeeze_threshold))
        return false;
    if (cfg.deadzone < 0.0 || cfg.deadzone >= 0.9) return false;
    if (cfg.snap_turn_degrees <= 0.0 || cfg.snap_turn_degrees > 180.0) return false;
    if (cfg.snap_turn_threshold <= 0.0 || cfg.snap_turn_threshold > 1.0) return false;
    if (cfg.teleport_squeeze_threshold < 0.0 ||
        cfg.teleport_squeeze_threshold > 1.0)
        return false;
    return true;
}

const char* InputSession::state_name(InputState s) {
    switch (s) {
        case InputState::kIdle: return "IDLE";
        case InputState::kSyncing: return "SYNCING";
    }
    return "UNKNOWN";
}

const FinishedControllerState& InputSession::controller(int hand) const {
    static const FinishedControllerState kDefault{};
    if (hand != kLeftHand && hand != kRightHand) return kDefault;
    return finished_[hand];
}

bool InputSession::begin_frame() {
    if (state_ != InputState::kIdle) {
        last_error_ = "begin_frame called while not IDLE";
        return false;
    }
    if (!valid_input_config(config_)) {
        last_error_ = "begin_frame refused: invalid input config";
        return false;
    }
    state_ = InputState::kSyncing;
    pending_updated_[0] = false;
    pending_updated_[1] = false;
    return true;
}

bool InputSession::update_controller(int hand, const ControllerState& state) {
    if (state_ != InputState::kSyncing) {
        last_error_ = "update_controller called before begin_frame";
        return false;
    }
    if (hand != kLeftHand && hand != kRightHand) {
        last_error_ = "update_controller called with a bad hand";
        return false;
    }
    if (pending_updated_[hand]) {
        last_error_ = "update_controller called twice for one hand in a frame";
        return false;
    }
    if (!valid_controller_state(hand, state)) {
        last_error_ = "update_controller refused: invalid controller state";
        return false;
    }
    pending_[hand] = state;
    pending_updated_[hand] = true;
    return true;
}

bool InputSession::end_frame() {
    if (state_ != InputState::kSyncing) {
        last_error_ = "end_frame called before begin_frame";
        return false;
    }
    if (!pending_updated_[kLeftHand] || !pending_updated_[kRightHand]) {
        last_error_ = "end_frame called before both hands updated";
        return false;
    }

    // Button edges, per hand, against the previous finished frame.
    for (int hand = 0; hand < 2; ++hand) {
        const uint32_t prev = finished_[hand].raw.buttons_down;
        const uint32_t now = pending_[hand].buttons_down;
        finished_[hand].raw = pending_[hand];
        finished_[hand].pressed = now & ~prev;
        finished_[hand].released = ~now & prev;
    }

    // Locomotion intent from the finished frame.
    LocomotionIntent intent{};
    double left_stick[2] = {0.0, 0.0};
    double right_stick[2] = {0.0, 0.0};
    // Validated states + a validated config, so these cannot fail;
    // a failure here would still leave a zero intent, never a guess.
    if (apply_deadzone(finished_[kLeftHand].raw.thumbstick_x,
                       finished_[kLeftHand].raw.thumbstick_y, config_.deadzone,
                       left_stick)) {
        intent.move_strafe = left_stick[0];
        intent.move_forward = left_stick[1];
    }
    if (apply_deadzone(finished_[kRightHand].raw.thumbstick_x,
                       finished_[kRightHand].raw.thumbstick_y, config_.deadzone,
                       right_stick)) {
        const double rx = right_stick[0];
        if (rx >= config_.snap_turn_threshold) {
            if (!snap_held_) {
                intent.snap_turn_steps = 1;
                snap_held_ = true;
            }
        } else if (rx <= -config_.snap_turn_threshold) {
            if (!snap_held_) {
                intent.snap_turn_steps = -1;
                snap_held_ = true;
            }
        } else {
            snap_held_ = false;
        }
    }
    intent.snap_turn_degrees =
        intent.snap_turn_steps * config_.snap_turn_degrees;

    const double squeeze_threshold = config_.teleport_squeeze_threshold;
    const bool left_armed =
        finished_[kLeftHand].raw.squeeze >= squeeze_threshold;
    const bool right_armed =
        finished_[kRightHand].raw.squeeze >= squeeze_threshold;
    intent.teleport_armed = left_armed || right_armed;
    // M19.39: name the armed hand for the landing
    // marker; both armed resolves to the left, the
    // firing hand's tie rule.
    intent.teleport_armed_hand =
        left_armed ? kLeftHand
                   : (right_armed ? kRightHand : -1);
    const bool left_fired =
        left_armed &&
        (finished_[kLeftHand].pressed & kButtonTrigger) != 0;
    const bool right_fired =
        right_armed &&
        (finished_[kRightHand].pressed & kButtonTrigger) != 0;
    intent.teleport_fired = left_fired || right_fired;
    // M19.32: name the firing hand for the aim ray;
    // both firing resolves to the left (see header).
    intent.teleport_hand =
        left_fired ? kLeftHand
                   : (right_fired ? kRightHand : -1);
    // M19.42: thumbstick-click press edge on either
    // hand requests a recenter; the edge (not the
    // held bit) is the gesture, so holding the click
    // resets once.
    intent.recenter_requested =
        (finished_[kLeftHand].pressed &
         kButtonThumbstick) != 0 ||
        (finished_[kRightHand].pressed &
         kButtonThumbstick) != 0;

    locomotion_ = intent;
    pending_updated_[0] = false;
    pending_updated_[1] = false;
    state_ = InputState::kIdle;
    ++frame_index_;
    return true;
}

bool InputSession::abort_frame() {
    if (state_ == InputState::kIdle) {
        last_error_ = "abort_frame called with no frame in progress";
        return false;
    }
    pending_updated_[0] = false;
    pending_updated_[1] = false;
    state_ = InputState::kIdle;
    return true;
}

}  // namespace lpoculus
