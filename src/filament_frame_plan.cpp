// filament_frame_plan.cpp — see filament_frame_plan.h.
#include "linkpoint_oculus/filament_frame_plan.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {
namespace {

constexpr double kHalfPi = 1.5707963267948966;

// Fixed 2-decimal formatting for summary offsets;
// -0.00 normalises to 0.00.
std::string format_fixed2(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    std::string out = buffer;
    if (out == "-0.00") out = "0.00";
    return out;
}

bool valid_fov(const FovMirror& fov) {
    const float angles[4] = {fov.angle_left, fov.angle_right,
                             fov.angle_down, fov.angle_up};
    for (float angle : angles) {
        if (!std::isfinite(angle) || angle <= -kHalfPi ||
            angle >= kHalfPi)
            return false;
    }
    return fov.angle_left < fov.angle_right &&
           fov.angle_down < fov.angle_up;
}

}  // namespace

FilamentCameraPosePlan build_filament_camera_pose_plan(
    const PoseMirror& pose) {
    FilamentCameraPosePlan plan;
    const double position[3] = {pose.position.x,
                                pose.position.y,
                                pose.position.z};
    const double quat[4] = {pose.orientation.x,
                            pose.orientation.y,
                            pose.orientation.z,
                            pose.orientation.w};
    for (double value : position) {
        if (!std::isfinite(value)) {
            plan.blockers.push_back(
                "located view position is not finite");
            break;
        }
    }
    bool quat_finite = true;
    for (double value : quat) {
        if (!std::isfinite(value)) quat_finite = false;
    }
    if (!quat_finite) {
        plan.blockers.push_back(
            "located view orientation is not finite");
        return plan;
    }
    const double norm = std::sqrt(quat[0] * quat[0] +
                                  quat[1] * quat[1] +
                                  quat[2] * quat[2] +
                                  quat[3] * quat[3]);
    if (norm < 0.9 || norm > 1.1) {
        plan.blockers.push_back(
            "located view orientation norm " +
            std::to_string(norm) +
            " is not a unit quaternion");
        return plan;
    }
    const double x = quat[0] / norm;
    const double y = quat[1] / norm;
    const double z = quat[2] / norm;
    const double w = quat[3] / norm;
    // Rotation columns: right (local +x), up (+y),
    // backward (+z). Forward/gaze is -backward. OpenXR
    // and Filament camera axes agree (header), so these
    // columns are the model matrix verbatim.
    const double right[3] = {
        1.0 - 2.0 * (y * y + z * z),
        2.0 * (x * y + z * w),
        2.0 * (x * z - y * w)};
    const double up[3] = {
        2.0 * (x * y - z * w),
        1.0 - 2.0 * (x * x + z * z),
        2.0 * (y * z + x * w)};
    const double backward[3] = {
        2.0 * (x * z + y * w),
        2.0 * (y * z - x * w),
        1.0 - 2.0 * (x * x + y * y)};
    for (int axis = 0; axis < 3; ++axis) {
        plan.position[axis] = position[axis];
        plan.right[axis] = right[axis];
        plan.up[axis] = up[axis];
        plan.forward[axis] = -backward[axis];
        plan.model_matrix[axis] = right[axis];
        plan.model_matrix[4 + axis] = up[axis];
        plan.model_matrix[8 + axis] = backward[axis];
        plan.model_matrix[12 + axis] = position[axis];
    }
    plan.model_matrix[3] = 0.0;
    plan.model_matrix[7] = 0.0;
    plan.model_matrix[11] = 0.0;
    plan.model_matrix[15] = 1.0;
    return plan;
}

