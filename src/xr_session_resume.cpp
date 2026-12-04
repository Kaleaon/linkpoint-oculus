// xr_session_resume.cpp — M7 session resume / reconnect
// (see xr_session_resume.h).
#include "linkpoint_oculus/xr_session_resume.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>

namespace lpoculus {

bool valid_resume_config(const ResumeConfig& cfg) {
    return std::isfinite(cfg.base_delay_s) && cfg.base_delay_s >= 0.1 &&
           cfg.base_delay_s <= 60.0 && std::isfinite(cfg.max_delay_s) &&
           cfg.max_delay_s >= cfg.base_delay_s && cfg.max_delay_s <= 600.0 &&
           cfg.max_attempts >= 1 && cfg.max_attempts <= 20;
}

SessionResumer::SessionResumer(LoginController& controller,
                               const ResumeConfig& config,
                               ComfortSettings* settings,
                               SocialRoster* roster)
    : controller_(controller),
      config_(valid_resume_config(config) ? config : ResumeConfig()),
      settings_(settings),
      roster_(roster) {}

SessionResumer::~SessionResumer() { stop(); }

double SessionResumer::next_delay_s(const ResumeConfig& cfg, int attempt) {
    if (!valid_resume_config(cfg) || attempt < 0) return cfg.base_delay_s;
    double delay = cfg.base_delay_s;
    for (int i = 0; i < attempt; ++i) {
        delay = std::min(delay * 2.0, cfg.max_delay_s);
        if (delay >= cfg.max_delay_s) break;
    }
    return delay;
}

bool SessionResumer::on_connected(const LpLoginRequest& request,
                                  const LpLoginResult& result) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == ResumeState::kDropped ||
            state_ == ResumeState::kReconnecting) {
            last_error_ = "login arrived while a reconnect is in flight";
            return false;
        }
        // Copy every string the request points at: the
        // caller's buffers may die as soon as this returns.
        // The password stays stored while the session is
        // live — see the header comment for the trade.
        grid_key_ = request.grid_key ? request.grid_key : "";
        grid_login_url_ =
            request.grid_login_url ? request.grid_login_url : "";
        username_ = request.username ? request.username : "";
        password_ = request.password ? request.password : "";
        start_ = request.start ? request.start : "";
        mfa_token_ = request.mfa_token ? request.mfa_token : "";
        mfa_hash_ = request.mfa_hash ? request.mfa_hash : "";
        device_id_ = request.device_id ? request.device_id : "";
        platform_ = request.platform ? request.platform : "";
        platform_version_ =
            request.platform_version ? request.platform_version : "";
        viewer_version_ =
            request.viewer_version ? request.viewer_version : "";
        tos_accepted_ = request.tos_accepted;
        critical_read_ = request.critical_read;
        stored_ = true;
        last_result_ = result;
        attempts_ = 0;
        next_retry_s_ = 0.0;
        attempt_started_s_ = 0.0;
        last_error_.clear();
        events_.clear();
        state_ = ResumeState::kConnected;
    }
    return true;
}

bool SessionResumer::on_dropped(double now_s) {
    ResumeEvent event{ResumeEventKind::kDropped, 0};
    bool emit = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!valid_now(now_s)) {
            last_error_ = "bad or backwards clock";
            return false;
        }
        if (state_ != ResumeState::kConnected) {
            last_error_ = "no live session to drop";
            return false;
        }
        last_now_s_ = now_s;
        attempts_ = 0;
        next_retry_s_ = now_s + next_delay_s(config_, 0);
        state_ = ResumeState::kDropped;
        last_error_.clear();
        emit = true;
    }
    if (emit) record_event(event.kind, event.attempt);
    return true;
}

