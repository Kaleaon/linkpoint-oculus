// xr_play_time_session.h — M11 play-time session wiring.
//
// The M11.3 logic half: the join between the M8.6 SessionClock
// and the M8.6 PlayTimeStore that M8 documented but left to the
// app. One object, one lifecycle:
//
//   * construction loads the persisted total from the store
//     into the clock (the store's number becomes the clock's
//     accumulated total, so a live session adds on top of what
//     earlier runs already banked);
//   * start_session(now) starts the clock when the wearer
//     enters the world;
//   * stop_session(now) stops the clock when they leave and
//     writes the finished session's elapsed back to the store
//     immediately, so the total actually accumulates across
//     sessions instead of the store and the clock sitting
//     unwired — a crash right after a session still leaves
//     the play-time on disk, because the store writes
//     through on every add.
//
// The session owns its clock and holds the store as a
// non-owning pointer (the app owns the store — it chose the
// file path). A null store makes an invalid session: every
// mutating call refuses and sets last_error, and the readouts
// read what is known for sure (elapsed 0, total 0, persisted
// 0). The clock is always reachable through clock() — the
// M10.6 summary takes it from here — and the store through
// store().
//
// The refusals are the clock's refusals: a non-finite or
// negative time, a time earlier than the latest time already
// seen, a start while a session is already running, a stop
// with no session running — each leaves the clock and the
// store untouched and sets last_error. A stop whose store
// write is refused is the one case where the two halves
// disagree: the session IS stopped (the clock banked it in
// memory), only the persisted file is behind, and the
// session reports false with last_error set so the app
// knows. In practice the store cannot refuse a finished
// session — its add refuses only a non-finite or negative
// number, and the clock's elapsed is always finite and
// >= 0 — so that branch is defensive, and a failed file
// write inside the store still leaves the in-memory total
// right (the store's own contract).
//
// reset_for_new_wearer(now) resets the clock only: the
// accumulated total returns to 0, the running session (if
// any) is dropped without adding to the total, the session
// count returns to 0. It does NOT touch the store — the
// persisted total is per-user, and a genuinely different
// wearer gets a fresh PlayTimeSession on their own store
// file; resetting here and then stopping a session would
// add the new wearer's time onto the old wearer's persisted
// total. The app uses this when the same wearer starts
// fresh in-process, not when the wearer changes.
//
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: play-time is the shell's own clock,
// not a grid statistic, and no lp_* surface is involved.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET
// until a Windows + Rift run proves it against a real
// headset.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_session_clock.h"

namespace lpoculus {

// --- Play-time session ------------------------------------------------
// Joins a PlayTimeStore and a SessionClock for one wearer's
// run: the store's persisted total seeds the clock at
// construction, and every finished session's elapsed is
// written back to the store at stop.
class PlayTimeSession {
public:
    // Build the session on the app's store (non-owning). The
    // store's persisted total becomes the clock's accumulated
    // total immediately. A null store makes an invalid
    // session — every mutating call refuses.
    explicit PlayTimeSession(PlayTimeStore* store);

    // True when the session was built on a live store. False
    // sessions refuse every mutating call.
    bool is_valid() const { return valid_; }

    // Start a session at now_s (the app calls this when the
    // wearer enters the world). Refuses on an invalid
    // session or when the clock refuses (a bad time, a
    // backwards clock, a session already running) — the
    // clock and the store untouched, last_error set, no
    // event. On success emits one kStarted on the clock.
    bool start_session(double now_s);

    // Stop the running session at now_s: the clock stops
    // and banks the session, then the finished session's
    // elapsed is added to the store (write-through). Refuses
    // on an invalid session or when the clock refuses (a
    // bad time, a backwards clock, no session running) —
    // the clock and the store untouched, last_error set, no
    // event. If the store refuses the finished session,
    // returns false with last_error set — but the session
    // is still stopped and the clock's in-memory total
    // still includes it; only the persisted file is behind.
    // On success emits one kStopped on the clock, carrying
    // the session's elapsed seconds.
    bool stop_session(double now_s);

    // Forget the clock's sessions and total at now_s (the
    // app calls this when the same wearer starts fresh
    // in-process). Refuses on an invalid session or when
    // the clock refuses — the clock untouched, last_error
    // set, no event. The store is NOT touched: the
    // persisted total stays as it was, and a genuinely
    // different wearer gets a fresh PlayTimeSession on
    // their own store file instead. On success emits one
    // kReset on the clock.
    bool reset_for_new_wearer(double now_s);

    // True while a session is running.
    bool is_running() const { return clock_.is_running(); }
    // Sessions started since construction / reset.
    uint64_t session_count() const { return clock_.session_count(); }
    // The last finished session's elapsed seconds; 0.0
    // before any session stops.
    double last_session_s() const { return clock_.last_session_s(); }

    // Seconds in-world this session at now_s (the clock's
    // readout: 0.0 on a bad time or before the start).
    double elapsed_s(double now_s) const { return clock_.elapsed_s(now_s); }
    // Total play-time at now_s: the persisted total plus
    // every finished session plus the live session's
    // elapsed while running (the clock's readout: the
    // banked total alone on a bad time).
    double total_play_s(double now_s) const {
        return clock_.total_play_s(now_s);
    }
    // The persisted total in the store: what the next run
    // will seed from. 0.0 on an invalid session.
    double persisted_total_s() const {
        return valid_ ? store_->total_s() : 0.0;
    }

    // The one-line status string the mirror window prints:
    // "in-world 1:23:45, total 5:01:03".
    std::string status_line(double now_s) const {
        return clock_.status_line(now_s);
    }
    // The in-VR readout lines: "In-world: 1:23:45" and
    // "Total play-time: 5:01:03".
    std::string in_world_line(double now_s) const {
        return clock_.in_world_line(now_s);
    }
    std::string total_line(double now_s) const {
        return clock_.total_line(now_s);
    }

    // This call's events on the clock, in order — what
    // start_session / stop_session / reset_for_new_wearer
    // did. A refused call leaves this empty.
    const std::vector<SessionClockEvent>& events() const {
        return clock_.events();
    }

    // The clock this session runs (always live, even on an
    // invalid session — it just never starts). The M10.6
    // summary takes it from here.
    SessionClock* clock() { return &clock_; }
    const SessionClock* clock() const { return &clock_; }
    // The store this session writes back to (null on an
    // invalid session).
    PlayTimeStore* store() { return store_; }
    const PlayTimeStore* store() const { return store_; }
    const std::string& last_error() const { return last_error_; }

private:
    SessionClock clock_;
    PlayTimeStore* store_ = nullptr;
    bool valid_ = false;
    mutable std::string last_error_;
};

}  // namespace lpoculus
