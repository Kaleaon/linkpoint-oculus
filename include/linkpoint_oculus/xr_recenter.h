// xr_recenter.h — M6 recenter / play-space calibration.
//
// The M6.3 logic half: the shell-side play-space calibration the
// user triggers (a "recenter" button or a long-press on a Touch
// controller) when the headset's forward no longer matches the
// world's forward, or the tracked floor no longer matches the
// rig's ground plane. One recenter request records two offsets
// the rig applies:
//   * yaw offset — the difference between the headset's yaw and
//     the rig's yaw at the moment of the press, normalised to
//     [0, 360). The rig's effective yaw becomes rig yaw + the
//     offset, so the rig's forward becomes the headset's forward
//     at the press; as the user turns their head afterwards the
//     frame loop adds the relative head rotation on top.
//   * floor offset — the tracked eye height above the floor
//     minus the configured eye height, clamped to [-1, +1] m.
//     The rig's effective eye height becomes eye height + the
//     offset, i.e. the real tracked eye height, so a user who
//     recenters while sitting, crouching, or on a step does not
//     float above or sink below the floor.
// Before any recenter the calibration is identity: effective
// yaw is the rig yaw, effective eye height is the configured
// one. A refused recenter leaves the calibration untouched
// (last_error set). reset() clears the calibration and emits
// one kReset. Every successful recenter emits two kRecentered
// events, in order: "yaw_offset_deg", then "floor_offset_m"
// (the post-clamp values the rig will apply); a clamped floor
// offset is also readable via floor_offset_clamped().
// Nothing here calls OpenXR and nothing here talks to the grid:
// the real headset pose comes from xrLocateSpace, which is
// Windows-gated — the frame loop passes the tracked yaw and
// height in when it has them. All of it is UNVERIFIED-ON-
// WINDOWS / UNVERIFIED-ON-HEADSET until a Windows + Rift run
// proves it against a real user.
// Coordinates follow the xr_math / xr_rig seam: SL world, z-up,
// metres, yaw in degrees about +Z, yaw 0 faces +X, positive yaw
// turns toward +Y.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- Recenter events ----------------------------------------------------
// One call's events, in order. kRecentered carries the setting
// name ("yaw_offset_deg" / "floor_offset_m") and the post-clamp
// value the rig will apply. kReset carries an empty name and
// value 0.
enum class RecenterEventKind : int {
    kRecentered = 0,
    kReset = 1,
};

struct RecenterEvent {
    RecenterEventKind kind = RecenterEventKind::kRecentered;
    std::string setting;
    double value = 0.0;
};

// --- Play-space calibration ---------------------------------------------
// Owns the recenter offsets. Every mutating call clears
// events() first and then pushes that call's events, so
// events() always reads as "what this call did". A refused
// call leaves the calibration untouched and sets last_error.
class PlaySpaceCalibration {
public:
    PlaySpaceCalibration() = default;

    // Record a recenter from the headset's tracked pose at the
    // moment of the press: headset_yaw_deg is the headset's yaw
    // about +Z, rig_yaw_deg is the rig's current yaw, both in
    // degrees; headset_height_m is the headset's tracked height
    // above the floor in metres; eye_height_m is the configured
    // eye height (the M6.1 effective eye height). Refuses
    // non-finite input, a headset height outside [0.2, 3.0] m,
    // or an eye height outside [0.5, 2.5] m. On success the yaw
    // offset is normalise(headset_yaw_deg - rig_yaw_deg) and the
    // floor offset is headset_height_m - eye_height_m clamped to
    // [-1.0, 1.0] m; calibrated() becomes true, recenter_count()
    // increments by one, and two kRecentered events are emitted.
    bool recenter(double headset_yaw_deg, double rig_yaw_deg,
                  double headset_height_m, double eye_height_m);

    // Clear the calibration: offsets back to 0, calibrated()
    // false, recenter_count() back to 0. Emits one kReset.
    // Always succeeds.
    void reset();

    // The rig's yaw with the calibration applied:
    // normalise(rig_yaw_deg + yaw_offset_deg()). Uncalibrated
    // this is just normalise(rig_yaw_deg). Refuses a non-finite
    // yaw (last_error set, returns 0.0).
    double effective_yaw_deg(double rig_yaw_deg) const;
    // The eye height with the calibration applied: eye_height_m
    // + floor_offset_m() when calibrated, eye_height_m when not.
    // Refuses a non-finite eye height or one outside
    // [0.5, 2.5] m (last_error set, returns 0.0).
    double effective_eye_height_m(double eye_height_m) const;

    // True once a recenter has landed and until reset().
    bool calibrated() const { return calibrated_; }
    // The yaw offset the rig applies, [0, 360); 0 uncalibrated.
    double yaw_offset_deg() const { return yaw_offset_deg_; }
    // The floor offset the rig applies, [-1.0, 1.0] m;
    // 0 uncalibrated.
    double floor_offset_m() const { return floor_offset_m_; }
    // True when the most recent recenter clamped the floor
    // offset (the raw difference was outside [-1.0, 1.0] m);
    // false uncalibrated and after reset().
    bool floor_offset_clamped() const { return floor_clamped_; }
    // How many recenters have landed since construction / reset.
    uint64_t recenter_count() const { return recenter_count_; }

    const std::vector<RecenterEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(RecenterEventKind kind);

private:
    bool calibrated_ = false;
    double yaw_offset_deg_ = 0.0;  // [0, 360)
    double floor_offset_m_ = 0.0;  // [-1.0, 1.0]
    bool floor_clamped_ = false;
    uint64_t recenter_count_ = 0;
    mutable std::string last_error_;
    std::vector<RecenterEvent> events_;
};

}  // namespace lpoculus