// --- M19.31: locomotion offset state ------------------
namespace {

constexpr double kPi = 3.14159265358979323846;

// Yaw into [0, 360); -0.0 normalises to 0.0 so the
// identity check stays exact.
double normalise_yaw_degrees(double yaw_degrees) {
    double yaw = std::fmod(yaw_degrees, 360.0);
    if (yaw < 0.0) yaw += 360.0;
    if (yaw == 0.0) yaw = 0.0;
    return yaw;
}

// Rotates `v` by the offset yaw: yaw positive = turned
// right = rotation about +y by -yaw (right-handed
// R_y(theta): x' = cos x + sin z, z' = -sin x + cos z;
// theta = -yaw). Gaze (0,0,-1) at yaw +45 becomes
// (+sin45, 0, -cos45) — turned right, harness-pinned.
void rotate_by_yaw(double yaw_degrees, const double v[3],
                   double out[3]) {
    const double yaw_rad = yaw_degrees * kPi / 180.0;
    const double c = std::cos(yaw_rad);
    const double s = std::sin(yaw_rad);
    out[0] = c * v[0] - s * v[2];
    out[1] = v[1];
    out[2] = s * v[0] + c * v[2];
}

// M19.32/M19.39: the ONE teleport target resolution.
// Carries the aim into offset world space under the
// given (pre-frame) offset, intersects y = 0, and
// checks the max distance from the head's carried
// ground projection. apply_intent (fired) and
// preview_teleport_target (armed marker) both run
// exactly this, so the previewed spot is the landed
// spot by construction. False = blocker names why
// (the fired path's strings, verbatim); target/head
// then hold no claim. head_out is the aim's head
// ground point (reference space) apply_intent lands
// under the post-snap yaw.
bool resolve_teleport_target(
    const double position[3], double yaw_degrees,
    double max_teleport_distance_m,
    const FilamentTeleportAim* aim, double target_out[3],
    double head_out[3], std::string* blocker) {
    auto refuse = [&](const char* why) {
        if (blocker) *blocker = why;
        return false;
    };
    if (!aim) return refuse("no teleport aim was built");
    bool finite = true;
    for (int axis = 0; axis < 3; ++axis)
        finite = finite && std::isfinite(aim->origin[axis]) &&
                 std::isfinite(aim->direction[axis]);
    if (aim->head_present)
        finite = finite &&
                 std::isfinite(aim->head_ground[0]) &&
                 std::isfinite(aim->head_ground[1]);
    const double norm =
        finite ? std::sqrt(aim->direction[0] *
                               aim->direction[0] +
                           aim->direction[1] *
                               aim->direction[1] +
                           aim->direction[2] *
                               aim->direction[2])
               : 0.0;
    if (!finite)
        return refuse("teleport aim is not finite");
    if (norm < 0.9 || norm > 1.1)
        return refuse(
            "teleport aim direction is not unit");
    double dir_local[3], origin_rot[3], dir_world[3];
    for (int axis = 0; axis < 3; ++axis)
        dir_local[axis] = aim->direction[axis] / norm;
    rotate_by_yaw(yaw_degrees, aim->origin, origin_rot);
    rotate_by_yaw(yaw_degrees, dir_local, dir_world);
    const double origin_world[3] = {
        position[0] + origin_rot[0], origin_rot[1],
        position[2] + origin_rot[2]};
    if (dir_world[1] >= -1e-9)
        return refuse(
            "teleport ray does not point at the ground");
    const double t = -origin_world[1] / dir_world[1];
    if (!(t >= 0.0) || !std::isfinite(t))
        return refuse(
            "teleport ray meets the ground behind the "
            "controller");
    double target[3];
    target[0] = origin_world[0] + t * dir_world[0];
    target[1] = 0.0;
    target[2] = origin_world[2] + t * dir_world[2];
    double head[3] = {0.0, 0.0, 0.0};
    if (aim->head_present) {
        head[0] = aim->head_ground[0];
        head[2] = aim->head_ground[1];
    }
    double head_rot[3];
    rotate_by_yaw(yaw_degrees, head, head_rot);
    const double dx = target[0] - (position[0] + head_rot[0]);
    const double dz = target[2] - (position[2] + head_rot[2]);
    if (std::sqrt(dx * dx + dz * dz) >
        max_teleport_distance_m)
        return refuse(
            "teleport target is past the max distance");
    for (int axis = 0; axis < 3; ++axis) {
        target_out[axis] = target[axis];
        head_out[axis] = head[axis];
    }
    if (blocker) blocker->clear();
    return true;
}

}  // namespace

bool valid_filament_locomotion_config(
    const FilamentLocomotionConfig& cfg) {
    return std::isfinite(cfg.walk_speed_mps) &&
           cfg.walk_speed_mps > 0.0 &&
           cfg.walk_speed_mps <= 20.0 &&
           std::isfinite(cfg.max_dt_s) && cfg.max_dt_s > 0.0 &&
           cfg.max_dt_s <= 1.0 &&
           std::isfinite(cfg.default_dt_s) &&
           cfg.default_dt_s > 0.0 &&
           cfg.default_dt_s <= cfg.max_dt_s &&
           std::isfinite(cfg.max_teleport_distance_m) &&
           cfg.max_teleport_distance_m > 0.0 &&
           cfg.max_teleport_distance_m <= 50.0;
}

