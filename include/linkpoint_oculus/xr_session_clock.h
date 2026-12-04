// xr_session_clock.h — M8 session clock / play-time.
//
// The M8.6 logic half: how long the wearer has been in-world
// this session, and how long they have played in total — the
// answer to "how long have I been in here?" for someone in a
// headset who cannot glance at a desktop clock. The app starts
// the clock when the wearer enters the world (after login) and
// stops it when they leave (logout / quit); the mirror window
// prints status_line() and the in-headset readout prints
// in_world_line() + total_line(). Two classes, the family's
// usual split between logic and persistence:
//   * SessionClock — the live timer: start / stop / reset on
//     the session clock, elapsed this session, total play-time
//     across sessions in this process run, and the H:MM:SS
//     formatting. Pure shell timekeeping on the app's clock;
//     no grid traffic, no OpenXR calls, nothing renders.
//   * PlayTimeStore — the persisted total: one
//     "total_s=<seconds>" line in play_time.txt, in the same
//     per-user app-data dir and the same style as
//     ComfortSettingsStore (17 significant digits, so a save /
//     load round-trip is exact; missing file means 0; malformed
//     lines and unknown keys ignored; a bad value leaves the
//     stored total alone):
//       Windows: %LOCALAPPDATA%\Linkpoint\play_time.txt
//       Linux console build: ~/.local/share/linkpoint/play_time.txt
//     No secrets ever live in it — one shell number. The app's
//     wiring lives in PlayTimeSession (xr_play_time_session.h,
//     M11.3): at construction the store's total becomes the
//     clock's accumulated total through set_total_play_s(),
//     and at session stop the finished session's elapsed is
//     added back through add_session_s(). The clock itself
//     never touches the file and the store never touches the
//     clock — the session joins them.
// The clock is the session clock in seconds (the same clock
// the idle tracker, chat log, and frame timing use): every
// mutating call refuses a non-finite time, a negative time,
// or a time earlier than the latest time already seen (a
// backwards clock is a broken clock, not play-time), leaving
// the state untouched and setting last_error. A refused call
// emits no events. The elapsed / total boundaries are
// inclusive here, unlike the family's exclusive thresholds:
// time is continuous, so a session that ends exactly at its
// start lasted 0 s and a total read at the exact stop second
// already includes the session — there is nothing to flicker.
// A zero-length session (start and stop at the same second)
// counts as a session with 0 s elapsed. Nothing here calls
// OpenXR and nothing talks to the grid. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- Session clock events ---------------------------------------------
// One call's events, in order. kStarted carries 0; kStopped
// carries the finished session's elapsed seconds; kReset
// carries 0.
enum class SessionClockEventKind : int {
    kStarted = 0,
    kStopped = 1,
    kReset = 2,
};

struct SessionClockEvent {
    SessionClockEventKind kind = SessionClockEventKind::kStarted;
    double seconds = 0.0;
};

// --- Session clock ----------------------------------------------------
// Owns the running state, the current session's start, the
// last finished session's elapsed, and the accumulated
// play-time. Every mutating call clears events() first and
// then pushes that call's events, so events() always reads
// as "what this call did". A refused call leaves the state
// untouched and sets last_error.
class SessionClock {
public:
    SessionClock() = default;

    // Start a session at now_s (the app calls this when the
    // wearer enters the world). Refuses a non-finite or
    // negative time, a time earlier than the latest time
    // already seen, or a start while a session is already
    // running (last_error set, the state untouched, no
    // event). On success emits one kStarted.
    bool start(double now_s);

    // Stop the running session at now_s: the session's
    // elapsed adds to the accumulated play-time and becomes
    // the last finished session's elapsed. Refuses a
    // non-finite or negative time, a time earlier than the
    // latest time already seen, or a stop with no session
    // running (last_error set, the state untouched, no
    // event). On success emits one kStopped carrying the
    // session's elapsed seconds.
    bool stop(double now_s);

    // Forget everything at now_s: the accumulated play-time
    // returns to 0, the running session (if any) is dropped
    // without adding to the total, the session count returns
    // to 0. Refuses a non-finite or negative time, or a time
    // earlier than the latest time already seen (last_error
    // set, the state untouched, no event). On success emits
    // one kReset. The app uses this when a different wearer
    // logs in; it does not touch the persisted total — that
    // is the store's job.
    bool reset(double now_s);

