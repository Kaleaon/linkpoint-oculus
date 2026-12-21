// xr_input.h — M3 Touch controller input seam.
//
// The first M3 chunk: the controller action/pose state machine the
// shell must get right before any headset exists. This header is the
// half that IS provable on the Linux dev VM — the runtime-independent
// input logic:
//   * per-hand controller state: pose (position + orientation +
//     OpenXR space-location validity/tracking flags), thumbstick
//     axes, trigger + squeeze analog values, Touch button bits;
//   * radial deadzone on the thumbstick (rescaled, direction kept);
//   * the laser-pointer aim ray from a controller pose (origin =
//     position, direction = forward from the orientation, following
//     the xr_math seam: identity looks along +X, up +Z);
//   * pressed/released edge detection per button, per hand, from
//     one frame to the next;
//   * locomotion intent derived from the sticks: left stick moves
//     (forward = +Y, strafe = +X after the deadzone), right stick X
//     snap-turns in fixed steps (default 45 degrees) on a fresh
//     crossing past the threshold — holding the stick does NOT
//     repeat the turn — and a teleport gesture (squeeze held past
//     its threshold, trigger pressed) arms/fires per hand;
//   * InputSession: the per-frame call order as a state machine
//     (begin -> update each hand once -> end), mirroring the
//     FrameLoop pattern — the SDK build calls xrSyncActions at
//     begin_frame, feeds xrGetActionState*/xrLocateSpace reads
//     through update_controller, and reads the finished edges +
//     intent after end_frame.
// Nothing here calls OpenXR; the SDK build wires these helpers to
// the real xr* action calls, the stub build uses them only through
// the harness. There is no lp_xr_* input surface in linkpoint-base
// yet (the base seam covers the session graph only) — if base gains
// one, this seam is the shell side to wire to it; that is a
// follow-up, not a blocker, and no protocol is reimplemented here.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves the real action reads.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

// --- Hands ------------------------------------------------------------
// 0 = left Touch controller, 1 = right Touch controller.
inline constexpr int kLeftHand = 0;
inline constexpr int kRightHand = 1;

// --- Touch buttons ----------------------------------------------------
// Bitmask of buttons held down. A/B live on the right controller,
// X/Y on the left; thumbstick-click and trigger-click exist on both.
// A bit for the wrong hand is invalid input (see
// valid_controller_state) — the seam never silently accepts A on
// the left hand.
inline constexpr uint32_t kButtonA = 1u << 0;            // right only
inline constexpr uint32_t kButtonB = 1u << 1;            // right only
inline constexpr uint32_t kButtonX = 1u << 2;            // left only
inline constexpr uint32_t kButtonY = 1u << 3;            // left only
inline constexpr uint32_t kButtonThumbstick = 1u << 4;  // either hand
inline constexpr uint32_t kButtonTrigger = 1u << 5;     // either hand

inline constexpr uint32_t kLeftHandButtons =
    kButtonX | kButtonY | kButtonThumbstick | kButtonTrigger;
inline constexpr uint32_t kRightHandButtons =
    kButtonA | kButtonB | kButtonThumbstick | kButtonTrigger;

// --- Controller pose --------------------------------------------------
// Mirrors XrSpaceLocation flags: a pose is only usable when the
// matching *_valid flag is set, and a tracked flag must never be set
// without its valid flag (OpenXR guarantees valid when tracked).
struct ControllerPose {
    double position[3] = {0.0, 0.0, 0.0};
    double orientation[4] = {0.0, 0.0, 0.0, 1.0};
    bool position_valid = false;
    bool orientation_valid = false;
    bool position_tracked = false;
    bool orientation_tracked = false;
};

bool valid_controller_pose(const ControllerPose& pose);

// --- One frame of raw controller input --------------------------------
// Exactly what the SDK build reads per hand per frame: the pose from
// xrLocateSpace, the thumbstick axes and the trigger/squeeze analog
// values from xrGetActionStateFloat, and the button bits from
// xrGetActionStateBoolean. Thumbstick axes are -1..1, trigger and
// squeeze are 0..1. `buttons_down` carries only that hand's legal
// bits.
struct ControllerState {
    ControllerPose pose{};
    double thumbstick_x = 0.0;  // -1 (left) .. +1 (right)
    double thumbstick_y = 0.0;  // -1 (back) .. +1 (forward)
    double trigger = 0.0;       // 0 (released) .. 1 (fully pulled)
    double squeeze = 0.0;       // 0 (released) .. 1 (fully gripped)
    uint32_t buttons_down = 0;
};

// The finished per-frame state the shell reads after end_frame:
// the raw state plus this frame's button edges, computed against
// the previous finished frame. `pressed` / `released` are empty on
// the first frame (there is no previous frame to edge against).
struct FinishedControllerState {
    ControllerState raw{};
    uint32_t pressed = 0;
    uint32_t released = 0;
};

bool valid_controller_state(int hand, const ControllerState& state);