namespace {

// M19.32/M19.39: one aim builder for the firing hand
// and the armed hand — same conversion, same head
// midpoint; only the hand and its name in refusals
// differ, so preview and fired aims cannot diverge.
bool teleport_aim_for_hand(
    const InputSession& input,
    const std::vector<ViewMirror>& views, int hand,
    const char* hand_kind, FilamentTeleportAim* out,
    std::string* error) {
    auto refuse = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    if (!out) return refuse("teleport aim: null out");
    if (hand != kLeftHand && hand != kRightHand)
        return refuse(std::string("teleport aim: ") +
                      hand_kind + " hand not named");
    double sl_origin[3], sl_direction[3];
    if (!aim_ray(input.controller(hand).raw.pose,
                 sl_origin, sl_direction))
        return refuse(std::string("teleport aim: ") +
                      hand_kind +
                      " controller pose is not valid");
    if (views.size() != 2)
        return refuse(
            "teleport aim: located views are not two");
    double head_x = 0.0, head_z = 0.0;
    for (const ViewMirror& view : views) {
        if (!std::isfinite(view.pose.position.x) ||
            !std::isfinite(view.pose.position.z))
            return refuse(
                "teleport aim: located view position is "
                "not finite");
        head_x += view.pose.position.x;
        head_z += view.pose.position.z;
    }
    FilamentTeleportAim aim;
    // SL (x,y,z) -> XR (-y,z,-x): the cube/Touch
    // conversion. Identity SL aim (+x) becomes XR -z,
    // SL down (-z) becomes XR -y.
    aim.origin[0] = -sl_origin[1];
    aim.origin[1] = sl_origin[2];
    aim.origin[2] = -sl_origin[0];
    aim.direction[0] = -sl_direction[1];
    aim.direction[1] = sl_direction[2];
    aim.direction[2] = -sl_direction[0];
    aim.head_ground[0] = head_x / 2.0;
    aim.head_ground[1] = head_z / 2.0;
    aim.head_present = true;
    *out = aim;
    if (error) error->clear();
    return true;
}

}  // namespace

bool filament_teleport_aim_from_input(
    const InputSession& input,
    const std::vector<ViewMirror>& views,
    FilamentTeleportAim* out, std::string* error) {
    if (!input.locomotion().teleport_fired) {
        if (error)
            *error = "teleport aim: intent did not fire";
        return false;
    }
    return teleport_aim_for_hand(
        input, views, input.locomotion().teleport_hand,
        "firing", out, error);
}

bool filament_teleport_preview_aim_from_input(
    const InputSession& input,
    const std::vector<ViewMirror>& views,
    FilamentTeleportAim* out, std::string* error) {
    if (!out) {
        if (error) *error = "teleport aim: null out";
        return false;
    }
    const LocomotionIntent& intent = input.locomotion();
    if (intent.teleport_fired) {
        if (error)
            *error =
                "teleport aim: intent already fired";
        return false;
    }
    if (!intent.teleport_armed) {
        if (error)
            *error = "teleport aim: intent is not armed";
        return false;
    }
    return teleport_aim_for_hand(
        input, views, intent.teleport_armed_hand,
        "armed", out, error);
}

bool FilamentLocomotionState::preview_teleport_target(
    const FilamentTeleportAim* aim, double target_out[3],
    std::string* blocker) const {
    if (!target_out) {
        if (blocker)
            *blocker = "teleport preview: null target out";
        return false;
    }
    double head[3];
    double target[3];
    if (!resolve_teleport_target(
            position_, yaw_degrees_,
            config_.max_teleport_distance_m, aim, target,
            head, blocker))
        return false;
    for (int axis = 0; axis < 3; ++axis)
        target_out[axis] = target[axis];
    return true;
}

