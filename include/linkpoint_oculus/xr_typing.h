// xr_typing.h — M9 typing indicator.
//
// The M9.5 logic half: who is typing, in the headset and on
// the mirror window. Two halves, both display logic only:
//   * local — the wearer's own typing state, derived from the
//     M6 keyboard draft. A keystroke counts while the draft
//     is non-empty and the last keystroke is recent (within
//     local_idle_after_s); typing stops when the draft empties
//     (submit / dismiss / backspace to empty) or the wearer
//     goes quiet. The keyboard already emits the keystroke
//     events — this module emits no events for local typing,
//     it only answers the question "am I typing now".
//   * remote — one typing record per nearby avatar, fed by
//     the core once it reports typing state (there is no
//     lp_* typing surface in linkpoint-base yet — set_remote_
//     typing() is the shell-side slot the core calls will
//     feed when that surface lands). A record expires
//     remote_timeout_s after its last report (prune() drops
//     it, with a kTypingExpired event at the exact expiry
//     time); the app clears a record when the roster reports
//     the avatar left (clear_remote_typing() on the roster's
//     kAvatarLeft event).
//   * the line — typing_line(now_s) is the one line the
//     mirror window and the in-headset readout draw: "You
//     are typing…", "Alice is typing…", "You and Alice are
//     typing…", "Alice, Bob and 1 other are typing…".
//     Names are stored with the record (the roster owns the
//     canonical name; the indicator keeps the name it was
//     last told, refreshed on every report).
// The clock is absolute seconds, like the chat log, the
// toast queue and the gesture player: mutating calls take a
// now_s, a backwards clock is refused and leaves the state
// untouched, and a non-finite now is refused. Queries never
// set an error. Nothing here calls OpenXR, nothing renders,
// and nothing talks to the grid — the shell invents no
// typing protocol. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// it against a real headset and a real typing feed.
// Times are seconds, >= 0.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_keyboard.h"

namespace lpoculus {

// --- Typing tuning ----------------------------------------------------
// local_idle_after_s: a local keystroke still counts as typing
// this long after it happened (the wearer going quiet clears
// the indicator even with a draft still open). remote_timeout_s:
// a remote avatar's typing record expires this long after its
// last report. max_typers: cap on live remote typing records;
// a new id past the cap is refused.
struct TypingConfig {
    double local_idle_after_s = 5.0;
    double remote_timeout_s = 10.0;
    std::size_t max_typers = 64;
};

// local_idle_after_s in (0, 60], remote_timeout_s in (0, 3600],
// max_typers in [1, 512].
bool valid_typing_config(const TypingConfig& cfg);

// --- Typing events ----------------------------------------------------
// One call's events, in order. kTypingStarted / kTypingStopped
// carry the avatar id and the now_s the call was made with;
// kTypingExpired carries the exact expiry time (last report +
// remote_timeout_s) — the prune may have landed after it.
// Local typing changes emit no events (the keyboard already
// reports the keystrokes).
enum class TypingEventKind : int32_t {
    kTypingStarted = 0,
    kTypingStopped = 1,
    kTypingExpired = 2,
};

struct TypingEvent {
    TypingEventKind kind = TypingEventKind::kTypingStarted;
    std::string agent_id;
    double at_s = 0.0;
};

// --- Typing indicator -------------------------------------------------
// Owns the local typing state and the live remote typing
// records. Every mutating call clears events() first and then
// pushes that call's events, so events() always reads as
// "what this call did". A refused call leaves the state
// untouched and sets last_error.
class TypingIndicator {
public:
    explicit TypingIndicator(const TypingConfig& config = TypingConfig())
        : config_(config) {}

    // Record local keyboard activity at now_s: whether the
    // draft is non-empty right now. Called by the app after
    // every keyboard press (and after a submit / dismiss,
    // which empties the draft). Refuses a bad config, a
    // non-finite now, or a backwards clock (leaves the state
    // untouched, sets last_error).
    bool note_local_activity(bool draft_non_empty, double now_s);

