// xr_app.cpp — M12 the app that owns the wiring (M12.1).
#include "linkpoint_oculus/xr_app.h"

#include <cmath>

namespace lpoculus {

bool VrApp::valid_now(double now_s) const {
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "VrApp: invalid time";
        return false;
    }
    if (last_now_s_ >= 0.0 && now_s < last_now_s_) {
        last_error_ = "VrApp: backwards clock";
        return false;
    }
    return true;
}

void VrApp::forward_idle_events() {
    for (const IdleEvent& e : idle_->events()) {
        if (e.kind == IdleEventKind::kWentAway) {
            events_.push_back(
                VrAppEvent{VrAppEventKind::kWentAway, e.idle_s});
        } else if (e.kind == IdleEventKind::kReturned) {
            events_.push_back(
                VrAppEvent{VrAppEventKind::kReturned, e.idle_s});
        }
        // kReset is the tracker's own business (start_session
        // notes activity); the app's events carry only the
        // session transitions and the away / returned turns.
    }
}

bool VrApp::start_session(double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (play_time_->is_running()) {
        last_error_ = "VrApp: session already running";
        return false;
    }
    // Activity first: a fresh session starts active. The
    // reset is benign if the play-time start then refuses
    // (it only notes activity), and it must run before the
    // play-time start so a refusal here leaves the session
    // untouched.
    if (!idle_->reset(now_s)) {
        last_error_ = idle_->last_error();
        return false;
    }
    if (!play_time_->start_session(now_s)) {
        last_error_ = play_time_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    events_.push_back(VrAppEvent{VrAppEventKind::kSessionStarted, 0.0});
    return true;
}

bool VrApp::stop_session(double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // M7.4 teardown order: close the open panel, stop the
    // play-time session, stop the resumer, request the
    // M1 diagnostics flush (M12.6). The panel close is
    // not rolled back if the play-time stop then refuses
    // (see the header comment); the resumer stop runs only
    // once the play-time session has stopped; the flush
    // is requested only once the session has fully
    // stopped, and only when the hook is wired — a
    // refused stop requests nothing.
    if (panels_ != nullptr && panels_->current() != PanelId::kNone) {
        (void)panels_->close();
    }
    if (!play_time_->stop_session(now_s)) {
        last_error_ = play_time_->last_error();
        return false;
    }
    if (resumer_ != nullptr) resumer_->stop();
    bool flush_requested = false;
    if (hooks_.request_diagnostics_flush) {
        hooks_.request_diagnostics_flush();
        flush_requested = true;
    }
    // M12.7: the session is over — the cached block is
    // cleared so the mirror window never shows a stale
    // in-session block after logout.
    cached_status_block_.clear();
    cached_status_time_s_ = -1.0;
    last_now_s_ = now_s;
    events_.push_back(VrAppEvent{VrAppEventKind::kSessionStopped, 0.0});
    if (flush_requested) {
        events_.push_back(VrAppEvent{
            VrAppEventKind::kDiagnosticsFlushRequested, 0.0});
    }
    return true;
}

bool VrApp::tick(double now_s, bool had_input) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (had_input) {
        if (!idle_->note_activity(now_s)) {
            last_error_ = idle_->last_error();
            return false;
        }
    } else {
        if (!idle_->update(now_s)) {
            last_error_ = idle_->last_error();
            return false;
        }
    }
    forward_idle_events();
    if (resumer_ != nullptr) (void)resumer_->tick(now_s);
    // M12.7: refresh the cached block once per
    // successful tick, after the idle tracker and the
    // resumer have advanced, so the block the mirror
    // window paints is the frame's own.
    refresh_status_block(now_s);
    last_now_s_ = now_s;
    return true;
}

void VrApp::refresh_status_block(double now_s) {
    if (status_ == nullptr) return;
    const std::string fresh = status_->block(now_s);
    if (!fresh.empty()) {
        cached_status_block_ = fresh;
        cached_status_time_s_ = now_s;
    }
    // A refusal keeps the last good block (and its
    // time): the mirror shows the previous frame's block
    // rather than going blank. Unreachable after tick's
    // own clock validation — block() only refuses a bad
    // clock — but the cache must never depend on it.
}

std::string VrApp::status_block(double now_s) const {
    if (status_ == nullptr) return "";
    std::string block = status_->block(now_s);
    if (block.empty()) last_error_ = status_->last_error();
    return block;
}

const char* VrApp::event_name(VrAppEventKind kind) {
    switch (kind) {
        case VrAppEventKind::kSessionStarted: return "session-started";
        case VrAppEventKind::kSessionStopped: return "session-stopped";
        case VrAppEventKind::kWentAway: return "went-away";
        case VrAppEventKind::kReturned: return "returned";
        case VrAppEventKind::kDiagnosticsFlushRequested:
            return "diagnostics-flush-requested";
    }
    return "unknown";
}

}  // namespace lpoculus