FilamentLocomotionApplyResult
FilamentLocomotionState::apply_intent(
    const LocomotionIntent& intent, double dt_seconds,
    const FilamentTeleportAim* aim) {
    FilamentLocomotionApplyResult result;
    auto refuse = [&](const std::string& error) {
        result.error = error;
        last_error_ = error;
        return result;
    };
    if (!valid_filament_locomotion_config(config_))
        return refuse("invalid locomotion config");
    if (!std::isfinite(intent.move_forward) ||
        !std::isfinite(intent.move_strafe) ||
        !std::isfinite(intent.snap_turn_degrees))
        return refuse("non-finite locomotion intent");
    if (intent.move_forward < -1.0 ||
        intent.move_forward > 1.0 ||
        intent.move_strafe < -1.0 || intent.move_strafe > 1.0)
        return refuse(
            "locomotion move axes outside [-1, 1]");
    if (intent.snap_turn_steps < -1 ||
        intent.snap_turn_steps > 1)
        return refuse("snap turn steps outside {-1, 0, +1}");
    if (intent.snap_turn_degrees < -180.0 ||
        intent.snap_turn_degrees > 180.0)
        return refuse("snap turn degrees outside [-180, 180]");
    // dt is defaulted/clamped by name, never trusted raw
    // and never a reason to refuse the frame's intent.
    double dt = dt_seconds;
    if (!std::isfinite(dt) || dt <= 0.0) {
        dt = config_.default_dt_s;
        result.dt_defaulted = true;
    } else if (dt > config_.max_dt_s) {
        dt = config_.max_dt_s;
        result.dt_clamped = true;
    }
    result.dt_used_s = dt;
    // M19.32: resolve a fired teleport against the
    // PRE-frame offset (the aim was located under it),
    // before move/snap mutate the state. An unusable
    // aim never refuses the intent: it is stripped and
    // counted below with the blocker named.
    bool teleport_ready = false;
    double teleport_target[3] = {0.0, 0.0, 0.0};
    double teleport_head[3] = {0.0, 0.0, 0.0};
    if (intent.teleport_fired) {
        // The shared resolution (M19.39 preview runs
        // the same code against this pre-frame state).
        teleport_ready = resolve_teleport_target(
            position_, yaw_degrees_,
            config_.max_teleport_distance_m, aim,
            teleport_target, teleport_head,
            &result.teleport_blocker);
    }
    // Smooth move rotated by the current yaw (before the
    // snap, the rig's order): forward at identity yaw is
    // -z, strafe right is +x.
    const double forward[3] = {0.0, 0.0, -1.0};
    const double right[3] = {1.0, 0.0, 0.0};
    double forward_dir[3], right_dir[3];
    rotate_by_yaw(yaw_degrees_, forward, forward_dir);
    rotate_by_yaw(yaw_degrees_, right, right_dir);
    const double step = config_.walk_speed_mps * dt;
    for (int axis = 0; axis < 3; ++axis)
        position_[axis] +=
            (forward_dir[axis] * intent.move_forward +
             right_dir[axis] * intent.move_strafe) *
            step;
    position_[1] = 0.0;  // ground plane; head pose has height
    yaw_degrees_ = normalise_yaw_degrees(
        yaw_degrees_ + intent.snap_turn_degrees);
    if (intent.teleport_fired && teleport_ready) {
        // Land the head's ground projection on the
        // target under the post-snap yaw; the smooth
        // move above is superseded, the snap is kept
        // (the rig's order).
        double head_rot[3];
        rotate_by_yaw(yaw_degrees_, teleport_head,
                      head_rot);
        position_[0] = teleport_target[0] - head_rot[0];
        position_[1] = 0.0;
        position_[2] = teleport_target[2] - head_rot[2];
        for (int axis = 0; axis < 3; ++axis)
            result.teleport_target[axis] =
                teleport_target[axis];
        result.teleport_applied = true;
        ++teleport_applied_frames_;
    } else if (intent.teleport_fired) {
        // Unusable aim: strip and count it by name. The
        // move/snap above still applied — a fired
        // teleport never refuses the whole intent
        // (unlike AvatarRig, which owns a
        // target-taking contract).
        result.teleport_not_applied = true;
        ++teleport_not_applied_frames_;
    }
    ++frames_applied_;
    result.applied = true;
    last_error_.clear();
    return result;
}

