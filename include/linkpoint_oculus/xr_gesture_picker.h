// xr_gesture_picker.h — M10 gesture picker panel.
//
// The M10.1 logic half: the M9.4 GesturePlayer as a panel on
// the M7.1 pattern (xr_settings_panel.h), so the wearer can
// pick an emote without taking the headset off — the follow-up
// M9-GESTURES.md left open ("no picker panel yet"). It wires
// the GesturePlayer (xr_gesture.h) to the M3 laser-pointer UI
// (xr_ui.h): one row per gesture, a Stop row, and a Close row.
//   * Rows, top to bottom, are the eight gestures in display
//     order (wave, nod, point, shrug, bow, clap, laugh, dance),
//     then Stop, then Close — ten rows, 0.1 m each, 0.9 m wide.
//     A gesture row reads "Wave (looping)" or "Nod (1.5 s)"
//     (the table's looping flag / default duration), with
//     " [playing]" on the gesture that is playing now. The
//     Stop row reads "Stop gesture", the last row "Close".
//   * Clicking a gesture row starts it through the player at
//     the click's time (kGestureStarted); starting while a
//     gesture is playing stops the old one first, inside the
//     player, so the avatar never plays two emotes at once.
//     Clicking Stop stops the playing gesture (kGestureStopped)
//     — clicking Stop while idle is a no-op success with no
//     event, like clicking the current scope in the M9.6
//     selector. Clicking Close hides the panel (kClosed,
//     carrying the gesture that was playing, kInvalid when
//     idle).
//   * The player is clocked (absolute seconds, like the chat
//     log and the toast queue), so handle_click() /
//     handle_ui_event() take the click's now_s and pass it
//     straight through: a backwards clock is refused by the
//     player and the panel refuses the click with the player's
//     error, leaving the gesture untouched. tick(now_s) is the
//     app's once-per-frame call — it forwards to the player's
//     tick, so a one-shot gesture finishes while the panel is
//     open, and surfaces that finish as a kGestureFinished
//     panel event at the exact end time.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the player is the app's, held as a
// non-owning pointer. Sending a gesture to the grid waits on
// the lp_* animation surface in linkpoint-base, which does
// not exist yet (follow-up, not a blocker), and the shell
// invents no gesture protocol. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the panel and where it floats in
// the world are Windows-gated; where the panel lives is
// Joe's call when work reaches it. Coordinates follow the
// xr_math seam: SL world, z-up, metres. The panel faces
// its local +X, u along +Y, v along +Z, like every UiPanel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_gesture.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kGesture: rows 0..7, one per gesture in all_gestures() order.
// kStop: row 8, stops the playing gesture. kClose: row 9,
// hides the panel. kInvalid: no row there.
enum class GesturePickerRowKind : int {
    kGesture = 0,
    kStop = 1,
    kClose = 2,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something (and per tick that
// finished a gesture), in order. kGestureStarted /
// kGestureStopped / kGestureFinished carry the gesture and
// the time they happened at (kGestureFinished's at_s is the
// exact end time, start + duration — the tick may have landed
// after it); kClosed carries the gesture that was playing
// when the panel closed, kInvalid when idle.
enum class GesturePickerEventKind : int {
    kGestureStarted = 0,
    kGestureStopped = 1,
    kGestureFinished = 2,
    kClosed = 3,
};

struct GesturePickerEvent {
    GesturePickerEventKind kind = GesturePickerEventKind::kGestureStarted;
    GestureKind gesture = GestureKind::kInvalid;
    double at_s = 0.0;
};

// --- Panel geometry ---------------------------------------------------
// Eight gesture rows + Stop + Close. One row is 0.1 m high;
// the panel is 0.9 m wide.
inline constexpr int kGesturePickerRowCount = 10;
inline constexpr double kGesturePickerRowHeightM = 0.1;
inline constexpr double kGesturePickerWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings, teleport, and friends panels. The height is ten
// rows: eight gestures + Stop + Close. The caller may pass any
// valid UiPanel instead.
UiPanel default_gesture_picker_panel(int panel_id = 0);

// --- Gesture picker panel ---------------------------------------------
// Owns the panel geometry and the visibility flag; the player
// is the app's, held as a non-owning pointer. events() returns
// this click's (or this tick's) events after handle_click() /
// handle_ui_event() / tick(); a refused click leaves the
// gesture alone and sets last_error. The panel is valid only
// when built on a non-null player and a valid UiPanel; an
// invalid panel refuses every click.
class GesturePickerPanel {
public:
    GesturePickerPanel(GesturePlayer* player, const UiPanel& panel);
    explicit GesturePickerPanel(GesturePlayer* player);

    // True when the panel was built on a live player and a
    // valid panel. False panels refuse every click.
    bool is_valid() const { return valid_; }

    // The row count: eight gesture rows + Stop + Close (10).
    // 0 when the panel is invalid.
    int row_count() const;

    // The kind of a row: kGesture for rows 0..7, kStop for
    // row 8, kClose for row 9, kInvalid out of range.
    GesturePickerRowKind row_kind(int row) const;

    // The gesture of a gesture row (all_gestures()[row] for
    // rows 0..7), kInvalid for any other row. Never fails.
    static GestureKind gesture_for_row(int row);

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // region, chat, details, mute, and scope panels, with the
    // same +1e-9 epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Wave (looping)" / "Nod (1.5 s)" for the gesture rows,
    // with " [playing]" on the gesture that is playing now;
    // "Stop gesture" for row 8; "Close" for row 9.
    std::string row_label(int row) const;

    // Advance the player's clock to now_s (the app calls this
    // once per frame while the panel is open, so a one-shot
    // gesture finishes while the panel is up). A finished
    // gesture surfaces as a kGestureFinished panel event at
    // the exact end time. Returns false (panel events empty,
    // last_error set from the player) on an invalid panel, a
    // non-finite now, or a backwards clock.
    bool tick(double now_s);

    // The gesture playing now, or kInvalid when idle (or when
    // the panel is invalid).
    GestureKind current_kind() const;
    // True while a gesture is playing.
    bool is_playing() const;

    // Apply the click at (u, v) at now_s: u is ignored (the
    // whole row is the button), v picks the row, now_s is the
    // player's clock. A gesture row starts that gesture and
    // emits kGestureStarted; the Stop row stops the playing
    // gesture and emits kGestureStopped (a no-op success with
    // no event while idle); the Close row hides the panel and
    // emits kClosed. Refuses a hidden or invalid panel, a
    // non-finite u/v/now_s, a v outside [0, 1], or a click
    // the player refuses (a backwards clock); a refused click
    // leaves the gesture alone. Returns true when a row's
    // action ran.
    bool handle_click(double u, double v, double now_s);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event and the click's now_s, ignores anything that is
    // not a click on this panel's id, and applies the click's
    // u/v. Returns true when a click ran.
    bool handle_ui_event(const UiEvent& event, double now_s);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // One line for the mirror window: the player's summary
    // line ("Gesture: wave (looping, 3.2 s)", "Gesture: none"
    // when idle), or "gesture panel: invalid" when the panel
    // is invalid.
    std::string summary_line(double now_s) const;

    const UiPanel& panel() const { return panel_; }
    GesturePlayer* player() const { return player_; }
    const std::vector<GesturePickerEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(GesturePickerEventKind kind);
    static const char* row_kind_name(GesturePickerRowKind kind);

private:
    GesturePlayer* player_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<GesturePickerEvent> events_;
};

}  // namespace lpoculus
