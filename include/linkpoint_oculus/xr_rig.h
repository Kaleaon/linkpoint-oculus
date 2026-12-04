// xr_rig.h — M3 avatar rig: apply locomotion intent to the avatar.
//
// The second M3 chunk, and the logic half of it: the shell-side pose
// state the locomotion intent (xr_input.h) drives. The rig owns the
// avatar's feet position and heading (yaw) in SL world coordinates
// and turns one finished LocomotionIntent per frame into movement:
//   * smooth move — left stick forward/strafe, rotated by the yaw,
//     scaled by the walk speed and the frame dt (dt clamped so a
//     stalled frame can never jump the avatar across the region);
//   * snap turn — yaw steps by the intent's degrees, normalised to
//     [0, 360);
//   * teleport — on a fired intent the feet move to the supplied
//     target (the caller derives it from the aim ray — see
//     teleport_target_from_ray, ray vs the ground plane); the move
//     and the snap still apply on that frame, the teleport only
//     replaces the position.
// The rig also hands the frame loop the head pose (feet + eye
// height, yaw as a quaternion about +Z) so the per-eye views in
// xr_math / xr_swapchain follow the avatar instead of a fixed
// origin.
// Nothing here calls OpenXR and nothing here talks to the grid:
// per ARCHITECTURE.md, avatar movement is sent through the core's
// agent-update path, and no such path exists in linkpoint-base yet
// — the rig is the shell-side pose the core call will carry when
// that surface lands (follow-up, not a blocker), and the shell
// never invents movement protocol. Until then the rig moves the
// local view only. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves the real
// action reads feeding the intent.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
// Yaw 0 faces +X; positive yaw turns toward +Y, which the seam
// defines as right (right = q*(0,1,0)), so a +45 snap turn is a
// turn to the right.
#pragma once

#include <cstdint>
#include <string>

#include "linkpoint_oculus/xr_input.h"

namespace lpoculus {

// --- Rig tuning -------------------------------------------------------
struct RigConfig {
    double walk_speed_mps = 3.0;  // smooth-move speed at full stick
    double eye_height_m = 1.6;    // standing eye height above the feet
    double ground_z_m = 0.0;      // ground-plane height (teleport floor)
    double max_dt_s = 0.25;       // a stalled frame moves at most this far
};

// walk speed in (0, 20], eye height in (0, 3], max dt in (0, 1],
// ground height finite.
bool valid_rig_config(const RigConfig& cfg);

// --- Avatar rig -------------------------------------------------------
// Feet position + heading. The head pose is derived (feet + eye
// height, yaw about +Z); the HMD's own tracked pose is applied on
// top of it by the frame loop, never stored here.
class AvatarRig {
public:
    explicit AvatarRig(const RigConfig& config = RigConfig())
        : config_(config) {}

    // Feet to `feet`, yaw to `yaw_degrees` (normalised to [0, 360)).
    // Refuses NULL / non-finite input or an invalid config, leaving
    // the rig untouched.
    bool reset(const double feet[3], double yaw_degrees);

    // One frame of locomotion. Applies, in order: the smooth move
    // (intent move_forward / move_strafe, rotated by the current
    // yaw, * walk speed * dt, dt clamped to max_dt_s), the snap
    // turn (yaw += steps * degrees), and — only when
    // intent.teleport_fired — the teleport (feet = target, z forced
    // to ground_z_m). `teleport_target` may be NULL when the intent
    // did not fire; a fired intent with no target (or a non-finite
    // one) is refused with the rig untouched, as is a non-finite
    // intent, a snap step outside {-1, 0, +1}, or dt <= 0 /
    // non-finite. A refused call sets last_error.
    bool apply_intent(const LocomotionIntent& intent, double dt_seconds,
                      const double* teleport_target);

    // Teleport destination from a laser-pointer aim ray: the ray's
    // intersection with the ground plane z = ground_z_m. Refuses
    // NULL / non-finite input, a ray parallel to the ground, or a
    // ray pointing up or away from the ground (no target exists).
    // out[2] is exactly ground_z_m.
    bool teleport_target_from_ray(const double origin[3],
                                  const double direction[3],
                                  double out[3]) const;

    // Head pose for the frame loop: position = feet + eye height,
    // orientation = yaw as a quaternion about +Z. Refuses NULL out.
    bool head_pose(double out_position[3], double out_orientation[4]) const;

    // Ground-plane facing / right from the yaw (unit vectors).
    // forward = (cos yaw, sin yaw, 0); right = (-sin yaw, cos yaw, 0).
    bool ground_forward(double out[3]) const;
    bool ground_right(double out[3]) const;

    const double* feet() const { return feet_; }
    double yaw_degrees() const { return yaw_degrees_; }
    double eye_height_m() const { return config_.eye_height_m; }
    uint64_t frames_applied() const { return frames_applied_; }
    const RigConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    RigConfig config_;
    double feet_[3] = {0.0, 0.0, 0.0};
    double yaw_degrees_ = 0.0;  // [0, 360)
    uint64_t frames_applied_ = 0;
    mutable std::string last_error_;
};

}  // namespace lpoculus