FilamentLocomotionApplyResult
FilamentLocomotionState::apply_intent_at(
    const LocomotionIntent& intent,
    int64_t predicted_display_time_ns,
    const FilamentTeleportAim* aim) {
    double dt = 0.0;  // <= 0 defaults by name downstream
    if (have_display_time_ &&
        predicted_display_time_ns > last_display_time_ns_)
        dt = static_cast<double>(predicted_display_time_ns -
                                 last_display_time_ns_) /
             1.0e9;
    FilamentLocomotionApplyResult result =
        apply_intent(intent, dt, aim);
    // Advance only on an applied frame with an advancing
    // time; a backwards/duplicate time never regresses
    // the stored stamp (the next honest delta is then
    // measured from the last real one, and clamps).
    if (result.applied &&
        (!have_display_time_ ||
         predicted_display_time_ns > last_display_time_ns_)) {
        have_display_time_ = true;
        last_display_time_ns_ = predicted_display_time_ns;
    }
    return result;
}

bool FilamentLocomotionState::compose_camera(
    const FilamentCameraPosePlan& located,
    FilamentCameraPosePlan* out, std::string* error) const {
    if (!out) {
        if (error) *error = "locomotion compose: null out";
        return false;
    }
    if (!located.ready()) {
        if (error)
            *error =
                "locomotion compose: located camera plan "
                "is blocked (" +
                located.blockers[0] + ")";
        return false;
    }
    FilamentCameraPosePlan composed = located;
    double rotated[3];
    rotate_by_yaw(yaw_degrees_, located.position, rotated);
    for (int axis = 0; axis < 3; ++axis)
        composed.position[axis] =
            rotated[axis] + position_[axis];
    rotate_by_yaw(yaw_degrees_, located.right,
                  composed.right);
    rotate_by_yaw(yaw_degrees_, located.up, composed.up);
    rotate_by_yaw(yaw_degrees_, located.forward,
                  composed.forward);
    for (int axis = 0; axis < 3; ++axis) {
        composed.model_matrix[axis] = composed.right[axis];
        composed.model_matrix[4 + axis] = composed.up[axis];
        composed.model_matrix[8 + axis] =
            -composed.forward[axis];
        composed.model_matrix[12 + axis] =
            composed.position[axis];
    }
    composed.model_matrix[3] = 0.0;
    composed.model_matrix[7] = 0.0;
    composed.model_matrix[11] = 0.0;
    composed.model_matrix[15] = 1.0;
    *out = composed;
    return true;
}

bool FilamentLocomotionState::carry_reference_point(
    const double in[3], double out[3]) const {
    if (!in || !out) return false;
    double rotated[3];
    rotate_by_yaw(yaw_degrees_, in, rotated);
    for (int axis = 0; axis < 3; ++axis)
        out[axis] = rotated[axis] + position_[axis];
    return true;
}

bool FilamentLocomotionState::carry_reference_direction(
    const double in[3], double out[3]) const {
    if (!in || !out) return false;
    double rotated[3];
    rotate_by_yaw(yaw_degrees_, in, rotated);
    for (int axis = 0; axis < 3; ++axis)
        out[axis] = rotated[axis];
    return true;
}

void FilamentLocomotionState::reset() {
    position_[0] = position_[1] = position_[2] = 0.0;
    yaw_degrees_ = 0.0;
    frames_applied_ = 0;
    teleport_applied_frames_ = 0;
    teleport_not_applied_frames_ = 0;
    have_display_time_ = false;
    last_display_time_ns_ = 0;
    last_error_.clear();
}