bool SessionResumer::tick(double now_s) {
    // Decide under the lock, start outside it: the
    // controller's start() must never run while the
    // resumer mutex is held (its worker callback takes
    // this mutex). Events are recorded after the lock
    // releases (record_event locks too), so every path
    // funnels through the locals below.
    bool should_start = false;
    bool result = false;
    ResumeEvent pending_event{ResumeEventKind::kFailed, 0};
    bool pending_emit = false;
    int started_attempt = 0;
    LpLoginRequest req{};
    std::string grid_key, grid_login_url, username, password, start,
        mfa_token, mfa_hash, device_id, platform, platform_version,
        viewer_version;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!valid_now(now_s)) {
            last_error_ = "bad or backwards clock";
        } else if (state_ != ResumeState::kDropped) {
            // Nothing to do in any other state.
        } else if (now_s < next_retry_s_) {
            // Too early for the retry.
            last_now_s_ = now_s;
        } else if (!stored_) {
            // Cannot happen through on_connected, but never
            // stall in kDropped without credentials: give
            // up instead of retrying forever.
            last_now_s_ = now_s;
            state_ = ResumeState::kFailed;
            last_error_ = "no stored credentials for the retry";
            pending_event = ResumeEvent{ResumeEventKind::kFailed, 0};
            pending_emit = true;
        } else {
            last_now_s_ = now_s;
            // Copy the stored request into locals that live
            // for the start() call (start copies them again).
            grid_key = grid_key_;
            grid_login_url = grid_login_url_;
            username = username_;
            password = password_;
            start = start_;
            mfa_token = mfa_token_;
            mfa_hash = mfa_hash_;
            device_id = device_id_;
            platform = platform_;
            platform_version = platform_version_;
            viewer_version = viewer_version_;
            should_start = true;
        }
    }
    if (pending_emit) record_event(pending_event.kind, pending_event.attempt);
    if (!should_start) return result;

    req.grid_key = grid_key.c_str();
    req.grid_login_url =
        grid_login_url.empty() ? nullptr : grid_login_url.c_str();
    req.username = username.c_str();
    req.password = password.c_str();
    req.start = start.c_str();
    req.mfa_token = mfa_token.c_str();
    req.mfa_hash = mfa_hash.c_str();
    req.device_id = device_id.c_str();
    req.platform = platform.c_str();
    req.platform_version = platform_version.c_str();
    req.viewer_version = viewer_version.c_str();
    req.tos_accepted = tos_accepted_;
    req.critical_read = critical_read_;

    const bool started = controller_.start(
        req, [this](const LoginOutcome& outcome) { on_login_outcome(outcome); });
    pending_emit = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!started) {
            // The controller refused (bridge unloaded, or
            // a run already in flight): count it as a
            // failed attempt so the machine keeps moving
            // instead of stalling in kDropped.
            ++attempts_;
            if (attempts_ >= config_.max_attempts) {
                state_ = ResumeState::kFailed;
                last_error_ = "reconnect could not start";
                pending_event = ResumeEvent{ResumeEventKind::kFailed, 0};
            } else {
                next_retry_s_ =
                    now_s + next_delay_s(config_, attempts_);
                state_ = ResumeState::kDropped;
                pending_event =
                    ResumeEvent{ResumeEventKind::kAttemptFailed, attempts_};
            }
            pending_emit = true;
        } else {
            attempt_started_s_ = now_s;
            ++attempts_;
            started_attempt = attempts_;
            state_ = ResumeState::kReconnecting;
            result = true;
        }
    }
    if (pending_emit) {
        record_event(pending_event.kind, pending_event.attempt);
    } else if (result) {
        record_event(ResumeEventKind::kAttemptStarted, started_attempt);
    }
    return result;
}

void SessionResumer::stop() {
    // Decide whether a worker is in flight, then cancel
    // outside the lock: cancel() joins the worker, whose
    // callback takes this mutex.
    bool cancel_worker = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cancel_worker = (state_ == ResumeState::kReconnecting);
    }
    if (cancel_worker) controller_.cancel();
    bool emit = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != ResumeState::kStopped) {
            clear_stored_request_locked();
            attempts_ = 0;
            next_retry_s_ = 0.0;
            attempt_started_s_ = 0.0;
            last_error_.clear();
            state_ = ResumeState::kStopped;
            emit = true;
        }
    }
    if (emit) record_event(ResumeEventKind::kStopped, 0);
}

void SessionResumer::set_event_callback(EventCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    event_callback_ = std::move(callback);
}

ResumeState SessionResumer::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

const char* SessionResumer::state_name(ResumeState s) {
    switch (s) {
        case ResumeState::kIdle: return "idle";
        case ResumeState::kConnected: return "connected";
        case ResumeState::kDropped: return "dropped";
        case ResumeState::kReconnecting: return "reconnecting";
        case ResumeState::kFailed: return "failed";
        case ResumeState::kStopped: return "stopped";
    }
    return "unknown";
}

