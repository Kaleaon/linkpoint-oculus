// xr_context_menu.h — M8 object context menu.
//
// The M8.7 logic half: the M5.1 picker's context action
// (squeeze + click — the SL right-click equivalent) as a real
// menu, on the M7.1 panel pattern (xr_settings_panel.h), so the
// wearer can touch / sit / pay an object without taking the
// headset off. The menu has four fixed rows, top to bottom:
//   0. Touch — the SL touch action on the object
//   1. Sit here — sit on the object
//   2. Pay — pay the object (the amount is the object's, not
//      the menu's — the menu only names the action)
//   3. Close — hides the menu
// The menu is opened for one object at a time (open() takes
// the grid object id, a UUID string) and closes itself after
// an action is chosen — SL behaviour: choosing closes the
// menu — or when Close is clicked. Choosing an action emits
// kAction (which action, on which object) followed by kClosed;
// Close emits kClosed alone. The app maps kAction to the
// lp_* object-action surface when it exists; the menu never
// executes anything itself.
//   * Availability: the app feeds which actions the object
//     actually supports through set_available() (the grid
//     data, once the core surface lands). All three actions
//     start available — the shell does not know the object's
//     capabilities until the core tells it — and open()
//     resets availability to all-available, so a stale
//     "pay unavailable" never leaks from one object to the
//     next. An unavailable row reads "<Action> (unavailable)"
//     and its click is refused (last_error says so, no event,
//     the menu stays open).
//   * Wiring: handle_pick_event() takes a picker's PickEvent
//     and opens the menu for a kContext event (anything else
//     is ignored); handle_ui_event() takes a UiPointer click
//     on this panel's id. The frame loop feeds the picker
//     context event here and the pointer click here — the
//     menu never reads the aim ray itself.
//   * A click exactly on a row boundary belongs to the row
//     below it (the higher index) — the same convention as
//     the settings, logout, teleport, friends, and region
//     panels, with the same +1e-9 epsilon. (With four rows
//     every boundary is exact in binary floating point, so
//     the epsilon is belt-and-braces — all panels share one
//     formula, and this one is no exception.)
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: executing touch / sit / pay waits on the
// lp_* object-action surface in linkpoint-base, which does
// not exist yet (a follow-up, not a blocker), and the shell
// invents no object protocol. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the menu and where it floats in the
// world are Windows-gated; where the menu lives is Joe's call
// when work reaches it. Coordinates follow the xr_math seam:
// SL world, z-up, metres. The panel faces its local +X, u
// along +Y, v along +Z, like every UiPanel.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_pick.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Menu actions -----------------------------------------------------
// kTouch / kSit / kPay: the three actions the menu offers, in
// row order. kInvalid: no action there.
enum class ContextAction : int {
    kTouch = 0,
    kSit = 1,
    kPay = 2,
    kInvalid = -1,
};

// --- Row kinds --------------------------------------------------------
// kTouch / kSit / kPay: the three action rows, in that order.
// kClose: the last row, hides the menu. kInvalid: no row there.
enum class ContextMenuRowKind : int {
    kTouch = 0,
    kSit = 1,
    kPay = 2,
    kClose = 3,
    kInvalid = -1,
};

// --- Menu events ------------------------------------------------------
// One or two events per call that did something, in order.
// kOpened carries the object the menu opened for; kAction
// carries the chosen action and the object; kClosed carries
// the object the menu just closed for (empty when the menu
// was closed with no object — which cannot happen through
// the public calls, since only an open menu can close).
// An action click emits kAction followed by kClosed — the
// menu closes itself after the choice, SL-style.
enum class ContextMenuEventKind : int {
    kOpened = 0,
    kAction = 1,
    kClosed = 2,
};

struct ContextMenuEvent {
    ContextMenuEventKind kind = ContextMenuEventKind::kOpened;
    ContextAction action = ContextAction::kTouch;
    std::string object_id;
};

// --- Panel geometry ---------------------------------------------------
// Four fixed rows (three actions + Close), one row 0.1 m high;
// the panel is 0.9 m wide. The height never changes — the rows
// are fixed, only their availability is live — so there is no
// refresh().
inline constexpr double kContextMenuRowHeightM = 0.1;
inline constexpr double kContextMenuWidthM = 0.9;
inline constexpr int kContextMenuRowCount = 4;

