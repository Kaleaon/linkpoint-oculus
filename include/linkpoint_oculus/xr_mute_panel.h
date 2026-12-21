// xr_mute_panel.h — M9 mute / block panel.
//
// The M9.3 logic half: the M4 SocialRoster's local mute set
// (xr_social.h) as clickable rows on the M7.1 panel pattern
// (xr_settings_panel.h), so the wearer can see who they have
// muted and unmute them without taking the headset off. It
// wires the roster through one UiPanel (xr_ui.h): one row per
// muted avatar, an Unmute-all row, and a Close row.
//   * Rows, top to bottom, read live from the roster every
//     time they are needed: rows 0..N-1 are the muted avatars
//     in display-name order (the display name when the avatar
//     is still listed, the agent id + " (left)" when they
//     left — the mute set survives leaves, the M4 rule, so a
//     muted avatar who walked out of range stays listed
//     until the wearer unmutes them), then an "Unmute all"
//     row (only when at least one avatar is muted), and the
//     last row is always Close. With an empty mute set the
//     panel shows Close only, like the friends panel with an
//     empty roster — it is never a blank rectangle. The
//     panel height follows the live row count (0.1 m per
//     row) — refresh() recomputes it; the frame loop calls refresh()
//     once per frame (the mute set moves whenever any panel
//     mutes or unmutes), and the constructor calls it once,
//     so the geometry never silently disagrees with the rows
//     the panel shows. Row labels and clicks always read the
//     live roster, so an avatar unmuted elsewhere after the
//     panel opened simply stops being a row.
//   * Clicking a muted-avatar row unmutes that avatar
//     (kUnmuted, carrying the id and the name shown on the
//     row); clicking Unmute all unmutes every muted avatar
//     at once (one kUnmutedAll event carrying the count);
//     clicking Close hides the panel (kClosed). A click on a
//     row whose avatar is no longer muted is refused rather
//     than inventing an unmute. The same unmutes are also
//     available as direct actions (unmute_avatar /
//     unmute_all, M15.4): they work whether or not the
//     panel is visible — visibility gates clicks, not the
//     mute state — and they cover avatars past the display
//     cap, who have no row to click.
//   * The panel lists at most max_rows muted avatars
//     (default 32, the same display cap as the friends
//     panel): the cap is a display limit, not a roster
//     limit — the name-sorted first max_rows win, and a
//     far-down-the-alphabet avatar is never listed ahead of
//     an earlier one. Unmute all always unmutes the whole
//     set, including avatars past the display cap.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the roster is the app's, held as a
// non-owning pointer. The mute is LOCAL only — the
// grid-synced mute list (and any grid-side block) waits on
// the lp_* presence surface in linkpoint-base (follow-up,
// not a blocker), and the shell invents no mute protocol.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET
// until a Windows + Rift run proves it against a real
// headset. The Filament leg that draws the panel and where
// it floats in the world are Windows-gated; where the panel
// lives is Joe's call when work reaches it. Coordinates
// follow the xr_math seam: SL world, z-up, metres. The
// panel faces its local +X, u along +Y, v along +Z, like
// every UiPanel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_social.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kMuted: rows 0..N-1, one per muted avatar, name order.
// kUnmuteAll: the row below the avatar rows (only when N > 0).
// kClose: the last row, hides the panel. kInvalid: no row there.
enum class MutePanelRowKind : int {
    kMuted = 0,
    kUnmuteAll = 1,
    kClose = 2,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order.
// kUnmuted carries the agent id and the name shown on the row
// (the display name when the avatar is listed, the agent id
// when they left); kUnmutedAll carries an empty id / name and
// the count of avatars unmuted; kClosed carries an empty id /
// name and count 0.
enum class MutePanelEventKind : int {
    kUnmuted = 0,
    kUnmutedAll = 1,
    kClosed = 2,
};

struct MutePanelEvent {
    MutePanelEventKind kind = MutePanelEventKind::kUnmuted;
    std::string agent_id;
    std::string name;
    std::size_t count = 0;
};

// --- Panel tuning -----------------------------------------------------
struct MutePanelConfig {
    std::size_t max_rows = 32;  // muted avatars listed, name order
};

// max_rows in [1, 512].
bool valid_mute_panel_config(const MutePanelConfig& cfg);

// --- Panel geometry ---------------------------------------------------
// One row is 0.1 m high; the panel is 0.9 m wide. The height
// is row_count() * kMutePanelRowHeightM, recomputed by
// refresh() from the live mute set.
inline constexpr double kMutePanelRowHeightM = 0.1;
inline constexpr double kMutePanelWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings, teleport, and friends panels. The height is
// filled in by refresh() from the live row count (1 row with
// an empty mute set: Close only). The caller may pass any
// valid UiPanel instead.
UiPanel default_mute_panel(int panel_id = 0);

// --- Mute / block panel -----------------------------------------------
// Owns the panel geometry and the visibility flag; the roster
// is the app's, held as a non-owning pointer. events()
// returns this click's events after handle_click() /
// handle_ui_event(); a refused click leaves the roster alone
// and sets last_error. The panel is valid only when built on
// a non-null roster, a valid config, and a valid UiPanel; an
// invalid panel refuses every click.
class MutePanel {
public:
    MutePanel(SocialRoster* roster, const UiPanel& panel,
              const MutePanelConfig& config = MutePanelConfig());
    MutePanel(SocialRoster* roster,
              const MutePanelConfig& config = MutePanelConfig());

