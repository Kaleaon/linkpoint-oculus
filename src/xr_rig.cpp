// xr_rig.cpp — M3 avatar rig (see xr_rig.h).
//
// Pure pose math: no OpenXR calls, no grid traffic. The movement
// the rig applies here is the shell-side pose only — sending it to
// the grid waits on the core agent-update path (ARCHITECTURE.md),
// which does not exist in linkpoint-base yet.
#include "linkpoint_oculus/xr_rig.h"

#include <cmath>

namespace lpoculus {

namespace {
// Yaw into [0, 360).
double normalise_yaw(double yaw_degrees) {
    double yaw = std::fmod(yaw_degrees, 360.0);
    if (yaw < 0.0) yaw += 360.0;
    // fmod(-0.0) and friends: -0.0 normalises to 0.0 here.
    if (yaw == 0.0) yaw = 0.0;
    return yaw;
}

bool finite_intent(const LocomotionIntent& intent) {
    return std::isfinite(intent.move_forward) &&
           std::isfinite(intent.move_strafe) &&
           std::isfinite(intent.snap_turn_degrees);
}
}  // namespace

bool valid_rig_config(const RigConfig& cfg) {
    return std::isfinite(cfg.ground_z_m) && cfg.walk_speed_mps > 0.0 &&
           cfg.walk_speed_mps <= 20.0 && cfg.eye_height_m > 0.0 &&
           cfg.eye_height_m <= 3.0 && cfg.max_dt_s > 0.0 &&
           cfg.max_dt_s <= 1.0;
}

bool AvatarRig::reset(const double feet[3], double yaw_degrees) {
    if (!valid_rig_config(config_)) {
        last_error_ = "invalid rig config";
        return false;
    }
    if (!feet || !finite3(feet) || !std::isfinite(yaw_degrees)) {
        last_error_ = "invalid reset pose";
        return false;
    }
    feet_[0] = feet[0];
    feet_[1] = feet[1];
    feet_[2] = feet[2];
    yaw_degrees_ = normalise_yaw(yaw_degrees);
    return true;
}

bool AvatarRig::apply_intent(const LocomotionIntent& intent,
                             double dt_seconds,
                             const double* teleport_target) {
    if (!valid_rig_config(config_)) {
        last_error_ = "invalid rig config";
        return false;
    }
    if (!finite_intent(intent)) {
        last_error_ = "non-finite locomotion intent";
        return false;
    }
    if (intent.snap_turn_steps < -1 || intent.snap_turn_steps > 1) {
        last_error_ = "snap turn steps outside {-1, 0, +1}";
        return false;
    }
    if (!std::isfinite(dt_seconds) || dt_seconds <= 0.0) {
        last_error_ = "invalid frame dt";
        return false;
    }
    if (intent.teleport_fired) {
        if (!teleport_target || !finite3(teleport_target)) {
            last_error_ = "teleport fired with no usable target";
            return false;
        }
    }
    // A refused call above leaves the rig untouched; from here the
    // frame applies. dt is clamped, never trusted raw.
    const double dt =
        dt_seconds > config_.max_dt_s ? config_.max_dt_s : dt_seconds;

    // Smooth move: stick axes rotated by the yaw. Forward is
    // (cos yaw, sin yaw, 0), right is (-sin yaw, cos yaw, 0) — the
    // xr_math seam's +X forward / +Y right, z-up.
    const double yaw_rad = yaw_degrees_ * 3.14159265358979323846 / 180.0;
    const double fx = std::cos(yaw_rad), fy = std::sin(yaw_rad);
    const double rx = -std::sin(yaw_rad), ry = std::cos(yaw_rad);
    const double step = config_.walk_speed_mps * dt;
    feet_[0] += (fx * intent.move_forward + rx * intent.move_strafe) * step;
    feet_[1] += (fy * intent.move_forward + ry * intent.move_strafe) * step;
    // Feet stay on the ground plane; the smooth move never changes z.

    // Snap turn, then teleport (position override; the move above is
    // superseded on a teleport frame, the yaw change is not).
    yaw_degrees_ = normalise_yaw(yaw_degrees_ + intent.snap_turn_degrees);
    if (intent.teleport_fired) {
        feet_[0] = teleport_target[0];
        feet_[1] = teleport_target[1];
        feet_[2] = config_.ground_z_m;
    }
    ++frames_applied_;
    return true;
}

bool AvatarRig::teleport_target_from_ray(const double origin[3],
                                         const double direction[3],
                                         double out[3]) const {
    if (!valid_rig_config(config_)) {
        last_error_ = "invalid rig config";
        return false;
    }
    if (!origin || !direction || !out || !finite3(origin) ||
        !finite3(direction)) {
        last_error_ = "invalid ray";
        return false;
    }
    // The ray must point at the ground: a parallel or upward ray
    // never meets the plane. (1e-9 keeps a near-parallel ray from
    // producing a target kilometres away.)
    if (direction[2] >= -1e-9) {
        last_error_ = "ray does not point at the ground";
        return false;
    }
    const double t = (config_.ground_z_m - origin[2]) / direction[2];
    if (!(t >= 0.0) || !std::isfinite(t)) {
        last_error_ = "ray meets the ground behind the origin";
        return false;
    }
    out[0] = origin[0] + t * direction[0];
    out[1] = origin[1] + t * direction[1];
    out[2] = config_.ground_z_m;
    return true;
}

bool AvatarRig::head_pose(double out_position[3],
                          double out_orientation[4]) const {
    if (!out_position || !out_orientation) return false;
    if (!valid_rig_config(config_)) {
        last_error_ = "invalid rig config";
        return false;
    }
    out_position[0] = feet_[0];
    out_position[1] = feet_[1];
    out_position[2] = feet_[2] + config_.eye_height_m;
    // Yaw about +Z: q = (0, 0, sin(yaw/2), cos(yaw/2)).
    const double half = yaw_degrees_ * 3.14159265358979323846 / 360.0;
    out_orientation[0] = 0.0;
    out_orientation[1] = 0.0;
    out_orientation[2] = std::sin(half);
    out_orientation[3] = std::cos(half);
    return true;
}

bool AvatarRig::ground_forward(double out[3]) const {
    if (!out) return false;
    const double yaw_rad = yaw_degrees_ * 3.14159265358979323846 / 180.0;
    out[0] = std::cos(yaw_rad);
    out[1] = std::sin(yaw_rad);
    out[2] = 0.0;
    return true;
}

bool AvatarRig::ground_right(double out[3]) const {
    if (!out) return false;
    const double yaw_rad = yaw_degrees_ * 3.14159265358979323846 / 180.0;
    out[0] = -std::sin(yaw_rad);
    out[1] = std::cos(yaw_rad);
    out[2] = 0.0;
    return true;
}

}  // namespace lpoculus
