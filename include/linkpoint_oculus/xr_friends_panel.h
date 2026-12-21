// xr_friends_panel.h — M8 nearby / friends panel.
//
// The M8.3 logic half: the M4 SocialRoster (xr_social.h) as
// clickable rows on the M7.1 panel pattern (xr_settings_panel.h),
// so the wearer can see who is nearby and turn to face them
// without taking the headset off. It wires the roster to the M3
// AvatarRig (xr_rig.h) through one UiPanel (xr_ui.h): one row per
// nearby avatar, nearest first, plus a Close row at the bottom.
//   * Rows, top to bottom, read live from the roster every time
//     they are needed: rows 0..N-1 are the roster's avatars in
//     ground-plane nearest order from the rig's feet (the panel
//     re-sorts by ground distance, like the radar — an avatar on
//     a platform 100 m up but 5 m away horizontally is still the
//     nearest row), and the last row is Close.
//     The panel height follows the live row count (0.1 m per
//     row) — refresh() recomputes it; the frame loop calls refresh()
//     once per frame (the roster moves every frame), and the
//     constructor calls it once, so the geometry never
//     silently disagrees with the rows the panel shows. Row
//     labels and clicks always read the live roster, so an
//     avatar who left after the panel opened simply stops
//     being a row.
//   * Row labels carry what the wearer needs at a glance: the
//     display name, the ground-plane distance in metres
//     ("Ada — 12.3 m"), a speaking indicator (" [speaking]"
//     while the roster says the avatar is speaking), and the
//     local mute state (" [muted]" when the roster's mute set
//     holds the id). A muted avatar never speaks (the roster
//     enforces that), so the two markers never both show.
//   * Clicking an avatar row turns the rig to face that
//     avatar: the yaw from the rig's feet to the avatar's
//     feet, atan2(dy, dx) in degrees normalised to [0, 360),
//     applied through AvatarRig::reset() with the feet
//     unchanged — the wearer turns in place, they do not
//     move. An avatar standing exactly on the wearer's feet
//     has no direction to face and the click is refused.
//     Clicking Close hides the panel.
//   * The panel lists at most max_rows avatars (default 32,
//     the same display cap as the nearby radar): the cap is a
//     display limit, not a roster limit — the nearest avatars
//     win, and a far avatar is never listed ahead of a near
//     one. An empty roster still shows the Close row, so the
//     panel is never a blank rectangle.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the roster and the rig are the app's,
// held as non-owning pointers. The turn is local only —
// sending it to the grid waits on the core agent-update path,
// which does not exist in linkpoint-base yet (follow-up, not
// a blocker), exactly the M3 rig's caveat. All of it is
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
#include "linkpoint_oculus/xr_social.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kAvatar: rows 0..N-1, one per nearby avatar, nearest first.
// kClose: the last row, hides the panel. kInvalid: no row there.
enum class FriendsPanelRowKind : int {
    kAvatar = 0,
    kClose = 1,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order.
// kFaced carries the agent id, the display name, and the yaw
// the rig turned to (degrees, [0, 360)); kClosed carries an
// empty id / name and yaw 0.
enum class FriendsPanelEventKind : int {
    kFaced = 0,
    kClosed = 1,
};

struct FriendsPanelEvent {
    FriendsPanelEventKind kind = FriendsPanelEventKind::kFaced;
    std::string agent_id;
    std::string name;
    double yaw_degrees = 0.0;
};

// --- Panel tuning -----------------------------------------------------
struct FriendsPanelConfig {
    std::size_t max_rows = 32;  // avatars listed, nearest first
};

// max_rows in [1, 512].
bool valid_friends_panel_config(const FriendsPanelConfig& cfg);

// --- Panel geometry ---------------------------------------------------
// One row is 0.1 m high; the panel is 0.9 m wide. The height
// is row_count() * kFriendsPanelRowHeightM, recomputed by
// refresh() from the live roster.
inline constexpr double kFriendsPanelRowHeightM = 0.1;
inline constexpr double kFriendsPanelWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings and teleport panels. The height is filled in by
// refresh() from the live row count (1 row with an empty
// roster: Close only). The caller may pass any valid UiPanel
// instead.
UiPanel default_friends_panel(int panel_id = 0);

// --- Nearby / friends panel -------------------------------------------
// Owns the panel geometry and the visibility flag; the roster
// and the rig are the app's, held as non-owning pointers.
// events() returns this click's events after handle_click() /
// handle_ui_event(); a refused click leaves the rig alone
// and sets last_error. The panel is valid only when built on
// a non-null roster, a non-null rig, a valid config, and a
// valid UiPanel; an invalid panel refuses every click.
class FriendsPanel {
public:
    FriendsPanel(SocialRoster* roster, AvatarRig* rig,
                 const UiPanel& panel,
                 const FriendsPanelConfig& config = FriendsPanelConfig());
    FriendsPanel(SocialRoster* roster, AvatarRig* rig,
                 const FriendsPanelConfig& config = FriendsPanelConfig());

