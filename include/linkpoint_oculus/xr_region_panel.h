// xr_region_panel.h — M8 region info panel.
//
// The M8.5 logic half: region name, parcel, and the wearer's
// position as a read-only panel on the M7.1 pattern
// (xr_settings_panel.h), so the wearer can see where they are
// without taking the headset off. The panel has six fixed rows,
// top to bottom:
//   0. Region: <region name> (or "—" when unknown)
//   1. Parcel: <parcel name> (or "—")
//   2. Owner: <parcel owner> (or "—")
//   3. Position: (x, y, z) in metres, one decimal, read live
//      from the M3 AvatarRig's feet
//   4. Facing: <yaw> deg, read live from the rig's yaw
//   5. Close — hides the panel
// The region / parcel data is display logic only: the app feeds
// it in through set_region_info() when it has it, and the panel
// shows "—" until then. The region / parcel data itself waits on
// an lp_* surface in linkpoint-base — no such surface exists
// yet (follow-up, not a blocker), and the shell never invents
// region protocol. The position and facing are the shell's own:
// the rig already holds them, so those two rows are live from
// the first frame, even with no region data at all.
//   * The info rows are read-only: clicking one is refused
//     (last_error says so, no event, the rig untouched). Only
//     the Close row does anything — it hides the panel and
//     emits kClosed. The panel is never a blank rectangle: with
//     no region data the name rows read "—" and the position /
//     facing rows still show where the wearer stands.
//   * summary_line() is one line for the mirror window —
//     "region: <name> — <parcel> (x, y, z)", or "region: no
//     data" before any region has been set.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the region data is fed in by the app and
// the rig is the app's, held as a non-owning pointer. All of
// it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the panel and where it floats in
// the world are Windows-gated; where the panel lives is
// Joe's call when work reaches it. Coordinates follow the
// xr_math seam: SL world, z-up, metres. The panel faces
// its local +X, u along +Y, v along +Z, like every UiPanel.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_rig.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Region data ------------------------------------------------------
// What the grid tells the shell about where the wearer is. The
// app sets it through RegionInfoPanel::set_region_info() when
// the core surface lands; until then it stays empty and the
// panel shows "—". An empty region_name means "no region data"
// (has_data() false); parcel name / owner empty means unknown.
struct RegionInfo {
    std::string region_name;
    std::string parcel_name;
    std::string parcel_owner;

    bool has_data() const { return !region_name.empty(); }
};

// --- Row kinds --------------------------------------------------------
// kRegion / kParcel / kOwner / kPosition / kFacing: the five
// read-only info rows, in that order. kClose: the last row,
// hides the panel. kInvalid: no row there.
enum class RegionPanelRowKind : int {
    kRegion = 0,
    kParcel = 1,
    kOwner = 2,
    kPosition = 3,
    kFacing = 4,
    kClose = 5,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order. kClosed is
// the only event this panel emits (the info rows are read-only).
enum class RegionPanelEventKind : int {
    kClosed = 0,
};

struct RegionPanelEvent {
    RegionPanelEventKind kind = RegionPanelEventKind::kClosed;
};

// --- Panel geometry ---------------------------------------------------
// Six fixed rows (five info rows + Close), one row 0.1 m high;
// the panel is 0.9 m wide. The height never changes — the rows
// are fixed, only their text is live — so there is no refresh().
inline constexpr double kRegionPanelRowHeightM = 0.1;
inline constexpr double kRegionPanelWidthM = 0.9;
inline constexpr int kRegionPanelRowCount = 6;

// A panel 0.9 m wide and 0.6 m high, centred 1.5 m in front of
// the origin at 1.6 m up, facing +X — the same reach and height
// as the settings and teleport panels. The caller may pass any
// valid UiPanel instead.
UiPanel default_region_panel(int panel_id = 0);

// --- Region info panel ------------------------------------------------
// Owns the panel geometry, the visibility flag, and the region
// data the app fed in; the rig is the app's, held as a
// non-owning pointer. events() returns this click's events
// after handle_click() / handle_ui_event(); a refused click
// leaves the rig alone and sets last_error. The panel is valid
// only when built on a non-null rig and a valid UiPanel; an
// invalid panel refuses every click. An empty region (no data
// yet) is NOT invalid — the panel still shows the position and
// facing rows.
class RegionInfoPanel {
public:
    RegionInfoPanel(AvatarRig* rig, const UiPanel& panel);
    RegionInfoPanel(AvatarRig* rig);

    // True when the panel was built on a live rig and a valid
    // panel. False panels refuse every click.
    bool is_valid() const { return valid_; }

    // The row count: always 6 when valid, 0 when invalid.
    int row_count() const;

    // The kind of a row: kRegion..kFacing for rows 0..4,
    // kClose for the last row, kInvalid out of range.
    RegionPanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, and
    // friends panels.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Region: <name>" / "Parcel: <name>" / "Owner: <name>"
    // with "—" when that field is unknown; "Position: (x,
    // y, z)" and "Facing: <yaw> deg" read live from the rig;
    // "Close" for the last row.
    std::string row_label(int row) const;

    // Feed in the region / parcel data the grid reported
    // (the app's job, once the core surface exists). Any
    // value is accepted — an empty region_name means "no
    // region data" and the name rows go back to "—".
    // Always succeeds on a valid panel; refused (and the
    // stored data left alone) on an invalid one.
    bool set_region_info(const RegionInfo& info);
    // Forget the stored region data (back to "—" rows).
    void clear();
    const RegionInfo& region_info() const { return info_; }

    // One line for the mirror window: "region: <name> —
    // <parcel> (x, y, z)" with the live feet, or "region: no
    // data" before any region has been set.
    std::string summary_line() const;

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. The Close row
    // hides the panel and emits kClosed. The five info rows
    // are read-only and the click is refused. Refuses a
    // hidden or invalid panel, a non-finite u/v, or a v
    // outside [0, 1]; a refused click leaves the rig alone.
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
    AvatarRig* rig() const { return rig_; }
    const std::vector<RegionPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(RegionPanelEventKind kind);
    static const char* row_kind_name(RegionPanelRowKind kind);

private:
    AvatarRig* rig_ = nullptr;
    UiPanel panel_{};
    RegionInfo info_;
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<RegionPanelEvent> events_;
};

}  // namespace lpoculus
