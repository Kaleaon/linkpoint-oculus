// xr_logout.cpp — M7 in-VR logout / quit flow (see xr_logout.h).
#include "linkpoint_oculus/xr_logout.h"

#include <cmath>

namespace lpoculus {

UiPanel default_logout_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = 0.9;
    panel.height_m = 0.4;
    return panel;
}

const char* LogoutFlow::state_name(LogoutState state) {
    switch (state) {
        case LogoutState::kHidden: return "hidden";
        case LogoutState::kConfirming: return "confirming";
        case LogoutState::kDone: return "done";
    }
    return "unknown";
}

const char* LogoutFlow::mode_name(LogoutMode mode) {
    switch (mode) {
        case LogoutMode::kLogout: return "logout";
        case LogoutMode::kQuit: return "quit";
    }
    return "unknown";
}

const char* LogoutFlow::outcome_name(LogoutOutcome outcome) {
    switch (outcome) {
        case LogoutOutcome::kNone: return "none";
        case LogoutOutcome::kLoggedOut: return "logged_out";
        case LogoutOutcome::kQuit: return "quit";
    }
    return "unknown";
}

const char* LogoutFlow::event_name(LogoutEventKind kind) {
    switch (kind) {
        case LogoutEventKind::kOpened: return "opened";
        case LogoutEventKind::kCancelled: return "cancelled";
        case LogoutEventKind::kConfirmed: return "confirmed";
        case LogoutEventKind::kTeardownStep: return "teardown_step";
    }
    return "unknown";
}

const char* LogoutFlow::row_name(LogoutPanelRow row) {
    switch (row) {
        case LogoutPanelRow::kConfirm: return "confirm";
        case LogoutPanelRow::kCancel: return "cancel";
    }
    return "unknown";
}

LogoutFlow::LogoutFlow(BaseBridge* bridge, SessionResumer* resumer,
                       const UiPanel& panel,
                       const LogoutTeardownHooks& hooks)
    : bridge_(bridge), resumer_(resumer), panel_(panel), hooks_(hooks) {
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
}

int LogoutFlow::row_at(double v) {
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is
    // v in (0.5, 1], row 1 is v in [0, 0.5]. A click
    // exactly on the boundary belongs to the row below it.
    // The +1e-9 is the same epsilon as the settings,
    // teleport, and onboarding panels: it puts exact
    // boundaries back on their documented row when the
    // subtraction lands a ulp under the integer (the 2-row
    // 0.5 case is exact in binary, so this panel shows no
    // failure without it — the epsilon keeps all four
    // panels on one convention).
    int row = static_cast<int>((1.0 - v) * kLogoutPanelRowCount + 1e-9);
    if (row >= kLogoutPanelRowCount) row = kLogoutPanelRowCount - 1;
    return row;
}

std::string LogoutFlow::row_label(int row) const {
    if (!valid_ || state_ != LogoutState::kConfirming) return "";
    if (row < 0 || row >= kLogoutPanelRowCount) return "";
    switch (static_cast<LogoutPanelRow>(row)) {
        case LogoutPanelRow::kConfirm:
            return mode_ == LogoutMode::kQuit ? "Quit app — confirm"
                                              : "Log out — confirm";
        case LogoutPanelRow::kCancel:
            return "Cancel";
    }
    return "";
}

bool LogoutFlow::request_logout() {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (state_ == LogoutState::kConfirming) {
        last_error_ = "already confirming — cancel or confirm first";
        return false;
    }
    mode_ = LogoutMode::kLogout;
    state_ = LogoutState::kConfirming;
    visible_ = true;
    outcome_ = LogoutOutcome::kNone;
    events_.clear();
    teardown_steps_.clear();
    events_.push_back(LogoutEvent{LogoutEventKind::kOpened, ""});
    return true;
}

bool LogoutFlow::request_quit() {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (state_ == LogoutState::kConfirming) {
        last_error_ = "already confirming — cancel or confirm first";
        return false;
    }
    mode_ = LogoutMode::kQuit;
    state_ = LogoutState::kConfirming;
    visible_ = true;
    outcome_ = LogoutOutcome::kNone;
    events_.clear();
    teardown_steps_.clear();
    events_.push_back(LogoutEvent{LogoutEventKind::kOpened, ""});
    return true;
}

void LogoutFlow::record_step(const char* step) {
    teardown_steps_.push_back(step);
    events_.push_back(LogoutEvent{LogoutEventKind::kTeardownStep, step});
}

bool LogoutFlow::confirm() {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (state_ != LogoutState::kConfirming) {
        last_error_ = "nothing to confirm — the panel is not open";
        return false;
    }
    events_.push_back(LogoutEvent{LogoutEventKind::kConfirmed, ""});
    // Teardown order (see the header): frame loop first,
    // so nothing renders or locates after this point; the
    // resumer next, so an in-flight reconnect is cancelled
    // and joined before the session is torn down; the
    // bridge logout next; the DLL unload next, only after
    // the session is gone; the diagnostics flush last.
    // A null component or an empty hook skips its step —
    // the step is simply not recorded.
    if (hooks_.stop_frame_loop) {
        hooks_.stop_frame_loop();
        record_step(kLogoutStepFrameLoop);
    }
    if (resumer_ != nullptr) {
        resumer_->stop();
        record_step(kLogoutStepResumer);
    }
    if (bridge_ != nullptr) {
        bridge_->logout();
        record_step(kLogoutStepBridgeLogout);
    }
    if (hooks_.unload_bridge) {
        hooks_.unload_bridge();
        record_step(kLogoutStepBridgeUnload);
    }
    // M12.6: the session's queued reports go out at
    // logout, on the background thread the hook runs
    // (mirror_window's flush_reports_async) — never on
    // the teardown path itself. An empty hook skips
    // the step, like the other hooks. The flush needs
    // neither the DLL nor the frame loop, so it runs
    // last, after everything else is torn down.
    if (hooks_.request_diagnostics_flush) {
        hooks_.request_diagnostics_flush();
        record_step(kLogoutStepDiagnosticsFlush);
    }
    outcome_ = mode_ == LogoutMode::kQuit ? LogoutOutcome::kQuit
                                          : LogoutOutcome::kLoggedOut;
    state_ = LogoutState::kDone;
    visible_ = false;
    return true;
}

bool LogoutFlow::cancel() {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (state_ != LogoutState::kConfirming) {
        last_error_ = "nothing to cancel — the panel is not open";
        return false;
    }
    events_.push_back(LogoutEvent{LogoutEventKind::kCancelled, ""});
    state_ = LogoutState::kHidden;
    visible_ = false;
    outcome_ = LogoutOutcome::kNone;
    return true;
}

bool LogoutFlow::handle_click(double u, double v) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "panel is hidden";
        return false;
    }
    if (!std::isfinite(u) || !std::isfinite(v)) {
        last_error_ = "click coordinates must be finite";
        return false;
    }
    int row = row_at(v);
    if (row < 0) {
        last_error_ = "click v outside the panel";
        return false;
    }
    switch (static_cast<LogoutPanelRow>(row)) {
        case LogoutPanelRow::kConfirm:
            return confirm();
        case LogoutPanelRow::kCancel:
            return cancel();
    }
    return false;
}

bool LogoutFlow::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

}  // namespace lpoculus