// --- Deadzone ---------------------------------------------------------
// Radial deadzone on a thumbstick: magnitude below `deadzone` reads
// as (0, 0); above it the magnitude is rescaled to
// (mag - deadzone) / (1 - deadzone) so full deflection still reads
// as 1. Direction is preserved. deadzone must be in [0, 0.9);
// a deadzone of 0 passes the stick through unchanged. Refuses
// non-finite input, NULL out, or an out-of-range deadzone.
bool apply_deadzone(double x, double y, double deadzone, double out[2]);

// --- Laser-pointer aim ray --------------------------------------------
// origin = pose position, direction = pose orientation applied to
// +X (the xr_math forward). Refuses a pose whose position or
// orientation is not valid, or NULL out — a ray from an untracked
// controller must never be guessed at.
bool aim_ray(const ControllerPose& pose, double origin[3], double direction[3]);

// --- Input tuning -----------------------------------------------------
struct InputConfig {
    double deadzone = 0.15;              // thumbstick radial deadzone
    double snap_turn_degrees = 45.0;     // degrees per snap-turn step
    double snap_turn_threshold = 0.7;    // |right stick X| to trigger
    double teleport_squeeze_threshold = 0.5;  // squeeze to arm teleport
};

// deadzone in [0, 0.9), snap_turn_degrees in (0, 180],
// snap_turn_threshold in (0, 1], teleport threshold in [0, 1].
bool valid_input_config(const InputConfig& cfg);

// --- Locomotion intent ------------------------------------------------
// What one finished frame means for movement. move_forward /
// move_strafe come from the LEFT thumbstick after the deadzone
// (forward = +Y, strafe = +X, both -1..1). snap_turn_steps is
// -1 / 0 / +1 from the RIGHT thumbstick X edge this frame and
// snap_turn_degrees is steps * config.snap_turn_degrees (0 when
// steps is 0). teleport_armed is true while either hand's squeeze
// is past the threshold; teleport_fired is true only on the frame
// a trigger press edge lands while that hand is armed.
// teleport_hand (M19.32) names the firing hand (kLeftHand /
// kRightHand) so the aim ray comes from the controller that
// fired; -1 when not fired. If both hands fire on the same
// frame the left hand wins — deterministic, and one teleport
// per frame either way. teleport_armed_hand (M19.39) names
// the squeeze-armed hand the same way (left wins when both
// are armed) so the landing marker previews the hand that
// would fire on a tie; -1 when neither hand is armed.
// recenter_requested (M19.42) is true only on the frame
// either hand's thumbstick-click press edge lands —
// the shell's reset-view gesture; holding the click
// never re-fires it.
struct LocomotionIntent {
    double move_forward = 0.0;
    double move_strafe = 0.0;
    int snap_turn_steps = 0;
    double snap_turn_degrees = 0.0;
    bool teleport_armed = false;
    bool teleport_fired = false;
    int teleport_hand = -1;
    int teleport_armed_hand = -1;
    bool recenter_requested = false;
};

// --- Per-frame input session ------------------------------------------
// Mirrors the OpenXR per-frame input order exactly:
//   begin_frame (xrSyncActions)
//     -> update_controller(left, ...) (xrLocateSpace + action reads)
//     -> update_controller(right, ...)
//     -> end_frame (edges + intent computed, frame counted)
// A call out of order returns false, leaves the state alone, and
// sets last_error. Updating the same hand twice in one frame is
// refused. end_frame() is the only path that increments
// frame_index(); abort_frame() abandons a frame in progress back
// to IDLE without counting it and without publishing its partial
// updates — the recovery path when a frame fails partway.
// controller(hand) / locomotion() return the last FINISHED frame;
// before the first finished frame they return the defaults
// (all-zero sticks, no buttons, no intent).
enum class InputState : int32_t {
    kIdle = 0,
    kSyncing = 1,
};

class InputSession {
public:
    explicit InputSession(const InputConfig& config = InputConfig())
        : config_(config) {}

    bool begin_frame();  // kIdle -> kSyncing
    // kSyncing only, each hand at most once per frame. Copies the
    // state; the caller's struct may go out of scope immediately.
    bool update_controller(int hand, const ControllerState& state);
    bool end_frame();    // kSyncing -> kIdle, both hands updated, frame_index++
    bool abort_frame();  // kSyncing -> kIdle, no count, partial updates dropped

    InputState state() const { return state_; }
    uint64_t frame_index() const { return frame_index_; }
    const FinishedControllerState& controller(int hand) const;
    const LocomotionIntent& locomotion() const { return locomotion_; }
    const InputConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* state_name(InputState s);

private:
    InputConfig config_;
    InputState state_ = InputState::kIdle;
    uint64_t frame_index_ = 0;
    std::string last_error_;

    // In-progress frame (kSyncing): one slot per hand.
    ControllerState pending_[2]{};
    bool pending_updated_[2] = {false, false};

    // Last finished frame.
    FinishedControllerState finished_[2]{};
    LocomotionIntent locomotion_{};

    // Snap-turn edge memory: whether the right stick is currently
    // held past the threshold (a held stick never re-triggers).
    bool snap_held_ = false;
};

}  // namespace lpoculus