FilamentFramePlan build_filament_frame_plan(
    bool filament_linked, FilamentEngineState engine_state,
    FilamentSceneState scene_state, bool engine_broken,
    const FilamentScenePlan& scene_plan,
    const std::vector<ViewMirror>& views,
    const std::vector<uint32_t>& acquired_indices,
    const std::vector<uint32_t>& images_per_eye,
    bool should_render,
    const FilamentLocomotionState& locomotion) {
    FilamentFramePlan plan;
    for (int axis = 0; axis < 3; ++axis)
        plan.locomotion_position[axis] =
            locomotion.position()[axis];
    plan.locomotion_yaw_degrees = locomotion.yaw_degrees();
    plan.steps = {
        FilamentFrameStep::kSetShellAcquiredLeft,
        FilamentFrameStep::kRenderLeftEye,
        FilamentFrameStep::kSetShellAcquiredRight,
        FilamentFrameStep::kRenderRightEye,
        FilamentFrameStep::kFlushAndWait,
        FilamentFrameStep::kConsumeFinishedSemaphores,
        FilamentFrameStep::kVerifyPresents,
    };
    if (!should_render) {
        plan.fallback_to_clear = false;
        plan.blockers.push_back(
            "runtime reported shouldRender false; no "
            "image write window this frame");
    }
    if (!filament_linked)
        plan.blockers.push_back(
            "Filament is not linked into this build yet "
            "(frame coordinator only, no Engine created)");
    if (engine_state != FilamentEngineState::kSwapchainsLive)
        plan.blockers.push_back(
            "Filament Engine is not swapchains-live; "
            "the scene has no eye swapchains to render "
            "into");
    if (scene_state != FilamentSceneState::kSceneLive)
        plan.blockers.push_back(
            scene_state == FilamentSceneState::kRenderingEye
                ? "Filament scene is mid-eye; a frame "
                  "cannot start inside another"
                : "Filament scene is not live");
    if (engine_broken)
        plan.blockers.push_back(
            "an earlier frame's Filament bookkeeping "
            "failed; registry/semaphore state untrusted, "
            "clear fallback sustains the loop");
    if (!scene_plan.ready())
        for (const std::string& blocker : scene_plan.blockers)
            plan.blockers.push_back(blocker);
    if (views.size() != 2)
        plan.blockers.push_back(
            "expected 2 located views for the frame, got " +
            std::to_string(views.size()));
    if (acquired_indices.size() != 2)
        plan.blockers.push_back(
            "expected acquired image indices for 2 eyes, "
            "got " +
            std::to_string(acquired_indices.size()));
    if (images_per_eye.size() != 2)
        plan.blockers.push_back(
            "expected image counts for 2 eyes, got " +
            std::to_string(images_per_eye.size()));

    for (size_t eye = 0; eye < 2; ++eye) {
        FilamentEyeFramePlan eye_plan;
        eye_plan.eye_index = eye;
        const std::string name =
            "eye " + std::to_string(eye) + " ";
        if (eye < acquired_indices.size()) {
            eye_plan.acquired_index = acquired_indices[eye];
            if (eye < images_per_eye.size() &&
                acquired_indices[eye] >= images_per_eye[eye])
                plan.blockers.push_back(
                    name + "acquired image index " +
                    std::to_string(acquired_indices[eye]) +
                    " is outside its " +
                    std::to_string(images_per_eye[eye]) +
                    " enumerated images");
        }
        if (eye < scene_plan.eyes.size()) {
            const FilamentEyeScenePlan& scene_eye =
                scene_plan.eyes[eye];
            eye_plan.viewport_width = scene_eye.viewport_width;
            eye_plan.viewport_height =
                scene_eye.viewport_height;
            eye_plan.clear = scene_eye.clear;
            eye_plan.near_plane = scene_eye.near_plane;
            eye_plan.far_plane = scene_eye.far_plane;
        }
        if (eye < views.size()) {
            eye_plan.camera =
                build_filament_camera_pose_plan(views[eye].pose);
            for (const std::string& blocker :
                 eye_plan.camera.blockers)
                plan.blockers.push_back(name + blocker);
            // M19.31: offset * located pose per eye. An
            // identity offset composes bit-for-bit; a
            // blocked located pose keeps its blockers and
            // is never composed over.
            if (eye_plan.camera.ready()) {
                FilamentCameraPosePlan composed;
                std::string compose_error;
                if (locomotion.compose_camera(
                        eye_plan.camera, &composed,
                        &compose_error)) {
                    eye_plan.camera = composed;
                } else {
                    plan.blockers.push_back(name +
                                            compose_error);
                }
            }
            if (!valid_fov(views[eye].fov)) {
                plan.blockers.push_back(
                    name +
                    "located FOV is non-finite, unordered, "
                    "or at/beyond a hemisphere");
            } else if (std::isfinite(eye_plan.near_plane) &&
                       eye_plan.near_plane > 0.0) {
                const double near_plane = eye_plan.near_plane;
                eye_plan.frustum_left =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_left)) *
                    near_plane;
                eye_plan.frustum_right =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_right)) *
                    near_plane;
                eye_plan.frustum_bottom =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_down)) *
                    near_plane;
                eye_plan.frustum_top =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_up)) *
                    near_plane;
            }
        }
        plan.eyes.push_back(eye_plan);
    }
    if (plan.ready()) plan.fallback_to_clear = false;
    return plan;
}

