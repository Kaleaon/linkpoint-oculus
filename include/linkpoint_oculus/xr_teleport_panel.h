// xr_teleport_panel.h — M7 quick teleport panel.
//
// The M7.5 logic half: landmarks + home on one panel, so the
// wearer can jump across the grid without taking the headset
// off. It wires the M5.5 LandmarkStore (xr_search.h) to the M3
// AvatarRig (xr_rig.h) through the M7.1 panel pattern
// (xr_settings_panel.h): one UiPanel, rows the whole width,
// handle_ui_event() taking a UiPointer click straight off the
// aim ray, row_label() for the Filament leg and the mirror
// window.
//   * Rows, top to bottom, read live from the store every
//     time they are needed: row 0 is Home, rows 1..N are the
//     store's landmarks in the store's order (name ascending,
//     id breaks ties), and the last row is Close. When a
//     TeleportHistory is wired (M11.7), rows 1 and 2 become
//     Back and Forward — the M8.4 history's back() /
//     forward() — and the landmarks shift to rows 3..N+2.
//     The panel height follows the live row count (0.1 m
//     per row) — refresh() recomputes it; the frame loop calls
//     refresh() after adding or removing landmarks, and
//     after wiring or unwiring a history, and the
//     constructor calls it once, so the geometry never
//     silently disagrees with the rows the panel shows. Row
//     labels and clicks always read the live store, so a
//     landmark removed after the panel opened simply stops
//     being a row.
//   * Home is a stored feet position + yaw (default the
//     origin, yaw 0 — the app sets the real home with
//     set_home(), e.g. the login position). Clicking Home
//     moves the rig to home; clicking a landmark moves the
//     rig to that landmark's position — feet exactly as the
//     landmark stores them, including an elevated z (SL
//     landmarks can sit on a platform at z = 100), yaw
//     preserved. Both go through AvatarRig::reset(), the
//     rig's own repositioning call.
//   * The history wiring (M11.7): a Home or landmark
//     teleport records the departure — the rig's position
//     before the move — into the history first, so Back
//     can return to it; the record happens only once the
//     move has succeeded, so a refused move records
//     nothing. Back / Forward are history navigation, NOT
//     new teleports: they call history->back() /
//     forward() directly and are never recorded, and they
//     emit kWentBack / kWentForward instead of kTeleported
//     so the app can tell a history step from a fresh
//     teleport (e.g. when counting teleports). A Back or
//     Forward click with an empty stack is refused with
//     the rig untouched. A null or invalid history leaves
//     the panel unwired and it behaves exactly as before —
//     no Back / Forward rows, no recording.
//   * The move is local only: the rig moves the local view,
//     and sending the movement to the grid waits on the
//     core agent-update path, which does not exist in
//     linkpoint-base yet (follow-up, not a blocker) —
//     exactly the M3 rig's caveat, and the shell invents
//     no movement protocol. Teleport execution to a place
//     result (as opposed to a stored landmark) waits on the
//     core's teleport surface the same way.
//   * Close hides the panel and emits kClosed; a hidden
//     panel refuses clicks, non-finite coordinates are
//     refused, and a click on any other panel's id is
//     ignored — a stray click through a closed panel never
//     teleports the wearer somewhere they cannot see.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the store and the rig are the app's,
// held as non-owning pointers. All of it is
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

