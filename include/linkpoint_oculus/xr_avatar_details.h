// xr_avatar_details.h — M9 avatar details panel.
//
// The M9.2 logic half: one nearby avatar's details as rows on
// the M7.1 panel pattern (xr_settings_panel.h), so the wearer
// can see who someone is and mute them without taking the
// headset off. It wires the M4 SocialRoster (xr_social.h) to
// the M3 AvatarRig (xr_rig.h) through one UiPanel (xr_ui.h):
// the app opens it from a friends-panel click
// (open_from_friends_event() takes a FriendsPanel kFaced event
// straight off the M8.3 panel), and the panel shows that
// avatar until the wearer closes it.
//   * Rows, top to bottom, are fixed — five of them, read
//     live from the roster every time they are needed: the
//     display name, the ground-plane distance from the rig's
//     feet, the speaking state, the local mute toggle, and
//     Close. The panel height is 0.5 m (5 x 0.1 m); refresh()
//     recomputes it from row_count(), and open() calls it, so
//     the geometry never silently disagrees with the rows the
//     panel shows.
//   * Row labels carry what the wearer needs at a glance:
//     "Name: Ada", "Distance: 12.3 m", "Speaking: yes" /
//     "Speaking: no", "Mute" / "Unmute" (the roster's live
//     mute state), and "Close". The name row keeps the name
//     the panel opened with, so if the avatar leaves while
//     the panel is open the row reads "Name: Ada (left)" and
//     the distance / speaking rows read "—" instead of
//     inventing a position for someone who is gone. The mute
//     row still works after a leave — the roster's mute set
//     survives leaves, and pre-muting an absent id sticks
//     (the M4 rule) — so the wearer can mute someone who
//     just walked out of range.
//   * Clicking the mute row toggles the roster's local mute
//     for this avatar (kMuted / kUnmuted, carrying the agent
//     id and display name); clicking Close hides the panel
//     (kClosed). The name / distance / speaking rows are
//     read-only, like the region panel's rows — a click on
//     one is refused. Opening the panel emits kOpened.
//   * The panel starts hidden with no subject: it only
//     exists once the app opens it for an avatar, and
//     row_count() is 0 until then. close() hides it without
//     forgetting the subject — reopening the same avatar
//     through open() re-reads the roster live.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the roster and the rig are the app's,
// held as non-owning pointers. The mute is LOCAL only —
// the grid-synced mute list is a linkpoint-base follow-up,
// and the shell invents no mute protocol. All of it is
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

#include "linkpoint_oculus/xr_friends_panel.h"
#include "linkpoint_oculus/xr_rig.h"
#include "linkpoint_oculus/xr_social.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kName / kDistance / kSpeaking: read-only info rows.
// kMute: the local mute toggle. kClose: the last row, hides
// the panel. kInvalid: no row there.
enum class AvatarDetailsRowKind : int {
    kName = 0,
    kDistance = 1,
    kSpeaking = 2,
    kMute = 3,
    kClose = 4,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per call that did something, in order.
// kOpened / kClosed carry the agent id and display name of
// the subject; kMuted / kUnmuted carry the same, so the app
// can toast "Muted Ada" without re-reading the roster.
enum class AvatarDetailsEventKind : int {
    kOpened = 0,
    kMuted = 1,
    kUnmuted = 2,
    kClosed = 3,
};

struct AvatarDetailsEvent {
    AvatarDetailsEventKind kind = AvatarDetailsEventKind::kOpened;
    std::string agent_id;
    std::string name;
};

// --- Panel geometry ---------------------------------------------------
// Five rows at 0.1 m each; the panel is 0.9 m wide. The height
// is row_count() * kAvatarDetailsRowHeightM, recomputed by
// refresh() (0 with no subject open, 0.5 m once opened).
inline constexpr double kAvatarDetailsRowHeightM = 0.1;
inline constexpr double kAvatarDetailsWidthM = 0.9;
// The fixed row count once a subject is open: name, distance,
// speaking, mute, close.
inline constexpr int kAvatarDetailsRowCount = 5;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings and teleport panels. The height starts at 0.5 m
// (five rows) so the panel is valid at construction; refresh()
// sets it to 0 with no subject open and back to 0.5 m on
// open() — the panel is hidden until opened, so the
// zero-height geometry is never hit-tested or drawn. The
// caller may pass any valid UiPanel instead.
UiPanel default_avatar_details_panel(int panel_id = 0);

// --- Avatar details panel ---------------------------------------------
// Owns the panel geometry and the visibility flag; the roster
// and the rig are the app's, held as non-owning pointers.
// events() returns this call's events after open() / close() /
// handle_click() / handle_ui_event(); a refused call leaves
// the panel alone and sets last_error. The panel is valid only
// when built on a non-null roster, a non-null rig, and a valid
// UiPanel; an invalid panel refuses every call. A valid panel
// starts hidden with no subject open.
class AvatarDetailsPanel {
public:
    AvatarDetailsPanel(SocialRoster* roster, AvatarRig* rig,
                       const UiPanel& panel);
    AvatarDetailsPanel(SocialRoster* roster, AvatarRig* rig);

