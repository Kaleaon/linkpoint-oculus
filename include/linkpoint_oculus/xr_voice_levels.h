// xr_voice_levels.h — M9 voice level meter.
//
// The M9.7 logic half: the roster's speaking levels as a
// readout in the headset and on the mirror window — who is
// loud, who is quiet, a per-avatar level bar. Display logic
// only: the meter reads the levels the M4 roster already
// holds (voice_level 0..1 per presence record, refreshed by
// the core's presence updates) and the wearer's own mic
// level, which the app feeds with set_local_level() once the
// core reports it. There is no lp_* voice surface in
// linkpoint-base yet — the levels themselves wait on it
// (follow-up, not a blocker); the meter invents no voice
// protocol and never talks to the grid.
//   * liveness — a remote level is live while the roster
//     still holds the avatar and now_s - last_seen_s does
//     not exceed the roster's own stale_after_s (the same
//     exclusive boundary the roster's prune_stale uses, so
//     the meter and the roster agree on who is still here).
//     The local mic level is live for local_timeout_s after
//     its last report (inclusive boundary, like the chat
//     bubble lifetime).
//   * muted — a muted avatar shows no level at all: the
//     wearer hears nothing from them, so a bar would lie
//     about what reaches the wearer. The roster still stores
//     their level; the meter skips muted ids. Unmuting
//     restores the readout without a fresh report.
//   * loud / quiet — loud_at and quiet_below split the
//     0..1 range: level >= loud_at is loud, level <
//     quiet_below is quiet, the middle is neither. Both
//     thresholds are config, with loud_at > quiet_below.
//   * the lines — level_lines(now_s) is the readout the
//     mirror window and the in-headset panel draw: one line
//     per live level, loudest first, ties by display name
//     ("You" for the wearer), capped at max_display:
//     "Alice [########--] 0.80". The bar has bar_width
//     cells, filled = floor(level * width + 1e-9), so 1.0
//     fills the bar and 0.5 fills exactly half of a 10-cell
//     bar. loudest_line(now_s) is the one-line headline:
//     "Loudest: Alice (0.80)", "" when nothing is live.
// The clock is absolute seconds, like the typing indicator
// and the chat log: set_local_level() takes a now_s, a
// backwards clock is refused and leaves the state
// untouched, and a non-finite now is refused. Queries never
// set an error. Nothing here calls OpenXR, nothing renders,
// and nothing talks to the grid. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset and a
// real voice feed.
// Levels are 0..1; a query for a level that is not live
// returns -1.0 (an unambiguous sentinel, since no real
// level is negative).
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_social.h"

namespace lpoculus {

// --- Voice level tuning -------------------------------------------------
// loud_at: a level at or above this counts as loud.
// quiet_below: a level below this counts as quiet.
// max_display: cap on the lines level_lines() returns.
// bar_width: cells in the level bar. local_timeout_s: how
// long the wearer's mic level stays live without a refresh.
struct VoiceLevelConfig {
    double loud_at = 0.6;
    double quiet_below = 0.15;
    std::size_t max_display = 32;
    int bar_width = 10;
    double local_timeout_s = 2.0;
};

// 0 <= quiet_below < loud_at <= 1, max_display in [1, 512],
// bar_width in [1, 40], local_timeout_s in (0, 3600], all
// finite.
bool valid_voice_level_config(const VoiceLevelConfig& cfg);

// --- Voice level meter --------------------------------------------------
// A read-only view over one SocialRoster plus the wearer's
// own mic level. The meter owns no roster state — it asks
// the roster for its ids (nearest with a limit of the roster
// count) and reads each record with get() — so a level the
// core stops refreshing goes stale here exactly when the
// roster would prune it.
class VoiceLevelMeter {
public:
    explicit VoiceLevelMeter(const SocialRoster* roster,
                             const VoiceLevelConfig& config =
                                 VoiceLevelConfig())
        : roster_(roster), config_(config) {}

    // False when the roster is null or the config is invalid;
    // every query below then reads as "nothing live".
    bool is_valid() const;

    // Record the wearer's mic level at now_s. Refuses an
    // invalid meter (a null roster or a bad config), a
    // non-finite now, a backwards clock, or a non-finite
    // level / a level outside [0, 1] — leaving the state
    // untouched and setting last_error.
    bool set_local_level(double level, double now_s);

    // The wearer's mic level at now_s, or -1.0 when the meter
    // is invalid, no level was ever set, or the last report
    // is older than local_timeout_s (the boundary is
    // inclusive — exactly at the timeout the level still
    // lives, like the chat bubble lifetime). A pure query:
    // never sets an error. A now_s before the last report
    // reads -1.0.
    double local_level(double now_s) const;
    bool local_live(double now_s) const;
    // True when the wearer's live level is at or above
    // loud_at / below quiet_below. False when not live.
    bool local_loud(double now_s) const;
    bool local_quiet(double now_s) const;

    // One avatar's live level at now_s, or -1.0 when the
    // meter is invalid, the id is not in the roster, the
    // avatar is muted, or its level is stale (now_s -
    // last_seen_s past the roster's stale_after_s, the
    // boundary exclusive like the roster's own prune). A
    // pure query: never sets an error. A now_s before the
    // record's last_seen_s reads -1.0.
    double level_of(const std::string& agent_id, double now_s) const;
    bool has_level(const std::string& agent_id, double now_s) const;
    // True when the avatar's live level is at or above
    // loud_at / below quiet_below. False when not live.
    bool is_loud(const std::string& agent_id, double now_s) const;
    bool is_quiet(const std::string& agent_id, double now_s) const;

    // How many live levels there are at now_s (remote
    // avatars plus the wearer when live).
    std::size_t count(double now_s) const;

    // The readout lines at now_s, loudest first, ties by
    // display name ascending ("You" for the wearer), at most
    // max_display of them. Each line is
    // "<name> [<bar>] <level>" with the level at two
    // decimals — e.g. "Alice [########--] 0.80". Empty when
    // nothing is live. A pure query: never sets an error.
    std::vector<std::string> level_lines(double now_s) const;

    // The one-line headline at now_s: "Loudest: Alice
    // (0.80)" — "You" when the wearer is loudest — or ""
    // when nothing is live. A pure query: never sets an
    // error.
    std::string loudest_line(double now_s) const;
    // The loudest avatar's display name at now_s ("You" when
    // the wearer is loudest), or "" when nothing is live.
    std::string loudest_name(double now_s) const;
    // The loudest live level at now_s, or -1.0 when nothing
    // is live.
    double loudest_level(double now_s) const;

    const VoiceLevelConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    struct LiveLevel {
        std::string agent_id;  // empty for the wearer
        std::string display_name;
        double level = 0.0;
    };

    // Every live level at now_s, loudest first, ties by
    // display name ascending. Empty when the meter is
    // invalid.
    std::vector<LiveLevel> live_levels(double now_s) const;
    // One readout line for one live level.
    std::string line_for(const LiveLevel& entry) const;

    const SocialRoster* roster_ = nullptr;
    VoiceLevelConfig config_;
    mutable std::string last_error_;
    bool has_local_level_ = false;
    double local_level_ = 0.0;
    double local_last_report_s_ = 0.0;
    double last_now_s_ = 0.0;
    bool has_clock_ = false;
};

}  // namespace lpoculus