    // True when the panel was built on a live roster, a valid
    // config, and a valid panel. False panels refuse every
    // click.
    bool is_valid() const { return valid_; }

    // The live row count: one per listed muted avatar, plus
    // Unmute all when at least one avatar is muted, plus the
    // Close row (1 with an empty mute set). 0 when the panel
    // is invalid.
    int row_count() const;

    // The kind of a row: kMuted for rows 0..N-1, kUnmuteAll
    // for the row below them (only when N > 0), kClose for
    // the last row, kInvalid out of range.
    MutePanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // region, chat, and details panels, with the same +1e-9
    // epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row. The
    // display name for a listed muted avatar, the agent id +
    // " (left)" for a muted avatar who left, "Unmute all"
    // for the unmute-all row, "Close" for the last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The frame loop calls this once per
    // frame (the mute set moves whenever any panel mutes or
    // unmutes); the constructor calls it once. Row labels
    // and clicks read the live roster regardless, so only
    // the geometry can go stale — and only until the next
    // refresh().
    void refresh();

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. A muted-avatar
    // row unmutes that avatar and emits kUnmuted; the
    // Unmute-all row unmutes every muted avatar and emits
    // one kUnmutedAll with the count; the Close row hides
    // the panel and emits kClosed. Refuses a hidden or
    // invalid panel, a non-finite u/v, a v outside [0, 1],
    // or an avatar row whose avatar is no longer muted; a
    // refused click leaves the roster alone. Returns true
    // when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    // Unmute one avatar by id, as a direct action (M15.4)
    // — the app call the mirror window's mute list and any
    // Touch shortcut drive, instead of clicking a row. It
    // works whether or not the panel is visible (visibility
    // gates clicks, not the mute state) and it covers an
    // avatar past the display cap, who has no row to click.
    // Emits kUnmuted carrying the id and the name shown on
    // the row (the display name when listed, the id when
    // they left). Refuses an invalid panel, an empty id, or
    // an avatar who is not muted — a refusal leaves the
    // roster alone and sets last_error. Returns true when
    // the avatar was unmuted.
    bool unmute_avatar(const std::string& agent_id);
    // Unmute the whole mute set, as a direct action (M15.4)
    // — the same unmute as the Unmute-all row, without the
    // row: it covers the whole set, including avatars past
    // the display cap, and it works whether or not the
    // panel is visible. Emits one kUnmutedAll carrying the
    // count of avatars unmuted. Refuses an invalid panel or
    // an empty mute set — a refusal leaves the roster alone
    // and sets last_error. Returns true when at least one
    // avatar was unmuted.
    bool unmute_all();

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // One line for the mirror window: "Muted: Ada, Bo (2)"
    // (the row names in row order, the count in parens),
    // "Muted: none" with an empty mute set, "mute panel:
    // invalid" when the panel is invalid.
    std::string summary_line() const;

    const UiPanel& panel() const { return panel_; }
    SocialRoster* roster() const { return roster_; }
    const MutePanelConfig& config() const { return config_; }
    const std::vector<MutePanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(MutePanelEventKind kind);
    static const char* row_kind_name(MutePanelRowKind kind);

private:
    // The muted avatar ids in row order (display-name
    // order — the display name when the avatar is listed,
    // the agent id when they left — ties by id), at most
    // max_rows, or false when the roster lookup failed
    // (leaves `out` alone).
    bool muted_row_ids(std::vector<std::string>* out) const;
    // The full muted set in row order, without the display
    // cap (the summary line lists the whole set). False
    // when the roster lookup failed.
    bool sorted_muted_ids(std::vector<std::string>* out) const;
    // The name shown on a muted-avatar row: the display
    // name when the avatar is listed, the agent id when
    // they left. False when the id is not muted (leaves
    // `out` alone).
    bool row_name(const std::string& agent_id, std::string* out) const;
    // The shared unmute-one core behind a muted-avatar
    // row click and unmute_avatar(): the id is unmuted and
    // one kUnmuted (id + row name) is emitted. Assumes
    // events_ was cleared by the caller. False when the id
    // is not muted or the roster refuses the unmute
    // (leaves the roster alone, sets last_error).
    bool unmute_one(const std::string& agent_id);
    // The shared unmute-everything core behind the
    // Unmute-all row click and unmute_all(): the whole set
    // is unmuted and one kUnmutedAll (the count actually
    // unmuted) is emitted. Assumes events_ was cleared by
    // the caller. False on an empty mute set (leaves the
    // roster alone, sets last_error).
    bool unmute_everything();

    SocialRoster* roster_ = nullptr;
    UiPanel panel_{};
    MutePanelConfig config_;
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<MutePanelEvent> events_;
};

}  // namespace lpoculus