    // True when the panel was built on a live roster, a live
    // rig, a valid config, and a valid panel. False panels
    // refuse every click.
    bool is_valid() const { return valid_; }

    // The live row count: one per listed avatar plus the
    // Close row (1 with an empty roster). 0 when the panel
    // is invalid.
    int row_count() const;

    // The kind of a row: kAvatar for rows 0..N-1, kClose for
    // the last row, kInvalid out of range.
    FriendsPanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, and teleport
    // panels.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Name — 12.3 m" for an avatar row, with " [speaking]"
    // / " [muted]" appended when the roster says so;
    // "Close" for the last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The frame loop calls this once per
    // frame (the roster moves every frame); the constructor
    // calls it once. Row labels and clicks read the live
    // roster regardless, so only the geometry can go stale
    // — and only until the next refresh().
    void refresh();

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. An avatar row
    // turns the rig to face that avatar (feet unchanged)
    // and emits kFaced; the Close row hides the panel and
    // emits kClosed. Refuses a hidden or invalid panel, a
    // non-finite u/v, a v outside [0, 1], an avatar who
    // left since the panel was drawn, or an avatar standing
    // on the wearer's feet (no direction to face); a
    // refused click leaves the rig alone. Returns true when
    // a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    const UiPanel& panel() const { return panel_; }
    SocialRoster* roster() const { return roster_; }
    AvatarRig* rig() const { return rig_; }
    const FriendsPanelConfig& config() const { return config_; }
    const std::vector<FriendsPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(FriendsPanelEventKind kind);
    static const char* row_kind_name(FriendsPanelRowKind kind);

private:
    // The avatar ids in row order (ground-plane nearest first,
    // at most max_rows — re-sorted from the roster's enumerate,
    // like the radar), or false when the roster lookup failed
    // (leaves `out` alone). The ground-plane order is the
    // panel's row order.
    bool avatar_ids(std::vector<std::string>* out) const;
    // The presence record for an avatar row, or false when
    // the row is not an avatar row or the avatar left since
    // the panel was drawn (leaves `out` alone).
    bool presence_for_row(int row, AvatarPresence* out) const;
    // Ground-plane distance in metres from the rig's feet
    // to an avatar's feet (z ignored, like the radar).
    double distance_to(const AvatarPresence& presence) const;
    // Turn the rig to face `presence` (feet unchanged) and
    // record the kFaced event. Returns false when the avatar
    // has no direction to face or the rig refused
    // (last_error carries the reason, no event recorded).
    bool face_avatar(const AvatarPresence& presence);

    SocialRoster* roster_ = nullptr;
    AvatarRig* rig_ = nullptr;
    UiPanel panel_{};
    FriendsPanelConfig config_;
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<FriendsPanelEvent> events_;
};

}  // namespace lpoculus
