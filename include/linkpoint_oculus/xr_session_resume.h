// xr_session_resume.h — M7 session resume / reconnect.
//
// The M7.2 logic half: when a live session drops, the shell
// reconnects on its own instead of stranding the wearer at a
// dead world. SessionResumer owns that rule: it wraps a
// LoginController, replays the stored login request on a
// backoff schedule, and reports reconnecting vs failed for the
// mirror window.
//
//   * The app calls on_connected() from the LoginController
//     callback when the initial login succeeds. The resumer
//     stores that request (all strings, password included)
//     and the login result, and the state becomes
//     kConnected.
//   * on_dropped(now_s) is the app reporting the session
//     died (the frame loop / base bridge noticed the circuit
//     go quiet). The state becomes kDropped and the first
//     retry is scheduled after next_delay_s(config, 0).
//   * tick(now_s) — called from the frame loop — starts a
//     reconnect attempt through the LoginController when
//     the retry time has arrived, and returns true when one
//     started. The attempt runs on the controller's worker
//     thread, like the first login; its outcome arrives on
//     that thread through the resumer's internal callback.
//   * A failed attempt schedules the next retry with
//     exponential backoff: delay(attempt) = min(base * 2^
//     attempt, max), so the first retry waits base_delay_s
//     and later ones wait longer, up to max_delay_s. After
//     max_attempts failed attempts the state becomes
//     kFailed and the shell stops retrying — the mirror
//     window shows the failure and the wearer re-logs in
//     by hand. A successful attempt returns to kConnected
//     with the attempt count reset, so a later drop starts
//     again at the base delay.
//   * The session's settings and roster survive the drop:
//     the resumer holds them as non-owning pointers (the
//     app's ComfortSettings and SocialRoster) and never
//     writes them — a reconnect replays the login, it does
//     not reset the shell. The harness proves the values
//     and the roster contents are identical before the
//     drop and after the reconnect. A future lp_reconnect
//     surface in linkpoint-base would preserve the grid
//     session too; until that surface exists the shell
//     replays lp_login, which is a fresh grid session with
//     the same shell state — that is the honest behaviour
//     available with today's ABI, and it is labelled
//     UNVERIFIED-AGAINST-REAL-DLL until proven against a
//     real DLL and the live grid.
//   * status_line(now_s) is the one line the mirror window
//     shows: "connected", "connection dropped — retry 1/5
//     in 2s", "reconnecting (attempt 2/5)", "reconnect
//     failed after 5 attempts", "stopped", "no session".
//     events() is the same history as a list, for the
//     frame loop and any indicator the Filament leg draws.
//   * stop() cancels an in-flight attempt, zeroes the
//     stored password, and drops the stored request —
//     call it on explicit logout / quit (M7.4), never on a
//     drop. The destructor does the same, so destroying
//     the resumer first can never leave a worker thread
//     calling back into a dead object: stop() joins the
//     controller's worker before the password is zeroed.
//
// The password lives in memory while a session is live so
// a drop can reconnect without asking the wearer to take
// the headset off and retype it — taking the headset off
// to retype is the thing this module exists to avoid. It
// is never written to disk (no prefs file, no log line)
// and it is zeroed on stop() and in the destructor. The
// trade is stated here, not hidden: a reconnect needs
// credentials, and the shell holds them for exactly as
// long as the session does.
//
// Clocks are the codebase's double now_s (monotonic
// caller clock, seconds); a backwards clock is refused
// like the other M6 modules. Nothing here calls OpenXR,
// nothing renders, and nothing talks to the grid except
// through the LoginController's lp_login. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset,
// and UNVERIFIED-AGAINST-REAL-DLL until proven against
// live grid data.
#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/xr_comfort.h"
#include "linkpoint_oculus/xr_social.h"

