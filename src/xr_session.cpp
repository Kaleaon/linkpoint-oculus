#include "linkpoint_oculus/xr_session.h"

namespace lpoculus {

bool XrSession::probe_runtime(const ProbeResult& result) {
    if (state_ != SessionState::kIdle) return false;
    state_ = SessionState::kProbing;
    switch (result.kind) {
        case ProbeKind::kPresent:
            runtime_name_ = result.runtime_name;
            state_ = SessionState::kReady;
            break;
        case ProbeKind::kAbsent:
        case ProbeKind::kLoaderMissing:
            runtime_name_.clear();
            state_ = SessionState::kNoRuntime;
            break;
        case ProbeKind::kError:
            last_error_ = result.reason;
            state_ = SessionState::kError;
            break;
    }
    return true;
}

bool XrSession::begin_session() {
    if (state_ != SessionState::kReady) return false;
    state_ = SessionState::kSessionRunning;
    return true;
}

bool XrSession::end_session() {
    if (state_ != SessionState::kSessionRunning) return false;
    state_ = SessionState::kSessionStopped;
    return true;
}

bool XrSession::reset() {
    if (state_ != SessionState::kNoRuntime &&
        state_ != SessionState::kSessionStopped &&
        state_ != SessionState::kError)
        return false;
    state_ = SessionState::kIdle;
    runtime_name_.clear();
    last_error_.clear();
    return true;
}

const char* XrSession::state_name(SessionState s) {
    switch (s) {
        case SessionState::kIdle: return "IDLE";
        case SessionState::kProbing: return "PROBING";
        case SessionState::kNoRuntime: return "NO_RUNTIME";
        case SessionState::kReady: return "READY";
        case SessionState::kSessionRunning: return "SESSION_RUNNING";
        case SessionState::kSessionStopped: return "SESSION_STOPPED";
        case SessionState::kError: return "ERROR";
    }
    return "?";
}

}  // namespace lpoculus
