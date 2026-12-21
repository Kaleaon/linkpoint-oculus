// xr_chat_scope.h — M9 chat scope selector: nearby / whisper / shout.
//
// The M9.6 logic half: which scope the wearer's next chat message
// goes to, as a panel on the M7.1 pattern (xr_settings_panel.h),
// so the wearer can pick the scope and the whisper target without
// taking the headset off. It wires the M4 SocialRoster (xr_social.h)
// to the M3 AvatarRig (xr_rig.h) through one UiPanel (xr_ui.h):
// three scope rows, the whisper-target rows when the scope is
// Whisper, and a Close row.
//   * Scopes follow the SL chat ranges: Nearby (say) reaches
//     20 m, Whisper reaches 10 m and goes to one avatar,
//     Shout reaches 100 m. The ranges are the viewer-side
//     statement of where a message goes — the shell sends
//     nothing itself.
//   * Rows, top to bottom, read live from the roster every time
//     they are needed: rows 0..2 are the scopes ("Nearby (20 m)",
//     "Whisper (10 m)", "Shout (100 m)", the current scope
//     marked " [current]"), then — only while the scope is
//     Whisper — one row per nearby avatar in ground-plane
//     nearest order from the rig's feet (the same order as the
//     friends panel), "Name — 12.3 m" with " [target]" on the
//     selected target, and the last row is always Close. The
//     panel height follows the live row count (0.1 m per row)
//     — refresh() recomputes it; the frame loop calls refresh() once
//     per frame (the roster moves every frame), and the
//     constructor calls it once, so the geometry never silently
//     disagrees with the rows the panel shows. Row labels and
//     clicks always read the live roster, so an avatar who left
//     after the panel opened simply stops being a target row.
//   * Clicking a scope row sets the scope (kScopeChanged).
//     Clicking Whisper keeps the previous target when it is
//     still listed, otherwise picks the nearest avatar when
//     one is nearby; with an empty roster the scope still
//     becomes Whisper with no target (ready_to_send() is
//     false until a target is picked — the send is refused
//     there, not here). Clicking Nearby or Shout clears the
//     whisper target. Clicking the scope that is already
//     current is a no-op success with no event. Clicking a
//     target row sets the whisper target (kTargetChanged) and
//     keeps the scope Whisper. Clicking Close hides the panel
//     (kClosed). A click on a target row whose avatar left
//     since the panel was drawn is refused rather than
//     inventing a target.
//   * The whisper target survives the avatar leaving (the id
//     and the name picked are stored, like the mute set's
//     rule) — ready_to_send() reads false while the target is
//     not listed, and the summary line shows the stored name
//     + " (left)". Picking a new target, or switching scope
//     away from Whisper, drops the stored target.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the roster and the rig are the app's,
// held as non-owning pointers. Sending chat with a scope
// waits on the lp_* chat surface in linkpoint-base, which
// does not exist yet (follow-up, not a blocker), and the
// shell invents no chat protocol. All of it is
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

// --- Chat scopes ------------------------------------------------------
// kNearby: say, 20 m. kWhisper: one avatar, 10 m. kShout: 100 m.
// The ranges are the SL chat ranges.
enum class ChatScope : int {
    kNearby = 0,
    kWhisper = 1,
    kShout = 2,
};

// The SL chat range in metres for a scope.
double scope_range_m(ChatScope scope);
// "nearby" / "whisper" / "shout", "" for an out-of-range scope.
const char* scope_name(ChatScope scope);

inline constexpr double kNearbyRangeM = 20.0;
inline constexpr double kWhisperRangeM = 10.0;
inline constexpr double kShoutRangeM = 100.0;

