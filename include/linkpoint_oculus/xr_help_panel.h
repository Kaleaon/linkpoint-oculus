// xr_help_panel.h — M10 in-VR help / controls reference panel.
//
// The M10.4 logic half: a read-only panel on the M7.1 pattern
// (xr_settings_panel.h) listing the Touch bindings, so a new
// wearer can learn the controls without leaving the headset.
// Five binding rows, then a Close row — six rows, 0.1 m each,
// 0.9 m wide. The bindings are the ones the seams already
// implement, nothing invented:
//   * Left stick — Move (M3 input seam: left thumbstick moves,
//     forward +Y, strafe +X, after the 0.15 deadzone).
//   * Right stick — Snap turn (M3: right stick X snap-turns in
//     fixed steps; M6 comfort settings choose the step and
//     snap vs smooth). The row reads the live settings when a
//     ComfortSettings is supplied, so it stays true when the
//     wearer changes the turn mode in the M7.1 settings panel
//     ("Snap turn (30°)", or "Smooth turn"); without settings
//     it shows the default, "Snap turn (45°)".
//   * Squeeze + trigger (aim at ground) — Teleport (M3: the
//     squeeze past 0.5 arms it, a trigger press edge while
//     armed fires it; the M3 rig teleports to the aim-ray /
//     ground-plane target).
//   * Trigger — Click / select (M3 laser-pointer UI: a trigger
//     press + release on the same panel clicks it; M5.1
//     picking: the same click on an object touches it and
//     selects it).
//   * Squeeze + trigger (aim at object) — Object menu (M5.1:
//     a press made with the squeeze held is the context
//     action, the SL right-click equivalent, and opens the
//     object menu — sit / pay / ...).
// A click on a binding row is a no-op success with no event:
// the panel is a reference, not a control. Clicking Close
// hides the panel (kClosed, carrying the click's time).
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the comfort settings are the app's,
// held as a non-owning pointer, and may be null (the panel
// then shows the defaults). All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the panel and where it floats in
// the world are Windows-gated; where the panel lives is
// Joe's call when work reaches it. Coordinates follow the
// xr_math seam: SL world, z-up, metres. The panel faces
// its local +X, u along +Y, v along +Z, like every UiPanel.
//
// One honest overlap the panel states but does not resolve:
// squeeze + trigger is both the teleport gesture (M3) and
// the object-context gesture (M5.1) — the seams fire on the
// same press, and the app wiring must decide by aim target
// (ground / empty space -> teleport intent, object -> menu).
// See docs/M10-HELP.md.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_comfort.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- The binding table ------------------------------------------------
// Five fixed bindings, in display order. Row 1 is the default
// turn label ("Right stick — Snap turn (45°)"); a panel built
// on live comfort settings renders that row from the settings
// instead (see HelpPanel::row_label).
int help_binding_count();

// The binding label at `index` (0..4), or nullptr for an index
// outside the table. The returned string lives for the process
// lifetime.
const char* help_binding_label(int index);

// --- Row kinds --------------------------------------------------------
// kBinding: rows 0..4, one per binding in table order.
// kClose: row 5, hides the panel. kInvalid: no row there.
enum class HelpPanelRowKind : int {
    kBinding = 0,
    kClose = 1,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order. kClosed
// carries an empty text and the click's time. Binding-row
// clicks emit nothing — the panel is read-only.
enum class HelpPanelEventKind : int {
    kClosed = 0,
};

struct HelpPanelEvent {
    HelpPanelEventKind kind = HelpPanelEventKind::kClosed;
    std::string text;
    double at_s = 0.0;
};

// --- Panel geometry ---------------------------------------------------
// Five binding rows + Close. One row is 0.1 m high; the panel
// is 0.9 m wide.
inline constexpr int kHelpPanelRowCount = 6;
inline constexpr double kHelpPanelRowHeightM = 0.1;
inline constexpr double kHelpPanelWidthM = 0.9;
// The turn row: its label comes from the comfort settings
// when the panel has them, from the table otherwise.
inline constexpr int kHelpPanelTurnRow = 1;
inline constexpr int kHelpPanelCloseRow = 5;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings, teleport, and friends panels. The height is six
// rows: five bindings + Close. The caller may pass any valid
// UiPanel instead.
UiPanel default_help_panel(int panel_id = 0);

// --- Help panel ---------------------------------------------------------
// Owns the panel geometry and the visibility flag; the comfort
// settings are the app's, held as a non-owning pointer, and
// may be null (the turn row then shows the default). events()
// returns this click's events after handle_click() /
// handle_ui_event(); a refused click leaves the panel alone
// and sets last_error. The panel is valid only when built on
// a valid UiPanel; an invalid panel refuses every click.
class HelpPanel {
public:
    HelpPanel(const ComfortSettings* comfort, const UiPanel& panel);
    explicit HelpPanel(const ComfortSettings* comfort);
    HelpPanel();

    // True when the panel was built on a valid UiPanel. False
    // panels refuse every click.
    bool is_valid() const { return valid_; }

    // The row count: five bindings + Close (6). 0 when the
    // panel is invalid.
    int row_count() const;

    // The kind of a row: kBinding for rows 0..4, kClose for
    // row 5, kInvalid out of range.
    HelpPanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // region, chat, details, mute, scope, gesture picker,
    // and canned phrases panels, with the same +1e-9 epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row. The
    // binding label for a binding row (row 1 from the live
    // comfort settings when the panel has them: "Right stick
    // — Snap turn (30°)" or "Right stick — Smooth turn");
    // "Close" for row 5.
    std::string row_label(int row) const;

    // Apply the click at (u, v) at now_s: u is ignored (the
    // whole row is the button), v picks the row, now_s is
    // the Close event's time. A binding row is a no-op
    // success with no event — the panel is read-only; the
    // Close row hides the panel and emits kClosed. Refuses
    // a hidden or invalid panel, a non-finite u/v/now_s, or
    // a v outside [0, 1]; a refused click leaves the panel
    // alone. Returns true when the click ran.
    bool handle_click(double u, double v, double now_s);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event and the click's now_s, ignores anything that is
    // not a click on this panel's id, and applies the click's
    // u/v. Returns true when a click ran.
    bool handle_ui_event(const UiEvent& event, double now_s);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // One line for the mirror window: "Help: 5 controls
    // (snap turn 45°)" / "(smooth turn)", or "help panel:
    // invalid" when the panel is invalid.
    std::string summary_line() const;

    const UiPanel& panel() const { return panel_; }
    const ComfortSettings* comfort() const { return comfort_; }
    const std::vector<HelpPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(HelpPanelEventKind kind);
    static const char* row_kind_name(HelpPanelRowKind kind);

private:
    // The turn row's label: from the live comfort settings
    // when the panel has them, the table default otherwise.
    // "Right stick — Snap turn (45°)" / "Right stick —
    // Smooth turn".
    std::string turn_label() const;

    const ComfortSettings* comfort_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<HelpPanelEvent> events_;
};

}  // namespace lpoculus