const char* SessionResumer::event_name(ResumeEventKind kind) {
    switch (kind) {
        case ResumeEventKind::kDropped: return "dropped";
        case ResumeEventKind::kAttemptStarted: return "attempt-started";
        case ResumeEventKind::kReconnected: return "reconnected";
        case ResumeEventKind::kAttemptFailed: return "attempt-failed";
        case ResumeEventKind::kFailed: return "failed";
        case ResumeEventKind::kStopped: return "stopped";
    }
    return "unknown";
}

int SessionResumer::attempts() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return attempts_;
}

bool SessionResumer::has_stored_credentials() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stored_;
}

LpLoginResult SessionResumer::last_result() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_result_;
}

std::vector<ResumeEvent> SessionResumer::events() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return events_;
}

std::string SessionResumer::last_error() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_error_;
}

std::string SessionResumer::status_line(double now_s) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!valid_now(now_s)) {
        last_error_ = "bad or backwards clock";
        return "";
    }
    last_now_s_ = now_s;
    char buf[256];
    switch (state_) {
        case ResumeState::kIdle:
            return "no session";
        case ResumeState::kConnected:
            return "connected";
        case ResumeState::kDropped: {
            const double wait = next_retry_s_ - now_s;
            std::snprintf(buf, sizeof(buf),
                          "connection dropped — retry %d/%d in %.0fs",
                          attempts_ + 1, config_.max_attempts,
                          wait > 0.0 ? wait : 0.0);
            return buf;
        }
        case ResumeState::kReconnecting:
            std::snprintf(buf, sizeof(buf), "reconnecting (attempt %d/%d)",
                          attempts_, config_.max_attempts);
            return buf;
        case ResumeState::kFailed:
            std::snprintf(buf, sizeof(buf),
                          "reconnect failed after %d attempts",
                          config_.max_attempts);
            return buf;
        case ResumeState::kStopped:
            return "reconnect stopped";
    }
    return "";
}

void SessionResumer::on_login_outcome(const LoginOutcome& outcome) {
    ResumeEvent event{ResumeEventKind::kAttemptFailed, 0};
    bool emit = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        // A stop() that landed mid-flight cancels the
        // callback in the controller, but never trust
        // that alone: an outcome for a resumer that is no
        // longer reconnecting is ignored.
        if (state_ != ResumeState::kReconnecting) return;
        if (outcome.status == BaseBridge::Status::kOk) {
            const int attempt_no = attempts_;
            last_result_ = outcome.result;
            attempts_ = 0;
            next_retry_s_ = 0.0;
            attempt_started_s_ = 0.0;
            last_error_.clear();
            state_ = ResumeState::kConnected;
            event = ResumeEvent{ResumeEventKind::kReconnected, attempt_no};
            emit = true;
        } else {
            if (attempts_ >= config_.max_attempts) {
                state_ = ResumeState::kFailed;
                last_error_ = outcome.error.empty()
                                  ? "reconnect failed"
                                  : outcome.error;
                event = ResumeEvent{ResumeEventKind::kFailed, 0};
            } else {
                next_retry_s_ = attempt_started_s_ +
                                next_delay_s(config_, attempts_);
                state_ = ResumeState::kDropped;
                event = ResumeEvent{ResumeEventKind::kAttemptFailed,
                                    attempts_};
            }
            emit = true;
        }
    }
    if (emit) record_event(event.kind, event.attempt);
}

void SessionResumer::record_event(ResumeEventKind kind, int attempt) {
    EventCallback callback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.push_back(ResumeEvent{kind, attempt});
        callback = event_callback_;
    }
    // Outside the lock, and never while the resumer mutex
    // is held: the app callback must not call back in.
    if (callback) callback(ResumeEvent{kind, attempt});
}

bool SessionResumer::valid_now(double now_s) const {
    return std::isfinite(now_s) && now_s >= 0.0 &&
           (last_now_s_ < 0.0 || now_s >= last_now_s_);
}

void SessionResumer::clear_stored_request_locked() {
    std::fill(password_.begin(), password_.end(), '\0');
    grid_key_.clear();
    grid_login_url_.clear();
    username_.clear();
    password_.clear();
    password_.shrink_to_fit();
    start_.clear();
    mfa_token_.clear();
    mfa_hash_.clear();
    device_id_.clear();
    platform_.clear();
    platform_version_.clear();
    viewer_version_.clear();
    tos_accepted_ = 0;
    critical_read_ = 0;
    stored_ = false;
}

}  // namespace lpoculus