// --- Row kinds --------------------------------------------------------
// kScope: rows 0..2, one per scope in kNearby / kWhisper / kShout
// order. kTarget: the whisper-target rows (Whisper scope only),
// ground-plane nearest first. kClose: the last row, hides the
// panel. kInvalid: no row there.
enum class ChatScopeRowKind : int {
    kScope = 0,
    kTarget = 1,
    kClose = 2,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order.
// kScopeChanged carries the new scope and the whisper target
// (id + name, both empty when the scope has no target);
// kTargetChanged carries scope kWhisper and the picked target;
// kClosed carries scope kNearby and an empty id / name.
enum class ChatScopeEventKind : int {
    kScopeChanged = 0,
    kTargetChanged = 1,
    kClosed = 2,
};

struct ChatScopeEvent {
    ChatScopeEventKind kind = ChatScopeEventKind::kScopeChanged;
    ChatScope scope = ChatScope::kNearby;
    std::string agent_id;
    std::string name;
};

// --- Panel tuning -----------------------------------------------------
struct ChatScopeConfig {
    std::size_t max_targets = 32;  // whisper-target rows listed
};

// max_targets in [1, 512].
bool valid_chat_scope_config(const ChatScopeConfig& cfg);

// --- Panel geometry ---------------------------------------------------
// One row is 0.1 m high; the panel is 0.9 m wide. The height
// is row_count() * kChatScopeRowHeightM, recomputed by
// refresh() from the live roster and the current scope.
inline constexpr double kChatScopeRowHeightM = 0.1;
inline constexpr double kChatScopeWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings, teleport, and friends panels. The height is
// filled in by refresh() from the live row count (4 rows at
// start: three scopes + Close). The caller may pass any valid
// UiPanel instead.
UiPanel default_chat_scope_panel(int panel_id = 0);

// --- Chat scope selector ----------------------------------------------
// Owns the panel geometry, the visibility flag, and the current
// scope + whisper target; the roster and the rig are the app's,
// held as non-owning pointers. events() returns this click's
// events after handle_click() / handle_ui_event(); a refused
// click leaves the scope alone and sets last_error. The panel
// is valid only when built on a non-null roster, a non-null
// rig, a valid config, and a valid UiPanel; an invalid panel
// refuses every click.
class ChatScopeSelector {
public:
    ChatScopeSelector(SocialRoster* roster, AvatarRig* rig,
                      const UiPanel& panel,
                      const ChatScopeConfig& config = ChatScopeConfig());
    ChatScopeSelector(SocialRoster* roster, AvatarRig* rig,
                      const ChatScopeConfig& config = ChatScopeConfig());

    // True when the panel was built on a live roster, a live
    // rig, a valid config, and a valid panel. False panels
    // refuse every click.
    bool is_valid() const { return valid_; }

    // The live row count: three scope rows, plus the listed
    // whisper targets while the scope is Whisper, plus the
    // Close row (4 with no targets). 0 when the panel is
    // invalid.
    int row_count() const;

    // The kind of a row: kScope for rows 0..2, kTarget for
    // the whisper-target rows (Whisper scope only), kClose
    // for the last row, kInvalid out of range.
    ChatScopeRowKind row_kind(int row) const;

    // The scope of a scope row (kNearby / kWhisper / kShout for
    // rows 0 / 1 / 2), kNearby for any other row. Never fails.
    static ChatScope scope_for_row(int row);

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // region, chat, details, and mute panels, with the same
    // +1e-9 epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Nearby (20 m)" / "Whisper (10 m)" / "Shout (100 m)"
    // for the scope rows, with " [current]" on the current
    // scope; "Name — 12.3 m" for a target row, with
    // " [target]" on the selected target; "Close" for the
    // last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The frame loop calls this once per
    // frame (the roster moves every frame); the constructor
    // calls it once, and a scope change refreshes the
    // geometry itself (apply_scope / set_whisper_target),
    // so the height never lags a click that adds or drops
    // the target rows. Row labels and clicks read the live
    // roster regardless, so only the geometry can go stale
    // — and only until the next refresh().
    void refresh();

    // The scope the next message goes to, and the whisper
    // target when the scope is Whisper (empty id when the
    // scope has no target — Nearby / Shout, or Whisper with
    // an empty roster).
    ChatScope scope() const { return scope_; }
    const std::string& whisper_target_id() const {
        return whisper_target_id_;
    }
    // The display name picked for the whisper target ("" with
    // no target); the stored name even after the target left.
    const std::string& whisper_target_name() const {
        return whisper_target_name_;
    }

