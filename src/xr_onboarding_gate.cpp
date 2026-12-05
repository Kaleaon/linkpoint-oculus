// xr_onboarding_gate.cpp — M12 onboarding gate at startup.
// See include/linkpoint_oculus/xr_onboarding_gate.h.
#include "linkpoint_oculus/xr_onboarding_gate.h"

namespace lpoculus {

const char* onboarding_gate_state_name(OnboardingGateState state) {
    switch (state) {
        case OnboardingGateState::kOpen:
            return "open";
        case OnboardingGateState::kOnboarding:
            return "onboarding";
        case OnboardingGateState::kBlocked:
            return "blocked";
    }
    return "unknown";
}

const char* OnboardingGate::event_name(OnboardingGateEventKind kind) {
    switch (kind) {
        case OnboardingGateEventKind::kStarted:
            return "started";
        case OnboardingGateEventKind::kCompleted:
            return "completed";
        case OnboardingGateEventKind::kSkipped:
            return "skipped";
    }
    return "unknown";
}

bool OnboardingGate::startup() {
    events_.clear();
    if (!is_valid()) {
        last_error_ = "onboarding gate: invalid flow";
        return false;
    }
    if (state_ == OnboardingGateState::kOnboarding) {
        last_error_ = "onboarding gate: onboarding already running";
        return false;
    }
    if (state_ == OnboardingGateState::kOpen) {
        return true;
    }
    // Blocked and not yet started: decide from the flow.
    if (flow_ == nullptr || flow_->completed()) {
        state_ = OnboardingGateState::kOpen;
        return true;
    }
    if (!flow_->start()) {
        last_error_ = flow_->last_error();
        if (last_error_.empty()) {
            last_error_ = "onboarding gate: flow refused to start";
        }
        return false;
    }
    state_ = OnboardingGateState::kOnboarding;
    OnboardingGateEvent started;
    started.kind = OnboardingGateEventKind::kStarted;
    started.name = onboarding_step_name(flow_->step());
    events_.push_back(started);
    return true;
}

bool OnboardingGate::update() {
    events_.clear();
    if (!is_valid()) {
        last_error_ = "onboarding gate: invalid flow";
        return false;
    }
    if (state_ == OnboardingGateState::kBlocked) {
        last_error_ = "onboarding gate: startup() has not run";
        return false;
    }
    if (state_ == OnboardingGateState::kOpen) {
        return true;
    }
    // Onboarding: the flow decides. While it is visible the
    // gate stays closed; once it hides the gate opens — the
    // flow hides only by finishing (completion written) or
    // by skipping (completion still absent, so the next
    // launch offers the walkthrough again).
    if (flow_ == nullptr || flow_->visible()) {
        return true;
    }
    state_ = OnboardingGateState::kOpen;
    OnboardingGateEvent done;
    done.kind = flow_->completed()
                    ? OnboardingGateEventKind::kCompleted
                    : OnboardingGateEventKind::kSkipped;
    events_.push_back(done);
    return true;
}

}  // namespace lpoculus
