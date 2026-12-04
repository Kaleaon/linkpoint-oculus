// xr_comfort.h — M6 comfort settings.
//
// The M6.1 logic half: the shell-side comfort settings for VR —
// turn style, locomotion style, seated / standing eye height,
// walk speed, and the movement vignette (comfort tunnelling).
// These are pure shell preferences: they change how the shell
// drives the rig and the renderer, never what the grid sees, so
// no lp_* surface is involved and the shell invents no protocol.
//   * turn mode — snap (default, the M3 default) or smooth.
//     The snap angle is one of 15 / 30 / 45 / 90 degrees
//     (default 45); smooth turning ignores it.
//   * locomotion mode — smooth (default) or teleport. This is
//     the user's preference; the M3 input seam still arms the
//     teleport gesture, and the rig still applies whichever
//     intent arrives — the mode only records which style the
//     user wants, it never rewrites an intent.
//   * seated / standing — standing by default. Each mode keeps
//     its own eye height (standing default 1.7 m, seated
//     default 1.2 m); effective_eye_height_m() returns the one
//     for the current mode. Heights are the user's own eye
//     height above the floor, not a camera offset — the rig
//     adds them to the feet position for the head pose.
//   * walk speed — metres per second, default 3.0 (the rig's
//     walk speed), 0.5 to 6.0.
//   * vignette — comfort tunnelling strength during smooth
//     movement, 0.0 (off, default) to 1.0. It only matters
//     while smooth locomotion is in use: vignette_active()
//     is true exactly when locomotion is smooth and the
//     strength is above 0.
// Every setter refuses an invalid value and leaves the
// settings untouched (last_error set). Every successful
// mutation emits one kSettingChanged event carrying the
// setting name and the new value (enums and seated as their
// numeric value); reset() restores the defaults and emits
// one kReset. events() is cleared at the start of every
// mutating call, so it always reads as "what this call did".
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid. Persistence is M6.2's job (the
// DiagnosticsPrefs text-file pattern); this module is the
// in-memory settings only. All of it is UNVERIFIED-ON-
// WINDOWS / UNVERIFIED-ON-HEADSET until a Windows + Rift
// run proves it against a real user.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace lpoculus {

// --- Turn style ---------------------------------------------------------
enum class TurnMode : int {
    kSnap = 0,
    kSmooth = 1,
};

// "snap", "smooth"; "unknown" for anything else.
const char* turn_mode_name(TurnMode mode);

// --- Locomotion style ---------------------------------------------------
enum class LocomotionMode : int {
    kSmooth = 0,
    kTeleport = 1,
};

// "smooth", "teleport"; "unknown" for anything else.
const char* locomotion_mode_name(LocomotionMode mode);

// --- Comfort values -----------------------------------------------------
// turn_mode: snap (default) or smooth. snap_turn_angle_deg:
// one of 15 / 30 / 45 / 90 (default 45); ignored while smooth.
// locomotion_mode: smooth (default) or teleport.
// seated: false (standing, default) or true.
// standing_eye_height_m: default 1.7, 1.0 to 2.2.
// seated_eye_height_m: default 1.2, 0.8 to 1.6.
// walk_speed_m_s: default 3.0, 0.5 to 6.0.
// vignette_strength: default 0.0 (off), 0.0 to 1.0.
struct ComfortSettingsValues {
    TurnMode turn_mode = TurnMode::kSnap;
    double snap_turn_angle_deg = 45.0;
    LocomotionMode locomotion_mode = LocomotionMode::kSmooth;
    bool seated = false;
    double standing_eye_height_m = 1.7;
    double seated_eye_height_m = 1.2;
    double walk_speed_m_s = 3.0;
    double vignette_strength = 0.0;
};

// turn_mode / locomotion_mode are a known enum value,
// snap_turn_angle_deg is exactly 15 / 30 / 45 / 90,
// standing eye height in [1.0, 2.2], seated eye height in
// [0.8, 1.6], walk speed in [0.5, 6.0], vignette in
// [0.0, 1.0]; all doubles finite.
bool valid_comfort_values(const ComfortSettingsValues& values);

// Defaults: snap turning at 45 degrees, smooth locomotion,
// standing, 1.7 m / 1.2 m eye heights, 3.0 m/s walk,
// vignette off.
ComfortSettingsValues default_comfort_values();

// --- Comfort events -----------------------------------------------------
// One call's events, in order. kSettingChanged carries the
// setting name and the new value (turn_mode: 0 snap / 1
// smooth; locomotion_mode: 0 smooth / 1 teleport; seated:
// 0 standing / 1 seated; the rest their plain value).
// kReset carries an empty name and value 0.
enum class ComfortEventKind : int {
    kSettingChanged = 0,
    kReset = 1,
};

struct ComfortEvent {
    ComfortEventKind kind = ComfortEventKind::kSettingChanged;
    std::string setting;
    double value = 0.0;
};

// --- Comfort settings ---------------------------------------------------
// Owns the comfort settings. Every mutating call clears
// events() first and then pushes that call's events, so
// events() always reads as "what this call did". A refused
// call leaves the settings untouched and sets last_error.
class ComfortSettings {
public:
    ComfortSettings() : values_(default_comfort_values()) {}
    explicit ComfortSettings(const ComfortSettingsValues& values)
        : values_(values) {}

    // Set the turn mode. Refuses an unknown enum value.
    // Emits kSettingChanged ("turn_mode").
    bool set_turn_mode(TurnMode mode);
    // Set the snap-turn angle. Refuses anything but exactly
    // 15 / 30 / 45 / 90 (and non-finite). Emits
    // kSettingChanged ("snap_turn_angle_deg").
    bool set_snap_turn_angle_deg(double angle_deg);
    // Set the locomotion mode. Refuses an unknown enum value.
    // Emits kSettingChanged ("locomotion_mode").
    bool set_locomotion_mode(LocomotionMode mode);
    // Set seated (true) or standing (false). Emits
    // kSettingChanged ("seated").
    bool set_seated(bool seated);
    // Set the standing eye height, 1.0 to 2.2 m. Refuses
    // out-of-range / non-finite. Emits kSettingChanged
    // ("standing_eye_height_m").
    bool set_standing_eye_height_m(double height_m);
    // Set the seated eye height, 0.8 to 1.6 m. Refuses
    // out-of-range / non-finite. Emits kSettingChanged
    // ("seated_eye_height_m").
    bool set_seated_eye_height_m(double height_m);
    // Set the walk speed, 0.5 to 6.0 m/s. Refuses
    // out-of-range / non-finite. Emits kSettingChanged
    // ("walk_speed_m_s").
    bool set_walk_speed_m_s(double speed_m_s);
    // Set the vignette strength, 0.0 to 1.0. Refuses
    // out-of-range / non-finite. Emits kSettingChanged
    // ("vignette_strength").
    bool set_vignette_strength(double strength);

    // Restore every setting to its default. Emits one kReset.
    // Always succeeds.
    void reset();

    // The eye height for the current mode: seated ? the seated
    // height : the standing height.
    double effective_eye_height_m() const;
    // The snap-turn step: the snap angle while snap turning,
    // 0 while smooth turning (no step).
    double turn_step_deg() const;
    // True exactly while locomotion is smooth and the
    // vignette strength is above 0.
    bool vignette_active() const;
    // True when every setting is at its default.
    bool is_default() const;

    const ComfortSettingsValues& values() const { return values_; }
    const std::vector<ComfortEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(ComfortEventKind kind);

private:
    ComfortSettingsValues values_;
    mutable std::string last_error_;
    std::vector<ComfortEvent> events_;
};

}  // namespace lpoculus