namespace lpoculus {

// --- Retry policy -----------------------------------------------------
// base_delay_s: wait before the first retry (0.1–60.0 s).
// max_delay_s: the backoff cap, >= base (up to 600 s).
// max_attempts: retries stop after this many failed attempts
// (1–20). Defaults: 1 s, doubling, capped at 60 s, 5 attempts.
struct ResumeConfig {
    double base_delay_s = 1.0;
    double max_delay_s = 60.0;
    int max_attempts = 5;
};

bool valid_resume_config(const ResumeConfig& cfg);

// --- Resumer states ---------------------------------------------------
// kIdle: no session yet (or never connected). kConnected: a
// session is live. kDropped: the session died and the next
// retry is scheduled. kReconnecting: a retry login is in
// flight on the worker thread. kFailed: max_attempts retries
// failed — the shell stops. kStopped: stop() was called
// (explicit logout / quit); no more retries.
enum class ResumeState : int {
    kIdle = 0,
    kConnected = 1,
    kDropped = 2,
    kReconnecting = 3,
    kFailed = 4,
    kStopped = 5,
};

// --- Resumer events ---------------------------------------------------
// One event per transition, in order. `attempt` is the
// 1-based attempt number for kAttemptStarted /
// kAttemptFailed / kReconnected (the attempt that just
// ran), and 0 for kDropped / kFailed / kStopped.
enum class ResumeEventKind : int {
    kDropped = 0,
    kAttemptStarted = 1,
    kReconnected = 2,
    kAttemptFailed = 3,
    kFailed = 4,
    kStopped = 5,
};

struct ResumeEvent {
    ResumeEventKind kind = ResumeEventKind::kDropped;
    int attempt = 0;
};

// --- Session resumer --------------------------------------------------
// Owns the retry state machine and the stored login request;
// the LoginController, settings, and roster are the app's
// and are held as non-owning references / pointers. The
// resumer never writes the settings or the roster.
// on_connected() / on_dropped() / tick() / stop() are called
// from the app thread; only the login outcome arrives on the
// worker thread, through the resumer's internal callback.
class SessionResumer {
public:
    using EventCallback = std::function<void(const ResumeEvent&)>;

    SessionResumer(LoginController& controller, const ResumeConfig& config,
                   ComfortSettings* settings = nullptr,
                   SocialRoster* roster = nullptr);
    SessionResumer(LoginController& controller,
                   ComfortSettings* settings = nullptr,
                   SocialRoster* roster = nullptr)
        : SessionResumer(controller, ResumeConfig(), settings, roster) {}
    ~SessionResumer();
    SessionResumer(const SessionResumer&) = delete;
    SessionResumer& operator=(const SessionResumer&) = delete;

    // The delay before retry number `attempt` (0-based: the
    // delay before the first retry is attempt 0): min(base *
    // 2^attempt, max). Pure policy — no clock, no state.
    static double next_delay_s(const ResumeConfig& cfg, int attempt);

    // Record a successful login: stores the request (so a
    // later drop can replay it) and the result, resets the
    // attempt count, and enters kConnected. Allowed from
    // kIdle, kConnected (a fresh login replaces the old
    // one), kFailed, and kStopped; refused while a drop /
    // retry is in flight (kDropped / kReconnecting), when
    // the stored credentials would be in use. Clears the
    // event history — a new session starts a new log.
    bool on_connected(const LpLoginRequest& request,
                      const LpLoginResult& result);

    // Report the live session died at now_s. Allowed only
    // from kConnected; schedules the first retry at now_s +
    // next_delay_s(config, 0). Refuses a bad / backwards
    // clock or any other state, leaving the state alone.
    bool on_dropped(double now_s);

    // Advance the retry schedule to now_s. In kDropped and
    // at or past the retry time, starts a reconnect attempt
    // through the controller and returns true. In any other
    // state, or before the retry time, returns false and
    // starts nothing. Refuses a bad / backwards clock.
    // A controller refusal to start is treated as a failed
    // attempt: the next retry is scheduled (or kFailed when
    // the attempts are spent), so the machine never stalls
    // in kDropped waiting for a start that will not come.
    bool tick(double now_s);