// A panel 0.9 m wide and 0.4 m high, centred 1.5 m in front of
// the origin at 1.6 m up, facing +X — the same reach and height
// as the settings and teleport panels. The caller may pass any
// valid UiPanel instead.
UiPanel default_context_menu_panel(int panel_id = 0);

// --- Object context menu ----------------------------------------------
// Owns the panel geometry, the open/closed state, the object
// the menu is open for, and which actions are available for
// it. events() returns this call's events after open() /
// close() / handle_click() / handle_ui_event() /
// handle_pick_event(); a refused call leaves the menu alone
// and sets last_error. The menu is valid only when built on a
// valid UiPanel; an invalid menu refuses every call.
class ObjectContextMenu {
public:
    explicit ObjectContextMenu(const UiPanel& panel);
    ObjectContextMenu();

    // True when the menu was built on a valid panel. False
    // menus refuse every call.
    bool is_valid() const { return valid_; }

    // True while the menu is open for an object. A closed
    // menu refuses clicks; opening retargets.
    bool is_open() const { return open_; }
    // The panel-pattern alias for is_open().
    bool visible() const { return open_; }

    // The object the menu is open for, or empty when closed.
    const std::string& object_id() const { return object_id_; }

    // The row count: always 4 when valid, 0 when invalid.
    // The rows are fixed whether the menu is open or closed.
    int row_count() const;

    // The kind of a row: kTouch / kSit / kPay for rows 0..2,
    // kClose for the last row, kInvalid out of range.
    ContextMenuRowKind row_kind(int row) const;

    // The action of a row, kInvalid for the Close row and
    // out-of-range rows.
    ContextAction action_for_row(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // and region panels.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Touch" / "Sit here" / "Pay" with " (unavailable)"
    // appended when that action is unavailable; "Close" for
    // the last row.
    std::string row_label(int row) const;

    // Open the menu for an object. Refuses an empty object
    // id, leaving the menu alone. Resets all three actions
    // to available (the app narrows them with
    // set_available() after opening); retargeting an already
    // open menu replaces the object and emits kOpened again.
    // Emits kOpened.
    bool open(const std::string& object_id);
    // Close the menu. Refuses when the menu is not open,
    // leaving it alone. Emits kClosed.
    bool close();

    // Feed in whether the object supports an action (the
    // app's job, from the grid data once the core surface
    // exists). Refuses an invalid action or an invalid menu,
    // leaving the availability alone. Applies immediately,
    // open or closed — the row label reads it live.
    bool set_available(ContextAction action, bool available);
    // Whether an action is available for the current object
    // (false for an invalid action, or on an invalid menu).
    bool is_available(ContextAction action) const;

    // One line for the mirror window: "menu: <object id>
    // (touch, sit, pay)" listing only the available actions,
    // or "menu: closed" when the menu is not open.
    std::string summary_line() const;

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. An action row
    // emits kAction and closes the menu (kClosed follows);
    // the Close row hides the menu and emits kClosed alone.
    // Refuses a closed or invalid menu, a non-finite u/v, a
    // v outside [0, 1], or an unavailable action row; a
    // refused click leaves the menu open and alone.
    // Returns true when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);
    // Wiring shortcut from the M5.1 picker: takes a picker
    // event, ignores anything that is not a kContext event,
    // and opens the menu for the event's object. Returns
    // true when the menu opened.
    bool handle_pick_event(const PickEvent& event);

    const UiPanel& panel() const { return panel_; }
    const std::vector<ContextMenuEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(ContextMenuEventKind kind);
    static const char* row_kind_name(ContextMenuRowKind kind);
    static const char* action_name(ContextAction action);

private:
    // Record one event (events_ is cleared at the start of
    // every public call that can emit).
    void push_event(ContextMenuEventKind kind, ContextAction action,
                    const std::string& object_id);

    UiPanel panel_{};
    bool valid_ = false;
    bool open_ = false;
    std::string object_id_;
    // Availability per action, indexed by the action's int
    // value (kTouch 0, kSit 1, kPay 2). All true on open.
    bool available_[3] = {true, true, true};
    std::string last_error_;
    std::vector<ContextMenuEvent> events_;
};

}  // namespace lpoculus