    // True when the panel was built on a live roster, a live
    // rig, and a valid panel. False panels refuse every call.
    bool is_valid() const { return valid_; }

    // Open the panel for one avatar: the panel becomes
    // visible, the subject is the roster record for
    // `agent_id`, and kOpened is emitted. Refuses an
    // invalid panel or an id the roster does not list
    // (empty or unknown), leaving the panel alone.
    // Re-opening for a different avatar replaces the
    // subject; re-opening for the same avatar re-reads the
    // roster live and still emits kOpened.
    bool open(const std::string& agent_id);
    // Wiring shortcut for the frame loop: opens the panel
    // for the avatar a FriendsPanel click just faced (the
    // app calls this on the kFaced event). Refuses anything
    // that is not a kFaced event, or an event whose avatar
    // the roster no longer lists.
    bool open_from_friends_event(const FriendsPanelEvent& event);

    // Hide the panel. Emits kClosed. Refuses a hidden or
    // invalid panel, or a panel with no subject open,
    // leaving it alone.
    bool close();

    // The live row count: 5 once a subject is open, 0 with
    // no subject. 0 when the panel is invalid.
    int row_count() const;

    // The kind of a row: kName / kDistance / kSpeaking /
    // kMute / kClose for rows 0..4, kInvalid out of range
    // (or with no subject open).
    AvatarDetailsRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // region, and chat panels, with the same +1e-9 epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Name: Ada" ("Name: Ada (left)" when the avatar left
    // while the panel was open), "Distance: 12.3 m" ("—"
    // when left), "Speaking: yes" / "Speaking: no" ("—"
    // when left), "Mute" / "Unmute" from the roster's live
    // mute state, "Close" for the last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The app calls this once per
    // frame only when the subject may have changed; the
    // constructor calls it once and open() calls it too.
    // Row labels and clicks read the live roster regardless,
    // so only the geometry can go stale — and only until
    // the next refresh().
    void refresh();

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. A name /
    // distance / speaking row is refused (read-only); the
    // mute row toggles the roster's local mute for the
    // subject and emits kMuted / kUnmuted; the Close row
    // hides the panel and emits kClosed. Refuses a hidden
    // or invalid panel, a panel with no subject open, a
    // non-finite u/v, or a v outside [0, 1]; a refused
    // click leaves the panel and the roster alone. Returns
    // true when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    // Toggle the subject's local mute directly (M17.6):
    // the mute row's action as a call, for the app's
    // toggle_mute() — the M15.4 direct-action pattern.
    // Works whether or not the panel is visible (the
    // subject survives Close), and after the avatar
    // left: pre-muting an absent id sticks, the M4
    // rule. Emits kMuted / kUnmuted. Refuses an invalid
    // panel or no subject open, roster untouched.
    bool toggle_mute();

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // The subject's agent id, "" with no subject open.
    const std::string& subject_id() const { return agent_id_; }
    // The name the panel opened with (the roster's display
    // name at open time), "" with no subject open. The name
    // row reads this, so it survives the avatar leaving.
    const std::string& subject_name() const { return name_; }
    // True when the subject is still listed in the roster.
    bool subject_present() const;

    // One line for the mirror window: "Ada — 12.3 m,
    // speaking, muted" (the speaking / muted markers only
    // when they apply), "Ada (left)" when the avatar left,
    // "details: none" with no subject open, "details:
    // invalid" when the panel is invalid.
    std::string summary_line() const;

    const UiPanel& panel() const { return panel_; }
    SocialRoster* roster() const { return roster_; }
    AvatarRig* rig() const { return rig_; }
    const std::vector<AvatarDetailsEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(AvatarDetailsEventKind kind);
    static const char* row_kind_name(AvatarDetailsRowKind kind);

private:
    // The presence record for the subject, or false when
    // there is no subject open or the avatar left since the
    // panel was drawn (leaves `out` alone).
    bool presence(AvatarPresence* out) const;
    // Ground-plane distance in metres from the rig's feet
    // to the subject's feet (z ignored, like the friends
    // panel and the radar).
    double distance_to(const AvatarPresence& presence) const;

    SocialRoster* roster_ = nullptr;
    AvatarRig* rig_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = false;
    // The subject, set by open(): the agent id plus the
    // display name at open time (the name row's fallback
    // after a leave). Empty while no subject is open.
    std::string agent_id_;
    std::string name_;
    mutable std::string last_error_;
    std::vector<AvatarDetailsEvent> events_;
};

}  // namespace lpoculus