    // Take the total play-time the store loaded at startup
    // as this clock's accumulated total. Refuses a
    // non-finite or negative total (last_error set, the
    // accumulated total untouched). Allowed while a session
    // is running — the live session adds on top of it.
    bool set_total_play_s(double seconds);

    // True while a session is running.
    bool is_running() const { return running_; }
    // Sessions started since construction / reset().
    uint64_t session_count() const { return session_count_; }
    // The running session's start in session seconds; 0.0
    // before any session starts.
    double start_s() const { return start_s_; }
    // The last finished session's elapsed seconds; 0.0
    // before any session stops.
    double last_session_s() const { return last_session_s_; }
    // The latest session time any call has seen; the
    // backwards-clock floor for the next call.
    double last_seen_s() const { return last_seen_s_; }

    // Seconds in-world this session at now_s: while running,
    // now_s - start_s(); while stopped, the last finished
    // session's elapsed; 0.0 before any session starts.
    // A non-finite now_s, or one earlier than the session
    // start, reads 0.0 — this is a readout, not a refusal.
    double elapsed_s(double now_s) const;
    // Total play-time at now_s: the accumulated total plus
    // the live session's elapsed while running. A non-finite
    // now_s, or one earlier than the latest time seen, reads
    // the accumulated total alone — what is known for sure.
    double total_play_s(double now_s) const;

    // Format a duration as "H:MM:SS" — hours unpadded,
    // minutes and seconds zero-padded to two digits, whole
    // seconds only (a fractional part is truncated, not
    // rounded): 7 -> "0:00:07", 5025 -> "1:23:45", 90061 ->
    // "25:01:01". A non-finite or negative duration reads
    // "—" — no duration is known, and a guess would lie.
    static std::string format_duration(double seconds);

    // The one-line status string the mirror window prints:
    // "in-world 1:23:45, total 5:01:03".
    std::string status_line(double now_s) const;
    // The in-VR readout lines: "In-world: 1:23:45" and
    // "Total play-time: 5:01:03".
    std::string in_world_line(double now_s) const;
    std::string total_line(double now_s) const;

    const std::vector<SessionClockEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(SessionClockEventKind kind);

private:
    // Validates now_s against the session clock: finite,
    // >= 0, and not earlier than the latest time seen.
    // Sets last_error and returns false on refusal.
    bool valid_now(double now_s) const;

    mutable std::string last_error_;
    bool running_ = false;
    double start_s_ = 0.0;
    double last_session_s_ = 0.0;
    double accumulated_s_ = 0.0;
    double last_seen_s_ = 0.0;
    uint64_t session_count_ = 0;
    std::vector<SessionClockEvent> events_;
};

// --- Persisted play-time ----------------------------------------------
// Owns the total play-time across runs and persists it to a
// plain-text file. `file_path` is where the total is
// persisted; "" means in-memory only (no file is read or
// written). A missing file starts at 0.0.
class PlayTimeStore {
public:
    explicit PlayTimeStore(std::string file_path = "");
    ~PlayTimeStore() = default;
    PlayTimeStore(const PlayTimeStore&) = delete;
    PlayTimeStore& operator=(const PlayTimeStore&) = delete;

    // The persisted total in seconds.
    double total_s() const { return total_s_; }
    const std::string& file_path() const { return file_path_; }

    // Set the total outright (the app calls this at startup
    // only when it has a better number than the file — in
    // practice the file is the number). Refuses a non-finite
    // or negative total (the stored total untouched, the file
    // not rewritten). On success the file is rewritten
    // immediately (write-through).
    bool set_total_s(double seconds);

    // Add a finished session's elapsed to the total (the app
    // calls this at session stop). Refuses a non-finite or
    // negative addition (the stored total untouched, the file
    // not rewritten). On success the file is rewritten
    // immediately, so a crash right after a session still
    // leaves the play-time on disk.
    bool add_session_s(double seconds);

    // Write the current total to the file now. Returns false
    // when there is no file path or the write failed; the
    // in-memory total is authoritative either way.
    bool save();

    // Default persistence path (see the header comment).
    static std::string default_play_time_path();

private:
    void load();

    std::string file_path_;
    double total_s_ = 0.0;
};

}  // namespace lpoculus
