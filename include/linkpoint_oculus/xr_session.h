// xr_session.h — shell-side XR session state machine.
//
// Mirrors the base seam's session graph (LpXrSessionState /
// lp_xr_controller_* in linkpoint_base.h):
//   IDLE -> PROBING -> READY | NO_RUNTIME | ERROR
//   READY -> SESSION_RUNNING -> SESSION_STOPPED -> IDLE (reset)
//   NO_RUNTIME | ERROR -> IDLE (reset)
// An illegal call returns false and never changes state; a failed
// probe latches ERROR / NO_RUNTIME as state, never as an exception.
// When the base DLL is linked, the shell drives the base controller
// (lp_xr_controller_*) with probe_openxr_runtime as its probe
// function; this class is the same graph for the harness and for
// builds where the DLL is not present yet.
#pragma once

#include <string>

#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

enum class SessionState : int32_t {
    kIdle = 0,
    kProbing = 1,
    kNoRuntime = 2,
    kReady = 3,
    kSessionRunning = 4,
    kSessionStopped = 5,
    kError = 6,
};

class XrSession {
public:
    // IDLE -> PROBING -> READY | NO_RUNTIME | ERROR, via `probe`.
    // Returns false (no state change) unless currently IDLE.
    bool probe_runtime(const ProbeResult& result);
    bool begin_session();  // READY -> SESSION_RUNNING
    bool end_session();    // SESSION_RUNNING -> SESSION_STOPPED
    bool reset();          // NO_RUNTIME | SESSION_STOPPED | ERROR -> IDLE

    SessionState state() const { return state_; }
    const std::string& runtime_name() const { return runtime_name_; }
    const std::string& last_error() const { return last_error_; }

    static const char* state_name(SessionState s);

private:
    SessionState state_ = SessionState::kIdle;
    std::string runtime_name_;
    std::string last_error_;
};

}  // namespace lpoculus
