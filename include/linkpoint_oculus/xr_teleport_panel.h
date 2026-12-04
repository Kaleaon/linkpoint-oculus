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
//     id breaks ties), and the last row is Close. The panel
//     height follows the live row count (0.1 m per row) —
//     refresh() recomputes it; the app calls refresh() after
//     adding or removing landmarks, and the constructor calls
//     it once, so the geometry never silently disagrees with
//     the rows the panel shows. Row labels and clicks always
//     read the live store, so a landmark removed after the
//     panel opened simply stops being a row.
//   * Home is a stored feet position + yaw (default the
//     origin, yaw 0 — the app sets the real home with
//     set_home(), e.g. the login position). Clicking Home
//     moves the rig to home; clicking a landmark moves the
//     rig to that landmark's position — feet exactly as the
//     landmark stores them, including an elevated z (SL
//     landmarks can sit on a platform at z = 100), yaw
//     preserved. Both go through AvatarRig::reset(), the
//     rig's own repositioning call.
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
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kHome: row 0, the stored home position. kLandmark: rows
// 1..N, one per landmark in the store's order. kClose: the
// last row, hides the panel. kInvalid: no row there.
enum class TeleportPanelRowKind : int {
    kHome = 0,
    kLandmark = 1,
    kClose = 2,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order.
// kTeleported carries the destination name ("Home" or the
// landmark's name) and the feet position the rig moved to;
// kClosed carries an empty name and a zero position.
enum class TeleportPanelEventKind : int {
    kTeleported = 0,
    kClosed = 1,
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
// Owns the panel geometry and the visibility flag; the store
// and the rig are the app's, held as non-owning pointers.
// events() returns this click's events after handle_click() /
// handle_ui_event(); a refused click leaves the rig alone
// and sets last_error. The panel is valid only when built on
// a non-null store, a non-null rig, and a valid UiPanel; an
// invalid panel refuses every click.
class TeleportPanel {
public:
    TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                  const UiPanel& panel);
    TeleportPanel(LandmarkStore* store, AvatarRig* rig);

    // True when the panel was built on a live store, a live
    // rig, and a valid panel. False panels refuse every click.
    bool is_valid() const { return valid_; }

    // The live row count: 2 (Home + Close) plus one per
    // landmark in the store. 0 when the panel is invalid.
    int row_count() const;

    // The kind of a row: kHome for row 0, kLandmark for rows
    // 1..N, kClose for the last row, kInvalid out of range.
    TeleportPanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings and logout panels.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Home" for row 0, the landmark's name for rows 1..N,
    // "Close" for the last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The app calls this after adding
    // or removing landmarks, before showing the panel; the
    // constructor calls it once. Row labels and clicks read
    // the live store regardless, so only the geometry can go
    // stale — and only until the next refresh().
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
    // rows move the rig and emit kTeleported; the Close row
    // hides the panel and emits kClosed. Refuses a hidden
    // or invalid panel, a non-finite u/v, or a v outside
    // [0, 1]; a refused click leaves the rig alone.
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
    const std::vector<TeleportPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(TeleportPanelEventKind kind);
    static const char* row_kind_name(TeleportPanelRowKind kind);

private:
    // The landmark for rows 1..N, or false when the row is
    // not a landmark row (out of range, or the store moved
    // under us — a refused lookup leaves `out` alone).
    bool landmark_for_row(int row, Landmark* out) const;
    // Move the rig to `feet` at `yaw_degrees` and record the
    // kTeleported event. Returns false when the rig refused
    // (last_error carries the reason, no event recorded).
    bool teleport_to(const double feet[3], double yaw_degrees,
                     const std::string& name);

    LandmarkStore* store_ = nullptr;
    AvatarRig* rig_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = true;
    double home_feet_[3] = {0.0, 0.0, 0.0};
    double home_yaw_degrees_ = 0.0;
    std::string last_error_;
    std::vector<TeleportPanelEvent> events_;
};

}  // namespace lpoculus
