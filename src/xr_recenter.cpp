// xr_recenter.cpp — M6 recenter / play-space calibration
// (see xr_recenter.h).
#include "linkpoint_oculus/xr_recenter.h"

#include <cmath>

namespace lpoculus {

namespace {

// Yaw into [0, 360) — the same normalisation the rig uses
// (xr_rig.cpp). -0.0 normalises to 0.0 here.
double normalise_yaw(double yaw_degrees) {
    double yaw = std::fmod(yaw_degrees, 360.0);
    if (yaw < 0.0) yaw += 360.0;
    if (yaw == 0.0) yaw = 0.0;
    return yaw;
}

// A headset height outside this range is not a user standing
// or sitting on a floor — it is a tracking failure, a headset
// on a desk, or a unit error — so the recenter is refused
// rather than recorded.
bool valid_headset_height(double height_m) {
    return std::isfinite(height_m) && height_m >= 0.2 &&
           height_m <= 3.0;
}

// The eye heights the comfort settings offer run 0.8 to 2.2 m;
// the calibration gate is a little wider so a legitimate
// recenter is never refused for a height the settings allowed.
bool valid_eye_height(double height_m) {
    return std::isfinite(height_m) && height_m >= 0.5 &&
           height_m <= 2.5;
}

// The floor offset is the difference between the tracked eye
// height and the configured one. A difference beyond a metre
// means the user recentred while lying down, on a ladder, or
// with bad tracking — clamping keeps the rig's head pose sane
// instead of sinking the avatar a metre under the floor.
double clamp_floor_offset(double offset_m) {
    if (offset_m < -1.0) return -1.0;
    if (offset_m > 1.0) return 1.0;
    return offset_m;
}

}  // namespace

const char* PlaySpaceCalibration::event_name(RecenterEventKind kind) {
    switch (kind) {
        case RecenterEventKind::kRecentered: return "recentered";
        case RecenterEventKind::kReset: return "reset";
    }
    return "unknown";
}

bool PlaySpaceCalibration::recenter(double headset_yaw_deg,
                                    double rig_yaw_deg,
                                    double headset_height_m,
                                    double eye_height_m) {
    events_.clear();
    if (!std::isfinite(headset_yaw_deg) ||
        !std::isfinite(rig_yaw_deg)) {
        last_error_ = "headset and rig yaw must be finite";
        return false;
    }
    if (!valid_headset_height(headset_height_m)) {
        last_error_ = "headset height must be 0.2 to 3.0 m";
        return false;
    }
    if (!valid_eye_height(eye_height_m)) {
        last_error_ = "eye height must be 0.5 to 2.5 m";
        return false;
    }
    const double raw_floor = headset_height_m - eye_height_m;
    yaw_offset_deg_ = normalise_yaw(headset_yaw_deg - rig_yaw_deg);
    floor_offset_m_ = clamp_floor_offset(raw_floor);
    floor_clamped_ = raw_floor != floor_offset_m_;
    calibrated_ = true;
    ++recenter_count_;
    events_.push_back(RecenterEvent{RecenterEventKind::kRecentered,
                                    "yaw_offset_deg", yaw_offset_deg_});
    events_.push_back(RecenterEvent{RecenterEventKind::kRecentered,
                                    "floor_offset_m", floor_offset_m_});
    return true;
}

void PlaySpaceCalibration::reset() {
    events_.clear();
    calibrated_ = false;
    yaw_offset_deg_ = 0.0;
    floor_offset_m_ = 0.0;
    floor_clamped_ = false;
    recenter_count_ = 0;
    events_.push_back(RecenterEvent{RecenterEventKind::kReset, "", 0.0});
}

double PlaySpaceCalibration::effective_yaw_deg(double rig_yaw_deg) const {
    if (!std::isfinite(rig_yaw_deg)) {
        last_error_ = "rig yaw must be finite";
        return 0.0;
    }
    return normalise_yaw(rig_yaw_deg + yaw_offset_deg_);
}

double PlaySpaceCalibration::effective_eye_height_m(
    double eye_height_m) const {
    if (!valid_eye_height(eye_height_m)) {
        last_error_ = "eye height must be 0.5 to 2.5 m";
        return 0.0;
    }
    return eye_height_m + floor_offset_m_;
}

}  // namespace lpoculus
