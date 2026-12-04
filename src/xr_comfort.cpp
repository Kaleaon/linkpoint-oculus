// xr_comfort.cpp — M6 comfort settings (see xr_comfort.h).
#include "linkpoint_oculus/xr_comfort.h"

#include <cmath>

namespace lpoculus {

const char* turn_mode_name(TurnMode mode) {
    switch (mode) {
        case TurnMode::kSnap: return "snap";
        case TurnMode::kSmooth: return "smooth";
    }
    return "unknown";
}

const char* locomotion_mode_name(LocomotionMode mode) {
    switch (mode) {
        case LocomotionMode::kSmooth: return "smooth";
        case LocomotionMode::kTeleport: return "teleport";
    }
    return "unknown";
}

namespace {

// The snap-turn angles the shell offers. A free angle would
// let the user pick 37 degrees and then wonder why the world
// never lines up again; the four steps are the ones a
// snap-turn user can count.
bool valid_snap_angle(double angle_deg) {
    return angle_deg == 15.0 || angle_deg == 30.0 ||
           angle_deg == 45.0 || angle_deg == 90.0;
}

bool finite_in_range(double value, double low, double high) {
    return std::isfinite(value) && value >= low && value <= high;
}

}  // namespace

bool valid_comfort_values(const ComfortSettingsValues& values) {
    if (values.turn_mode != TurnMode::kSnap &&
        values.turn_mode != TurnMode::kSmooth) {
        return false;
    }
    if (!valid_snap_angle(values.snap_turn_angle_deg)) return false;
    if (values.locomotion_mode != LocomotionMode::kSmooth &&
        values.locomotion_mode != LocomotionMode::kTeleport) {
        return false;
    }
    if (!finite_in_range(values.standing_eye_height_m, 1.0, 2.2)) {
        return false;
    }
    if (!finite_in_range(values.seated_eye_height_m, 0.8, 1.6)) {
        return false;
    }
    if (!finite_in_range(values.walk_speed_m_s, 0.5, 6.0)) return false;
    if (!finite_in_range(values.vignette_strength, 0.0, 1.0)) {
        return false;
    }
    return true;
}

ComfortSettingsValues default_comfort_values() {
    return ComfortSettingsValues{};
}

const char* ComfortSettings::event_name(ComfortEventKind kind) {
    switch (kind) {
        case ComfortEventKind::kSettingChanged: return "setting_changed";
        case ComfortEventKind::kReset: return "reset";
    }
    return "unknown";
}

bool ComfortSettings::set_turn_mode(TurnMode mode) {
    events_.clear();
    if (mode != TurnMode::kSnap && mode != TurnMode::kSmooth) {
        last_error_ = "unknown turn mode";
        return false;
    }
    values_.turn_mode = mode;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "turn_mode",
                                   static_cast<double>(mode)});
    return true;
}

bool ComfortSettings::set_snap_turn_angle_deg(double angle_deg) {
    events_.clear();
    if (!valid_snap_angle(angle_deg)) {
        last_error_ = "snap angle must be 15, 30, 45 or 90 degrees";
        return false;
    }
    values_.snap_turn_angle_deg = angle_deg;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "snap_turn_angle_deg", angle_deg});
    return true;
}

bool ComfortSettings::set_locomotion_mode(LocomotionMode mode) {
    events_.clear();
    if (mode != LocomotionMode::kSmooth &&
        mode != LocomotionMode::kTeleport) {
        last_error_ = "unknown locomotion mode";
        return false;
    }
    values_.locomotion_mode = mode;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "locomotion_mode",
                                   static_cast<double>(mode)});
    return true;
}

bool ComfortSettings::set_seated(bool seated) {
    events_.clear();
    values_.seated = seated;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "seated", seated ? 1.0 : 0.0});
    return true;
}

bool ComfortSettings::set_standing_eye_height_m(double height_m) {
    events_.clear();
    if (!finite_in_range(height_m, 1.0, 2.2)) {
        last_error_ = "standing eye height must be 1.0 to 2.2 m";
        return false;
    }
    values_.standing_eye_height_m = height_m;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "standing_eye_height_m", height_m});
    return true;
}

bool ComfortSettings::set_seated_eye_height_m(double height_m) {
    events_.clear();
    if (!finite_in_range(height_m, 0.8, 1.6)) {
        last_error_ = "seated eye height must be 0.8 to 1.6 m";
        return false;
    }
    values_.seated_eye_height_m = height_m;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "seated_eye_height_m", height_m});
    return true;
}

bool ComfortSettings::set_walk_speed_m_s(double speed_m_s) {
    events_.clear();
    if (!finite_in_range(speed_m_s, 0.5, 6.0)) {
        last_error_ = "walk speed must be 0.5 to 6.0 m/s";
        return false;
    }
    values_.walk_speed_m_s = speed_m_s;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "walk_speed_m_s", speed_m_s});
    return true;
}

bool ComfortSettings::set_vignette_strength(double strength) {
    events_.clear();
    if (!finite_in_range(strength, 0.0, 1.0)) {
        last_error_ = "vignette strength must be 0.0 to 1.0";
        return false;
    }
    values_.vignette_strength = strength;
    events_.push_back(ComfortEvent{ComfortEventKind::kSettingChanged,
                                   "vignette_strength", strength});
    return true;
}

void ComfortSettings::reset() {
    events_.clear();
    values_ = default_comfort_values();
    events_.push_back(
        ComfortEvent{ComfortEventKind::kReset, "", 0.0});
}

double ComfortSettings::effective_eye_height_m() const {
    return values_.seated ? values_.seated_eye_height_m
                          : values_.standing_eye_height_m;
}

double ComfortSettings::turn_step_deg() const {
    return values_.turn_mode == TurnMode::kSnap
               ? values_.snap_turn_angle_deg
               : 0.0;
}

bool ComfortSettings::vignette_active() const {
    return values_.locomotion_mode == LocomotionMode::kSmooth &&
           values_.vignette_strength > 0.0;
}

bool ComfortSettings::is_default() const {
    const ComfortSettingsValues def = default_comfort_values();
    return values_.turn_mode == def.turn_mode &&
           values_.snap_turn_angle_deg == def.snap_turn_angle_deg &&
           values_.locomotion_mode == def.locomotion_mode &&
           values_.seated == def.seated &&
           values_.standing_eye_height_m == def.standing_eye_height_m &&
           values_.seated_eye_height_m == def.seated_eye_height_m &&
           values_.walk_speed_m_s == def.walk_speed_m_s &&
           values_.vignette_strength == def.vignette_strength;
}

}  // namespace lpoculus