FilamentFrameSubmitDecision
build_filament_frame_submit_decision(
    bool layer_built, bool reference_space_alive,
    bool should_render, uint32_t eyes_rendered,
    uint32_t presents_recorded, bool finished_waited,
    uint32_t fallback_images_cleared,
    bool fallback_fence_signalled,
    uint32_t images_released) {
    FilamentFrameSubmitDecision decision;
    if (!layer_built)
        decision.blockers.push_back(
            "projection layer not built");
    if (!reference_space_alive)
        decision.blockers.push_back(
            "reference space not kept alive for "
            "submission");
    if (!should_render)
        decision.blockers.push_back(
            "runtime reported shouldRender false");
    if (images_released != 2)
        decision.blockers.push_back(
            "expected 2 released swapchain images, got " +
            std::to_string(images_released));

    const bool filament_written =
        eyes_rendered == 2 && presents_recorded == 2 &&
        finished_waited;
    const bool fallback_written =
        fallback_images_cleared == 2 &&
        fallback_fence_signalled;
    if (filament_written) {
        decision.content = FilamentFrameContent::kFilamentScene;
    } else if (fallback_written) {
        decision.content = FilamentFrameContent::kFallbackClear;
    } else {
        if (eyes_rendered != 2)
            decision.blockers.push_back(
                "expected 2 Filament-rendered eyes, got " +
                std::to_string(eyes_rendered));
        if (presents_recorded != 2)
            decision.blockers.push_back(
                "expected 2 recorded Filament presents, "
                "got " +
                std::to_string(presents_recorded));
        if (!finished_waited)
            decision.blockers.push_back(
                "Filament finished-drawing not waited");
        if (fallback_images_cleared != 2)
            decision.blockers.push_back(
                "expected 2 fallback-cleared swapchain "
                "images, got " +
                std::to_string(fallback_images_cleared));
        if (!fallback_fence_signalled)
            decision.blockers.push_back(
                "fallback clear fence not signalled");
    }
    if (!decision.blockers.empty())
        decision.content = FilamentFrameContent::kNone;
    return decision;
}

FilamentFrameTeardownDecision
build_filament_frame_teardown_decision(bool engine_live,
                                       bool scene_live,
                                       bool image_pending,
                                       bool flush_succeeded) {
    FilamentFrameTeardownDecision decision;
    if (!engine_live && !scene_live) {
        decision.action =
            FilamentFrameTeardownAction::kNothingLive;
        return decision;
    }
    if (image_pending) {
        decision.action =
            FilamentFrameTeardownAction::kLeakByName;
        decision.blockers.push_back(
            std::string(
                "an OpenXR image is still pending after "
                "the teardown flush") +
            (flush_succeeded
                 ? " (flush succeeded but present never "
                   "recorded)"
                 : " (flush did not complete)") +
            "; Engine/scene deliberately leaked rather "
            "than destroyed under session teardown");
        return decision;
    }
    decision.action =
        scene_live
            ? FilamentFrameTeardownAction::
                  kDestroySceneThenEngine
            : FilamentFrameTeardownAction::kDestroyEngineOnly;
    return decision;
}

std::string filament_frame_plan_summary(
    const FilamentFramePlan& plan) {
    if (plan.ready()) {
        std::string out =
            "Filament frame plan ready: head-pose "
            "cameras, indices ";
        if (plan.eyes.size() == 2)
            out +=
                std::to_string(plan.eyes[0].acquired_index) +
                "/" +
                std::to_string(plan.eyes[1].acquired_index);
        out +=
            ", render left-then-right, flush + present "
            "verify";
        if (plan.locomotion_position[0] != 0.0 ||
            plan.locomotion_position[2] != 0.0 ||
            plan.locomotion_yaw_degrees != 0.0)
            out += ", locomotion offset (" +
                   format_fixed2(
                       plan.locomotion_position[0]) +
                   ", " +
                   format_fixed2(
                       plan.locomotion_position[2]) +
                   ") m yaw " +
                   format_fixed2(
                       plan.locomotion_yaw_degrees) +
                   " deg";
        return out;
    }
    std::string out = "Filament frame plan blocked: ";
    out += plan.blockers.empty() ? std::string("not ready")
                                 : plan.blockers[0];
    if (plan.blockers.size() > 1)
        out += " (+" +
               std::to_string(plan.blockers.size() - 1) +
               " more)";
    if (plan.fallback_to_clear) out += "; clear fallback";
    return out;
}

}  // namespace lpoculus