    // Convenience for the keyboard path: records the
    // keyboard's current draft state at now_s. Same
    // refusals as note_local_activity().
    bool note_local_keystroke(const VrKeyboard& keyboard, double now_s);

    // True while the wearer is typing at now_s: a keystroke
    // was recorded, the draft was non-empty at that keystroke,
    // and now_s - last keystroke is within local_idle_after_s
    // (the boundary is inclusive — exactly at the idle time
    // still counts as typing, like the chat bubble lifetime).
    // A pure query: never sets an error, never advances the
    // clock. A now_s before the last keystroke reads false.
    bool local_typing(double now_s) const;

    // Mark one avatar typing at now_s (a new record emits
    // kTypingStarted; a refresh updates the stored display
    // name and the last-report time and emits nothing).
    // Refuses an invalid agent id / display name (non-empty,
    // <= 128 chars), a bad config, a non-finite now, a
    // backwards clock, or a new id when the live records are
    // at max_typers — leaving the state untouched and setting
    // last_error.
    bool set_remote_typing(const std::string& agent_id,
                           const std::string& display_name, double now_s);

    // Clear one avatar's typing record. Emits kTypingStopped
    // when it was typing. Returns false (no event, no error)
    // when the id is not typing — that is a normal state, not
    // an error. The app calls this on the roster's kAvatarLeft
    // event. Refuses only a bad config or a non-finite /
    // backwards now (returns false, sets last_error).
    bool clear_remote_typing(const std::string& agent_id, double now_s);

    // Drop every record whose now_s - last report exceeds
    // remote_timeout_s; returns how many were dropped. Emits
    // kTypingExpired per dropped record, at its exact expiry
    // time. The expiry boundary is exclusive — exactly at the
    // timeout the record still lives, like the roster's stale
    // prune. Refuses a bad config or a non-finite / backwards
    // now (returns 0, sets last_error).
    std::size_t prune(double now_s);

    // Whether the avatar is typing at now_s (live: past the
    // timeout reads false even before prune() runs). A pure
    // query: never sets an error.
    bool is_typing(const std::string& agent_id, double now_s) const;

    // Live remote typers at now_s, in first-reported order.
    std::size_t remote_count(double now_s) const;
    // Agent ids of the live remote typers at now_s, in
    // first-reported order.
    std::vector<std::string> typing_ids(double now_s) const;

    // One line for the mirror window / in-headset readout:
    // "" when nobody is typing, "You are typing…" for the
    // wearer alone, "Alice is typing…" for one remote typer,
    // "You and Alice are typing…" / "Alice and Bob are
    // typing…" for two, "Alice, Bob and 1 other are
    // typing…" for three or more (the first two names, then
    // the count of the rest). A pure query: never sets an
    // error.
    std::string typing_line(double now_s) const;

    // Clear the local state and every remote record. Silent
    // (no events), always succeeds.
    void clear();

    const std::vector<TypingEvent>& events() const { return events_; }
    const TypingConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(TypingEventKind kind);

private:
    struct RemoteTyper {
        std::string agent_id;
        std::string display_name;
        double last_report_s = 0.0;
    };

    // A record is live at now_s while now_s - last_report_s
    // does not exceed remote_timeout_s.
    bool live_at(const RemoteTyper& typer, double now_s) const;
    RemoteTyper* find_typer(const std::string& agent_id);
    const RemoteTyper* find_typer(const std::string& agent_id) const;

    TypingConfig config_;
    mutable std::string last_error_;
    bool has_local_keystroke_ = false;
    bool local_draft_non_empty_ = false;
    double local_last_keystroke_s_ = 0.0;
    std::vector<RemoteTyper> typers_;
    std::vector<TypingEvent> events_;
    double last_now_s_ = 0.0;
    bool has_clock_ = false;
};

}  // namespace lpoculus