    // True when a message can be sent with the current scope:
    // always true for Nearby / Shout, true for Whisper only
    // when the target is listed in the roster right now.
    bool ready_to_send() const;
    // True when the whisper target is stored but no longer
    // listed in the roster (a left avatar). False with no
    // target or a listed target.
    bool whisper_target_left() const;

    // Set the scope directly (the app's restore path — the
    // clicks are the wearer's path). Setting Whisper keeps
    // the stored target when it is still listed, otherwise
    // picks the nearest avatar when one is nearby (an empty
    // roster leaves no target); setting Nearby / Shout clears
    // the target. Emits no event. Returns false (scope
    // untouched) on an invalid panel or an out-of-range
    // scope.
    bool set_scope(ChatScope scope);
    // Set the whisper target directly (the app's restore
    // path). The scope becomes Whisper. Emits no event.
    // Returns false (scope and target untouched) on an
    // invalid panel, an empty id, or an id not listed in
    // the roster.
    bool set_whisper_target(const std::string& agent_id);

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. A scope row sets
    // the scope and emits kScopeChanged (a click on the
    // scope that is already current is a no-op success with
    // no event); a target row sets the whisper target and
    // emits kTargetChanged; the Close row hides the panel
    // and emits kClosed. Refuses a hidden or invalid panel,
    // a non-finite u/v, a v outside [0, 1], or a target row
    // whose avatar left since the panel was drawn; a refused
    // click leaves the scope alone. Returns true when a
    // row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // One line for the mirror window: "chat scope: nearby
    // (20 m)", "chat scope: whisper to Ada (10 m)",
    // "chat scope: whisper (no target)", "chat scope:
    // shout (100 m)" — the stored target name + " (left)"
    // when the target left — or "scope panel: invalid"
    // when the panel is invalid.
    std::string summary_line() const;

    const UiPanel& panel() const { return panel_; }
    SocialRoster* roster() const { return roster_; }
    AvatarRig* rig() const { return rig_; }
    const ChatScopeConfig& config() const { return config_; }
    const std::vector<ChatScopeEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(ChatScopeEventKind kind);
    static const char* row_kind_name(ChatScopeRowKind kind);

private:
    // The avatar ids in target-row order (ground-plane
    // nearest first from the rig's feet, at most
    // max_targets — the friends panel's ordering, ties by
    // id), or false when the roster lookup failed (leaves
    // `out` alone).
    bool target_ids(std::vector<std::string>* out) const;
    // The presence record for a target row, or false when
    // the row is not a target row or the avatar left since
    // the panel was drawn (leaves `out` alone).
    bool presence_for_row(int row, AvatarPresence* out) const;
    // Ground-plane distance in metres from the rig's feet
    // to an avatar's feet (z ignored, like the radar and
    // the friends panel).
    double distance_to(const AvatarPresence& presence) const;
    // Apply a scope change from a click or set_scope():
    // Whisper keeps a listed stored target, otherwise picks
    // the nearest avatar when one is nearby; Nearby / Shout
    // clears the target. No event. Returns false only when
    // the scope is out of range.
    bool apply_scope(ChatScope scope);
    // The nearest listed avatar's id, or false when the
    // roster is empty / the lookup failed (leaves `out`
    // alone).
    bool nearest_target_id(std::string* out) const;

    SocialRoster* roster_ = nullptr;
    AvatarRig* rig_ = nullptr;
    UiPanel panel_{};
    ChatScopeConfig config_;
    bool valid_ = false;
    bool visible_ = true;
    ChatScope scope_ = ChatScope::kNearby;
    std::string whisper_target_id_;
    std::string whisper_target_name_;
    mutable std::string last_error_;
    std::vector<ChatScopeEvent> events_;
};

}  // namespace lpoculus
