// login_controller.h — worker-thread login against linkpoint-base.
//
// M1: the mirror window must never block its UI thread on lp_login
// (a grid login is a network round-trip). LoginController owns that
// rule: start() copies the credentials into owned storage, runs the
// blocking BaseBridge::login on a worker thread, and reports the
// outcome through a callback invoked on that worker thread.
//
// The callback contract:
//   * It runs on the worker thread, never the UI thread. A Win32
//     caller must PostMessage (never touch HWNDs directly); a
//     console/harness caller must treat it as any other thread.
//   * It is NOT invoked for a cancelled run — cancel() is called by
//     the party that already knows the run is over (window close,
//     destructor), so there is nothing to report.
//   * It must never call back into the controller (start/cancel/join
//     from inside the callback deadlocks on the worker join).
//
// The password copy is zeroed as soon as the blocking call returns,
// before the callback runs. tos_accepted / critical_read are copied
// verbatim from the request — the controller never sets them; only
// real in-app user action may (TPV rule) — but the controller DOES
// refuse to start a login that asserts none: start() returns false
// with state kTosNotAccepted when request.tos_accepted == 0. That is
// the second half of the login gate (the mirror window's checkbox
// is the first); a shell must never work around it.
#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "linkpoint_oculus/base_bridge.h"

namespace lpoculus {

struct LoginOutcome {
    BaseBridge::Status status = BaseBridge::Status::kNotLinked;
    LpLoginResult result{};
    std::string error;
    // lp_login's error_code is already the described failure code
    // (bad_credentials / mfa_required / critical_message / terms /
    // ... per linkpoint_base.h) — never re-describe it as a raw
    // grid reason through lp_login_describe_failure.
    std::string error_code;
    // The viewer_version actually sent: normalized through the
    // optional lp_login_effective_version surface when the DLL
    // exports it (M19.34), the caller's verbatim string otherwise.
    std::string effective_viewer_version;
    // True exactly when error_code is mfa_required / mfa_failed —
    // the UI should ask for an authenticator code and retry.
    bool mfa_required = false;
};

class LoginController {
public:
    enum class State {
        kIdle,       // never started, or reset after a finished run
        kRunning,    // worker thread is inside lp_login
        kSucceeded,  // last run returned kOk
        kFailed,     // last run returned kFailed
        kCancelled,  // cancel() was called while a run was in flight
        kNotLinked,  // start() refused: the base library is not loaded
        kTosNotAccepted,  // start() refused: request.tos_accepted == 0
    };

    using Callback = std::function<void(const LoginOutcome&)>;

    explicit LoginController(BaseBridge& bridge) : bridge_(bridge) {}
    ~LoginController();
    LoginController(const LoginController&) = delete;
    LoginController& operator=(const LoginController&) = delete;

    // Starts a login on a worker thread. Copies every credential
    // string, so the caller's request may go out of scope as soon as
    // start() returns. Returns false (and does NOT call the
    // callback) when a login is already running, when the bridge is
    // not loaded, or when request.tos_accepted == 0 (the ToS gate —
    // the user must accept this grid's Terms of Service in-app
    // first); state() then says kRunning, kNotLinked, or
    // kTosNotAccepted.
    bool start(const LpLoginRequest& request, Callback callback);

    // Marks the in-flight run cancelled and waits for the worker
    // thread to finish (lp_login itself cannot be interrupted, so
    // this waits for the grid to answer or time out). The outcome
    // is NOT delivered to the callback. Safe to call when idle.
    void cancel();

    // Waits for a finished worker thread without cancelling it.
    // Safe to call when idle.
    void join();

    State state() const;
    static const char* state_name(State s);

private:
    void run_worker();

    BaseBridge& bridge_;
    mutable std::mutex mutex_;
    std::thread thread_;
    State state_ = State::kIdle;
    std::atomic<bool> cancel_requested_{false};
    Callback callback_;

    // Owned copies of the request strings (the caller's pointers
    // may die as soon as start() returns).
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
};

}  // namespace lpoculus