    // Explicit end: cancels an in-flight attempt, zeroes
    // the stored password, drops the stored request, and
    // enters kStopped. Safe to call in any state, including
    // kIdle. After stop(), on_connected() may start a new
    // session.
    void stop();

    // Optional event callback, invoked once per recorded
    // event (on the calling thread for drop / tick events,
    // on the worker thread for login outcomes). It must
    // never call back into the resumer.
    void set_event_callback(EventCallback callback);

    ResumeState state() const;
    static const char* state_name(ResumeState s);
    static const char* event_name(ResumeEventKind kind);

    // Attempts started since the drop (0 while connected).
    int attempts() const;
    int max_attempts() const { return config_.max_attempts; }
    const ResumeConfig& config() const { return config_; }

    // True while a session's credentials are stored (from
    // on_connected until stop()). False before the first
    // login and after stop().
    bool has_stored_credentials() const;

    // A copy of the last successful login's result (the
    // session the resumer is keeping alive). Valid after
    // on_connected.
    LpLoginResult last_result() const;

    // The app's settings / roster — the objects a reconnect
    // must not disturb. Non-owning; may be null.
    ComfortSettings* settings() const { return settings_; }
    SocialRoster* roster() const { return roster_; }

    // A snapshot of the event history (copied under the
    // lock: the worker thread appends on login outcomes).
    std::vector<ResumeEvent> events() const;
    std::string last_error() const;

    // The mirror-window line at now_s: "no session",
    // "connected", "connection dropped — retry 1/5 in 2s",
    // "reconnecting (attempt 2/5)", "reconnect failed
    // after 5 attempts", "reconnect stopped". Refuses a
    // bad / backwards clock (returns "" and sets
    // last_error) — the caller keeps showing the last line.
    std::string status_line(double now_s);

private:
    // The LoginController callback, on the worker thread:
    // success returns to kConnected (result stored,
    // attempts reset); failure schedules the next retry
    // or enters kFailed when the attempts are spent. An
    // outcome for a resumer that is no longer
    // kReconnecting (stopped mid-flight) is ignored.
    void on_login_outcome(const LoginOutcome& outcome);

    // Append an event and invoke the app's event callback
    // (outside the lock). Callers must NOT hold mutex_.
    void record_event(ResumeEventKind kind, int attempt);

    // Validates now_s against the session clock: finite,
    // >= 0, and not earlier than the last time seen.
    bool valid_now(double now_s) const;

    // Zero the stored password in place, then clear all
    // stored request strings. Caller holds mutex_.
    void clear_stored_request_locked();

    LoginController& controller_;
    ResumeConfig config_;
    ComfortSettings* settings_ = nullptr;
    SocialRoster* roster_ = nullptr;

    mutable std::mutex mutex_;
    ResumeState state_ = ResumeState::kIdle;
    // Owned copies of the login request (see the header
    // comment on the password's lifetime).
    std::string grid_key_;
    std::string grid_login_url_;
    std::string username_;
    std::string password_;
    std::string start_;
    std::string mfa_token_;
    std::string mfa_hash_;
    std::string device_id_;
    std::string platform_;
    std::string platform_version_;
    std::string viewer_version_;
    int32_t tos_accepted_ = 0;
    int32_t critical_read_ = 0;
    bool stored_ = false;
    LpLoginResult last_result_{};
    int attempts_ = 0;              // attempts started since the drop
    double next_retry_s_ = 0.0;     // retry time while kDropped
    double attempt_started_s_ = 0.0;  // tick time that started the attempt
    double last_now_s_ = -1.0;      // last clock seen (-1: none yet)
    EventCallback event_callback_;
    std::vector<ResumeEvent> events_;
    std::string last_error_;
};

}  // namespace lpoculus
