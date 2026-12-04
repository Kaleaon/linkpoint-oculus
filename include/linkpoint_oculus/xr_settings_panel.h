// xr_settings_panel.h — M7 in-VR settings panel.
//
// The M7.1 logic half: the in-VR settings panel that wires the M6
// comfort settings (xr_comfort.h) to the M3 laser-pointer UI
// (xr_ui.h), so the wearer can change their comfort settings
// without taking the headset off. This header is the half that IS
// provable on the Linux dev VM — the panel geometry, the row
// layout, the click-to-setting mapping, and the labels:
//   * SettingsPanel owns one UiPanel (the panel the Filament leg
//     draws) and a non-owning ComfortSettings* (the live
//     settings the app owns). It never copies the settings and
//     never owns them: the panel is a view onto the app's
//     settings, so a change made here is the change the rig
//     and the renderer read.
//   * Seven equal-height rows, top to bottom: turn mode
//     (toggle snap / smooth), snap angle (cycle 15 / 30 / 45 /
//     90), locomotion (toggle smooth / teleport), posture
//     (toggle standing / seated), walk speed (+0.5 m/s per
//     click, wrapping 6.0 back to 0.5), vignette (cycle 0.00 /
//     0.25 / 0.50 / 0.75 / 1.00), reset to defaults. Every row
//     is one button across the panel's full width: u does not
//     matter, v picks the row.
//   * handle_click(u, v) applies the row's action to the
//     settings and forwards the settings' own events as
//     panel events, so the caller sees exactly what changed
//     (a reset emits one kReset). handle_ui_event() is the
//     wiring shortcut: it takes a UiPointer click event,
//     ignores anything that is not a click on this panel's
//     id, and applies the click's u/v.
//   * row_label(row) is the one line the Filament leg draws
//     for that row and the mirror window can print: "Turn
//     mode: snap", "Snap angle: 45 deg", "Locomotion:
//     smooth", "Posture: standing", "Walk speed: 3.0 m/s",
//     "Vignette: 0.00", "Reset to defaults".
//   * A hidden panel refuses clicks and leaves the settings
//     alone: the panel only takes input while it is shown,
//     so a stray click through a closed panel never flips a
//     setting the wearer cannot see.
// Nothing here calls OpenXR and nothing renders: the
// Filament leg that draws the panel and feeds the real aim
// ray is the Windows-gated next chunk, and the panel's
// placement in the world (where it floats, how it opens)
// is Joe's call when work reaches it. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
// Coordinates follow the xr_math seam: SL world, z-up,
// metres. The panel faces its local +X, u along +Y, v
// along +Z, like every UiPanel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_comfort.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Panel rows -------------------------------------------------------
// Seven rows, top to bottom. The row order is the panel's
// contract: the Filament leg draws row_label(i) at row i.
enum class SettingsPanelRow : int {
    kTurnMode = 0,
    kSnapAngle = 1,
    kLocomotion = 2,
    kPosture = 3,
    kWalkSpeed = 4,
    kVignette = 5,
    kReset = 6,
};

// Seven rows on the panel.
inline constexpr int kSettingsPanelRowCount = 7;

// --- Panel events -----------------------------------------------------
// One click's events, in order, forwarded from the settings
// the click changed: kSettingChanged carries the setting
// name and the new value (turn_mode: 0 snap / 1 smooth;
// locomotion_mode: 0 smooth / 1 teleport; seated: 0
// standing / 1 seated; the rest their plain value);
// kReset carries an empty name and value 0.
enum class SettingsPanelEventKind : int {
    kSettingChanged = 0,
    kReset = 1,
};

struct SettingsPanelEvent {
    SettingsPanelEventKind kind = SettingsPanelEventKind::kSettingChanged;
    std::string setting;
    double value = 0.0;
};

// --- Default panel geometry -------------------------------------------
// A panel 0.9 m wide by 0.7 m high (7 rows of 0.1 m), centred
// 1.5 m in front of the origin at 1.6 m up, facing +X —
// roughly at the standing eye height, an arm's reach out.
// The caller may pass any valid UiPanel instead.
UiPanel default_settings_panel(int panel_id = 0);

// --- In-VR settings panel ---------------------------------------------
// Owns the panel geometry and the visibility flag; the
// settings are the app's, held as a non-owning pointer.
// events() returns this click's events after handle_click()
// / handle_ui_event(); a refused click leaves the settings
// untouched and sets last_error. The panel is valid only
// when built on a non-null settings object and a valid
// UiPanel; an invalid panel refuses every click.
class SettingsPanel {
public:
    SettingsPanel(ComfortSettings* settings, const UiPanel& panel);
    SettingsPanel(ComfortSettings* settings);

    // True when the panel was built on live settings and a
    // valid panel. False panels refuse every click.
    bool is_valid() const { return valid_; }

    // The row a v coordinate lands in, 0..6 top to bottom,
    // or -1 for a non-finite v or one outside [0, 1]. A
    // click exactly on a row boundary belongs to the row
    // below it (the higher index).
    static int row_at(double v);

    // The label for a row, "" for an out-of-range row. The
    // labels read the live settings, so they change as the
    // settings change.
    std::string row_label(int row) const;

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. Refuses a hidden
    // or invalid panel, a non-finite u/v, or a v outside
    // [0, 1]; a refused click leaves the settings alone.
    // Returns true when a row's action applied.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click applied.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    const UiPanel& panel() const { return panel_; }
    ComfortSettings* settings() const { return settings_; }
    const std::vector<SettingsPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(SettingsPanelEventKind kind);
    static const char* row_name(SettingsPanelRow row);

private:
    // Apply one row's action to the settings and forward
    // the settings' events as panel events. Returns false
    // when the settings call refused (the panel event list
    // stays empty and last_error carries the reason).
    bool apply_row(int row);
    // Copy the settings' current events into events_.
    void forward_events();

    ComfortSettings* settings_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = true;
    std::string last_error_;
    std::vector<SettingsPanelEvent> events_;
};

}  // namespace lpoculus