#include "linkpoint_oculus/xr_rig.h"
#include "linkpoint_oculus/xr_search.h"
#include "linkpoint_oculus/xr_teleport_history.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kHome: row 0, the stored home position. kBack / kForward:
// rows 1 and 2, only when a history is wired (M11.7) —
// absent otherwise, and the landmarks shift down by two.
// kLandmark: rows 1..N without a history, 3..N+2 with one.
// kClose: the last row, hides the panel. kInvalid: no row
// there.
enum class TeleportPanelRowKind : int {
    kHome = 0,
    kLandmark = 1,
    kClose = 2,
    kBack = 3,
    kForward = 4,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order.
// kTeleported carries the destination name ("Home" or the
// landmark's name) and the feet position the rig moved to;
// kWentBack / kWentForward carry "Back" / "Forward" and the
// feet position the history step landed on — a history step
// is navigation, not a fresh teleport, so it gets its own
// kind and is never recorded; kClosed carries an empty name
// and a zero position.
enum class TeleportPanelEventKind : int {
    kTeleported = 0,
    kClosed = 1,
    kWentBack = 2,
    kWentForward = 3,
};

struct TeleportPanelEvent {
    TeleportPanelEventKind kind = TeleportPanelEventKind::kTeleported;
    std::string name;
    double position[3] = {0.0, 0.0, 0.0};
};

// --- Panel geometry ---------------------------------------------------
// One row is 0.1 m high; the panel is 0.9 m wide. The height
// is row_count() * kTeleportPanelRowHeightM, recomputed by
// refresh() from the live store.
inline constexpr double kTeleportPanelRowHeightM = 0.1;
inline constexpr double kTeleportPanelWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings panel. The height is filled in by refresh() from
// the live row count (2 rows with an empty store). The caller
// may pass any valid UiPanel instead.
UiPanel default_teleport_panel(int panel_id = 0);

// --- Quick teleport panel ---------------------------------------------
// Owns the panel geometry and the visibility flag; the store,
// the rig, and the history are the app's, held as non-owning
// pointers. The history may be null — the panel then behaves
// exactly as before, with no Back / Forward rows and no
// recording. events() returns this click's events after
// handle_click() / handle_ui_event(); a refused click leaves
// the rig alone and sets last_error. The panel is valid only
// when built on a non-null store, a non-null rig, and a valid
// UiPanel; an invalid panel refuses every click.
class TeleportPanel {
public:
    TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                  const UiPanel& panel);
    TeleportPanel(LandmarkStore* store, AvatarRig* rig);
    // With a history: Back / Forward rows appear and Home /
    // landmark teleports record their departure. A null or
    // invalid history leaves the panel unwired, the same as
    // the constructors above.
    TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                  TeleportHistory* history, const UiPanel& panel);
    TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                  TeleportHistory* history);

    // Wire or unwire the history after construction: a null
    // or invalid history unwires. The row count changes, so
    // the frame loop calls refresh() after this, before showing the
    // panel — the same as after adding or removing landmarks.
    void set_history(TeleportHistory* history);

    // True when the panel was built on a live store, a live
    // rig, and a valid panel. False panels refuse every click.
    bool is_valid() const { return valid_; }

    // The live row count: 2 (Home + Close) plus one per
    // landmark in the store, plus 2 (Back + Forward) when a
    // history is wired. 0 when the panel is invalid.
    int row_count() const;

    // The kind of a row: kHome for row 0, kBack / kForward
    // for rows 1 and 2 when a history is wired, kLandmark
    // for the landmark rows, kClose for the last row,
    // kInvalid out of range.
    TeleportPanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings and logout panels.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Home" for row 0, "Back" / "Forward" for rows 1 and 2
    // when a history is wired, the landmark's name for the
    // landmark rows, "Close" for the last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The frame loop calls this after adding
    // or removing landmarks, and after wiring or unwiring a
    // history, before showing the panel; the constructor
    // calls it once. Row labels and clicks read the live
    // store regardless, so only the geometry can go stale —
    // and only until the next refresh().
    void refresh();

    // Set the home position: the feet position + yaw a Home
    // click moves the rig to. Refuses NULL or non-finite
    // feet, leaving the home untouched. The default home is
    // the origin at yaw 0.
    bool set_home(const double feet[3], double yaw_degrees);

    const double* home_feet() const { return home_feet_; }
    double home_yaw_degrees() const { return home_yaw_degrees_; }

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. Home and landmark
    // rows move the rig and emit kTeleported (recording the
    // departure in the history first, when one is wired);
    // Back / Forward rows step the history and emit
    // kWentBack / kWentForward; the Close row hides the
    // panel and emits kClosed. Refuses a hidden or invalid
    // panel, a non-finite u/v, or a v outside [0, 1]; a
    // refused click leaves the rig alone. A Back / Forward
    // click with an empty stack is refused the same way.
    // Returns true when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    const UiPanel& panel() const { return panel_; }
    LandmarkStore* store() const { return store_; }
    AvatarRig* rig() const { return rig_; }
    TeleportHistory* history() const { return history_; }
    // Live navigation state for the Filament leg (greying the
    // rows): false when no history is wired.
    bool can_go_back() const {
        return history_ != nullptr && history_->can_go_back();
    }
    bool can_go_forward() const {
        return history_ != nullptr && history_->can_go_forward();
    }
    const std::vector<TeleportPanelEvent>& events() const { return events_; }
    // Drain the event buffer (M17.5): the app's per-frame
    // summary watch reads events(), notes a genuine
    // teleport, then clears, so the same click is never
    // noted twice. handle_click() also clears first, so
    // an event nobody drained is replaced by the next
    // click, never replayed.
    void clear_events() { events_.clear(); }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(TeleportPanelEventKind kind);
    static const char* row_kind_name(TeleportPanelRowKind kind);

private:
    // The first landmark row: 1 without a history, 3 with
    // one (Home, Back, Forward come first).
    int landmark_row_offset() const { return history_ ? 3 : 1; }
    // The landmark for the landmark rows, or false when the
    // row is not a landmark row (out of range, or the store
    // moved under us — a refused lookup leaves `out` alone).
    bool landmark_for_row(int row, Landmark* out) const;
    // Move the rig to `feet` at `yaw_degrees` and record the
    // kTeleported event. The departure is recorded in the
    // history first — only once the move has succeeded, so
    // a refused move records nothing. Returns false when
    // the rig refused (last_error carries the reason, no
    // event recorded, nothing recorded).
    bool teleport_to(const double feet[3], double yaw_degrees,
                     const std::string& name);
    // Step the history one way and record the kWentBack /
    // kWentForward event. Returns false when the history
    // refused (last_error carries the reason, no event).
    bool history_step(bool go_forward);

    LandmarkStore* store_ = nullptr;
    AvatarRig* rig_ = nullptr;
    TeleportHistory* history_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = true;
    double home_feet_[3] = {0.0, 0.0, 0.0};
    double home_yaw_degrees_ = 0.0;
    std::string last_error_;
    std::vector<TeleportPanelEvent> events_;
};

}  // namespace lpoculus
