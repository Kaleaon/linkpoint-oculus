// xr_idle.h — M6 idle / auto-away.
//
// The M6.7 logic half: the idle timer that watches for the
// wearer going quiet in the headset, so the viewer can mark
// them away — the shell-side state behind an auto-away
// indicator. The frame loop calls note_activity() on every
// controller input (button edge, thumbstick move, trigger,
// squeeze — the xr_input seam's edges are the activity
// source; headset movement alone does not count, so a
// wearer who sits still looking around is still idle) and
// update() once per frame with the session clock; this class
// owns the timer and the away state:
//   * kActive — input within the threshold;
//   * kAway — no input for longer than the threshold.
// The threshold defaults to 600 s (10 minutes) and is
// settable in [30, 3600] s. The away boundary is exclusive,
// like the family's other thresholds: idle exactly at the
// threshold stays active, idle past it goes away, so a
// frame landing exactly on the boundary does not flicker
// the state.
// Activity while away returns the tracker to active
// (kReturned) — auto-away clears on the next input, as the
// queue requires. The clock is the session clock in seconds
// (the same clock the chat log and frame timing use): every
// mutating call refuses a non-finite time, a negative time,
// or a time earlier than the latest time already seen
// (a backwards clock is a broken clock, not idle time),
// leaving the state untouched and setting last_error. A
// refused call emits no events. Before any activity is
// noted the tracker reads as idle since 0.0 — the caller
// notes activity at session start, so a fresh tracker that
// never hears input goes away on schedule, honestly.
// Whether away is reported to the grid waits on the lp_*
// presence surface in linkpoint-base, which does not exist
// yet (follow-up, not a blocker) — this class reports the
// state; it sends nothing. Nothing here calls OpenXR and
// nothing renders: the mirror-window status line and the
// in-headset away indicator are the Windows-gated next
// chunks. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// it against a real headset.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- Idle tuning ----------------------------------------------------------
// away_after_s: seconds of no input before the tracker goes
// away (default 600 s, 10 minutes).
struct IdleConfig {
    double away_after_s = 600.0;
};

// away_after_s in [kMinAwayAfterS, kMaxAwayAfterS].
bool valid_idle_config(const IdleConfig& cfg);

// --- Idle states ----------------------------------------------------------
// kActive: input within the threshold. kAway: no input for
// longer than the threshold.
enum class IdleState : int {
    kActive = 0,
    kAway = 1,
};

// --- Idle events ----------------------------------------------------------
// One call's events, in order. kWentAway carries the idle
// seconds at the transition; kReturned carries the idle
// seconds the return ended; kReset carries 0.
enum class IdleEventKind : int {
    kWentAway = 0,
    kReturned = 1,
    kReset = 2,
};

struct IdleEvent {
    IdleEventKind kind = IdleEventKind::kWentAway;
    double idle_s = 0.0;
};

// --- Idle tracker ---------------------------------------------------------
// Owns the last-activity time, the away state, and the
// counts. Every mutating call clears events() first and
// then pushes that call's events, so events() always reads
// as "what this call did". A refused call leaves the state
// untouched and sets last_error.
class IdleTracker {
public:
    // The smallest / largest away threshold the setter
    // accepts, in seconds: 30 s is the shortest away that
    // means anything, an hour is the longest worth waiting.
    static constexpr double kMinAwayAfterS = 30.0;
    static constexpr double kMaxAwayAfterS = 3600.0;
    // The default threshold: 10 minutes.
    static constexpr double kDefaultAwayAfterS = 600.0;

    explicit IdleTracker(const IdleConfig& config = IdleConfig())
        : config_(config) {}

    // Note controller input at now_s: the last-activity
    // time moves to now_s. Refuses a non-finite or negative
    // time, a time earlier than the latest time already
    // seen, or a bad config (last_error set, the state
    // untouched, no event). On success, if the tracker was
    // away it returns to active and emits one kReturned
    // carrying the idle seconds the return ended; while
    // active it emits no event.
    bool note_activity(double now_s);

    // Advance the timer to now_s (the frame loop calls this
    // once per frame): if the tracker is active and the
    // idle time is past the threshold it goes away and
    // emits one kWentAway carrying the idle seconds. Refuses
    // a non-finite or negative time, a time earlier than
    // the latest time already seen, or a bad config
    // (last_error set, the state untouched, no event). A
    // tracker already away stays away and emits nothing.
    bool update(double now_s);

    // Set the away threshold in seconds. Refuses a
    // non-finite value or one outside
    // [kMinAwayAfterS, kMaxAwayAfterS] (last_error set, the
    // old threshold kept). On success the state is
    // unchanged — a tracker already idle past the new
    // threshold goes away on the next update(), not here.
    // A valid new threshold also repairs a bad config.
    bool set_away_after_s(double seconds);

    // Reset the tracker at now_s: the last-activity time
    // becomes now_s and the state returns to active.
    // Refuses a non-finite or negative time, a time earlier
    // than the latest time already seen, or a bad config
    // (last_error set, the state untouched, no event). On
    // success emits one kReset.
    bool reset(double now_s);

    // The current away state.
    IdleState state() const { return state_; }
    // True when the state is kAway.
    bool is_away() const { return state_ == IdleState::kAway; }
    // Seconds since the last noted activity at now_s
    // (now_s - last_activity_s()); 0.0 when now_s is
    // non-finite or earlier than the last activity.
    double idle_seconds(double now_s) const;
    // The last activity time in session seconds; 0.0
    // before any activity is noted.
    double last_activity_s() const { return last_activity_s_; }
    // The latest session time any call has seen; the
    // backwards-clock floor for the next call.
    double last_seen_s() const { return last_seen_s_; }
    // note_activity() calls landed since construction /
    // reset().
    uint64_t activity_count() const { return activity_count_; }
    // update() calls landed since construction / reset().
    uint64_t update_count() const { return update_count_; }
    // Times the tracker went away since construction /
    // reset().
    uint64_t away_count() const { return away_count_; }

    // The one-line status string the mirror window prints:
    // "active, idle <n> s" or "away, idle <n> s" with the
    // idle seconds as whole seconds at now_s. Examples:
    // "active, idle 12 s", "away, idle 642 s".
    std::string status_line(double now_s) const;

    const IdleConfig& config() const { return config_; }
    const std::vector<IdleEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* state_name(IdleState state);
    static const char* event_name(IdleEventKind kind);

private:
    // Validates now_s against the session clock: finite,
    // >= 0, and not earlier than the latest time seen.
    // Sets last_error and returns false on refusal.
    bool valid_now(double now_s) const;

    IdleConfig config_;
    mutable std::string last_error_;
    IdleState state_ = IdleState::kActive;
    double last_activity_s_ = 0.0;
    double last_seen_s_ = 0.0;
    uint64_t activity_count_ = 0;
    uint64_t update_count_ = 0;
    uint64_t away_count_ = 0;
    std::vector<IdleEvent> events_;
};

}  // namespace lpoculus
