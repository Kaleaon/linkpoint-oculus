// xr_settings.h — settings persistence in linkpoint-oculus
// (M6.2, Dec 4, 2026).
//
// The M6.1 comfort settings used to live in memory only: a user
// who picked smooth turning, a seated eye height, or a vignette
// strength lost all of it at the next launch, and the viewer
// silently came back up on the defaults. This module persists
// them across runs, in the same plain-text, per-user app-data
// style as DiagnosticsPrefs and TosAcceptance:
//
//   * File: comfort_settings.txt, one "key=value" line per
//     setting, in the per-user app-data dir:
//       Windows: %LOCALAPPDATA%\Linkpoint\comfort_settings.txt
//       Linux console build: ~/.local/share/linkpoint/comfort_settings.txt
//     (same parent as the diagnostics prefs file). No secrets
//     ever live in it — eight shell preferences.
//   * Lines, in this fixed order on save:
//       turn_mode=snap|smooth
//       snap_turn_angle_deg=45
//       locomotion_mode=smooth|teleport
//       seated=0|1
//       standing_eye_height_m=1.7
//       seated_eye_height_m=1.2
//       walk_speed_m_s=3
//       vignette_strength=0
//     Doubles are written with 17 significant digits, so a
//     save / load round-trip is exact — what was set is what
//     comes back, bit for bit.
//   * Default: a missing file starts on the M6.1 defaults
//     (not an error). Malformed lines and unknown keys are
//     ignored; a bad value leaves that one setting alone and
//     never touches the others. Every value is applied through
//     the ComfortSettings setters, so the file can never smuggle
//     in a value the setters would refuse (a free snap angle,
//     an out-of-range height, a NaN) — the file is data, the
//     setters are the gate. A later valid line for the same key
//     wins over an earlier one; a later invalid line does not
//     clobber the earlier valid one.
//   * Write-through: every successful setter saves
//     immediately, so a crash right after changing a setting
//     still leaves the new choice on disk. A refused setter
//     returns false, leaves the settings untouched, and does
//     not rewrite the file.
//
// The store owns the settings; the VR settings panel and the
// mirror window will edit through it (their leg is
// Windows-gated). Nothing here calls OpenXR, nothing renders,
// and nothing talks to the grid — persistence is the only job.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET
// until a Windows + Rift run proves it against a real user.
#pragma once

#include <string>

#include "linkpoint_oculus/xr_comfort.h"

namespace lpoculus {

// Owns the comfort settings and persists them to a plain-text
// file. `file_path` is where the settings are persisted; "" means
// in-memory only (no file is read or written). A missing file
// starts on the M6.1 defaults.
class ComfortSettingsStore {
public:
    explicit ComfortSettingsStore(std::string file_path = "");
    ~ComfortSettingsStore() = default;
    ComfortSettingsStore(const ComfortSettingsStore&) = delete;
    ComfortSettingsStore& operator=(const ComfortSettingsStore&) = delete;

    // The owned settings (read-only here; mutate through the
    // setters below so the change is persisted).
    const ComfortSettings& settings() const { return settings_; }
    const std::string& file_path() const { return file_path_; }

    // One delegate per ComfortSettings setter. Each returns the
    // setter's result; on success the file is rewritten
    // immediately (write-through). On refusal the settings are
    // untouched and the file is not rewritten.
    bool set_turn_mode(TurnMode mode);
    bool set_snap_turn_angle_deg(double angle_deg);
    bool set_locomotion_mode(LocomotionMode mode);
    bool set_seated(bool seated);
    bool set_standing_eye_height_m(double height_m);
    bool set_seated_eye_height_m(double height_m);
    bool set_walk_speed_m_s(double speed_m_s);
    bool set_vignette_strength(double strength);

    // Restore every setting to its default and persist that.
    void reset();

    // Write the current settings to the file now. Returns false
    // when there is no file path or the write failed; the
    // in-memory settings are authoritative either way.
    bool save();

    // Default persistence path (see the header comment).
    static std::string default_comfort_settings_path();

private:
    void load();

    std::string file_path_;
    ComfortSettings settings_;
};

}  // namespace lpoculus
