// login_controller.cpp — worker-thread login (see login_controller.h).
#include "linkpoint_oculus/login_controller.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace lpoculus {

LoginController::~LoginController() {
    cancel_requested_.store(true);
    join();
}

bool LoginController::start(const LpLoginRequest& request, Callback callback) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == State::kRunning) return false;
        // The ToS gate, second half (the mirror window's checkbox is
        // the first): never start a login that asserts no acceptance.
        // Checked before the bridge check so the refusal names the
        // actionable cause — accept the ToS in-app first.
        if (request.tos_accepted == 0) {
            state_ = State::kTosNotAccepted;
            return false;
        }
        if (!bridge_.loaded()) {
            state_ = State::kNotLinked;
            return false;
        }
        // A previous worker must be reaped before a new thread is
        // created; state_ != kRunning means it has finished.
        if (thread_.joinable()) thread_.join();
        cancel_requested_.store(false);
        callback_ = std::move(callback);
        // Copy every string the request points at: the caller's
        // buffers may die as soon as start() returns.
        grid_key_ = request.grid_key ? request.grid_key : "";
        grid_login_url_ = request.grid_login_url ? request.grid_login_url : "";
        username_ = request.username ? request.username : "";
        password_ = request.password ? request.password : "";
        start_ = request.start ? request.start : "";
        mfa_token_ = request.mfa_token ? request.mfa_token : "";
        mfa_hash_ = request.mfa_hash ? request.mfa_hash : "";
        device_id_ = request.device_id ? request.device_id : "";
        platform_ = request.platform ? request.platform : "";
        platform_version_ =
            request.platform_version ? request.platform_version : "";
        viewer_version_ = request.viewer_version ? request.viewer_version : "";
        tos_accepted_ = request.tos_accepted;
        critical_read_ = request.critical_read;
        state_ = State::kRunning;
    }
    thread_ = std::thread(&LoginController::run_worker, this);
    return true;
}

void LoginController::cancel() {
    cancel_requested_.store(true);
    join();
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == State::kRunning) state_ = State::kCancelled;
}

void LoginController::join() {
    if (thread_.joinable()) thread_.join();
}

LoginController::State LoginController::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

const char* LoginController::state_name(State s) {
    switch (s) {
        case State::kIdle: return "idle";
        case State::kRunning: return "running";
        case State::kSucceeded: return "succeeded";
        case State::kFailed: return "failed";
        case State::kCancelled: return "cancelled";
        case State::kNotLinked: return "not-linked";
        case State::kTosNotAccepted: return "tos-not-accepted";
    }
    return "unknown";
}

void LoginController::run_worker() {
    // Build the ABI request from the owned copies; these strings
    // live as long as the controller does, so the pointers stay
    // valid for the whole blocking call.
    LpLoginRequest req{};
    req.grid_key = grid_key_.c_str();
    req.grid_login_url = grid_login_url_.empty() ? nullptr : grid_login_url_.c_str();
    req.username = username_.c_str();
    req.password = password_.c_str();
    req.start = start_.c_str();
    req.mfa_token = mfa_token_.c_str();
    req.mfa_hash = mfa_hash_.c_str();
    req.device_id = device_id_.c_str();
    req.platform = platform_.c_str();
    req.platform_version = platform_version_.c_str();
    // M19.34: send the base's effective version when the optional
    // surface is present (trim/truncate/fallback are the base's
    // rules, not the shell's); an older DLL gets the verbatim
    // caller string, exactly as before.
    std::string effective_version = viewer_version_;
    std::string normalized;
    if (bridge_.login_effective_version(viewer_version_.c_str(),
                                        &normalized) ==
        BaseBridge::Status::kOk) {
        effective_version = normalized;
    }
    req.viewer_version = effective_version.c_str();
    req.tos_accepted = tos_accepted_;
    req.critical_read = critical_read_;

    LoginOutcome outcome;
    outcome.effective_viewer_version = effective_version;
    const BaseBridge::Status status =
        bridge_.login(req, &outcome.result, &outcome.error, &outcome.error_code);
    outcome.status = status;
    outcome.mfa_required = outcome.error_code == "mfa_required" ||
                           outcome.error_code == "mfa_failed";

    // The password copy dies here, before any callback runs.
    std::fill(password_.begin(), password_.end(), '\0');
    password_.clear();
    password_.shrink_to_fit();

    const bool cancelled = cancel_requested_.load();
    Callback callback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (cancelled) {
            state_ = State::kCancelled;
            outcome = LoginOutcome{};  // never deliver a cancelled result
        } else {
            state_ = (status == BaseBridge::Status::kOk)
                         ? State::kSucceeded
                         : State::kFailed;
            callback = callback_;
        }
    }
    // Callback runs on the worker thread, outside the lock, and
    // only for runs that were not cancelled.
    if (callback) callback(outcome);
}

}  // namespace lpoculus
