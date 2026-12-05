// xr_onboarding_gate.h — M12 onboarding gate at startup.
//
// The M12.5 logic half: the app owns the M7.6 first-run
// walkthrough at startup, so a first-time wearer is onboarded
// before the first login and a returning wearer goes straight
// to it. `OnboardingGate` is the one object that knows that
// rule: it holds the app's `OnboardingFlow` (non-owning —
// null means no flow is wired, and the gate is simply open)
// and answers the login question the mirror window and the
// app ask before any `LoginController::start()`:
//   * startup() — called once at launch. When the flow's
//     persisted completion record is present (or no flow is
//     wired) the gate opens at once and login proceeds; when
//     it is absent the gate starts the flow (visible, at
//     Welcome) and stays closed until the flow ends.
//   * update() — called after every flow click (or once per
//     frame while onboarding runs). It reads the flow's own
//     state, not its events: while the flow is visible the
//     gate stays closed; once the flow hides, the gate
//     opens — with kCompleted when the wearer finished the
//     walkthrough, kSkipped when they skipped it. A skip
//     opens the gate for this session only: the flow still
//     needs onboarding, so the next launch offers it again.
//   * login_allowed() — true only while the gate is open.
// The gate is fail-closed: it starts blocked, so login is
// refused until startup() has run and decided; a gate built
// on an invalid flow refuses every call and never opens.
// The chain the gate sits in: the flow's Terms step writes
// the M1 ToS record for the grid, so by the time the gate
// opens the `LoginController`'s kTosNotAccepted refusal no
// longer applies — the gate orders the walkthrough, the
// controller still enforces the acceptance. The gate never
// touches credentials and never calls the grid.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// it against a real headset; the Win32 leg that shows the
// panel and asks the gate before login is Windows-gated.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_onboarding.h"

namespace lpoculus {

// --- Gate states ------------------------------------------------------
// kOpen: login may proceed. kOnboarding: the flow is showing
// and login is refused. kBlocked: login is refused because
// the gate has not started yet, the flow is invalid, or the
// flow failed to start — last_error() says which.
enum class OnboardingGateState : int {
    kOpen = 0,
    kOnboarding = 1,
    kBlocked = 2,
};

// "open", "onboarding", "blocked"; "unknown" for anything else.
const char* onboarding_gate_state_name(OnboardingGateState state);

// --- Gate events ------------------------------------------------------
// One event per transition, in order. kStarted carries the
// flow's first step ("welcome"); kCompleted / kSkipped carry
// an empty name.
enum class OnboardingGateEventKind : int {
    kStarted = 0,
    kCompleted = 1,
    kSkipped = 2,
};

struct OnboardingGateEvent {
    OnboardingGateEventKind kind = OnboardingGateEventKind::kStarted;
    std::string name;
};

// --- Onboarding gate at startup ---------------------------------------
// Owns the startup decision over the app's onboarding flow:
// run the walkthrough before the first login, or skip
// straight to login when it is already done. The flow is the
// app's, held as a non-owning pointer; the caller keeps it
// alive for the gate's lifetime. A null flow means no
// onboarding is wired and the gate opens at startup.
// events() returns this call's events after startup() /
// update(); a refused call leaves it empty and sets
// last_error.
class OnboardingGate {
public:
    explicit OnboardingGate(OnboardingFlow* flow) : flow_(flow) {}

    // True when no flow is wired, or the wired flow is
    // valid. A gate on an invalid flow refuses every
    // mutating call and never allows login.
    bool is_valid() const {
        return flow_ == nullptr || flow_->is_valid();
    }

    // True only while the gate is open. False before
    // startup() has run, while onboarding runs, and on an
    // invalid gate — the gate never reports login allowed
    // before it has looked at the completion record.
    bool login_allowed() const {
        return is_valid() && state_ == OnboardingGateState::kOpen;
    }

    // True while the walkthrough is showing.
    bool is_onboarding() const {
        return state_ == OnboardingGateState::kOnboarding;
    }

    OnboardingGateState state() const { return state_; }

    // Decide once at launch. With no flow wired, or a flow
    // whose completion record is already written, opens at
    // once (no event — nothing was shown). With a flow that
    // still needs onboarding, starts it (visible, at
    // Welcome) and closes the gate until the flow ends,
    // emitting one kStarted. Refuses on an invalid gate, a
    // second startup while onboarding runs, or a flow that
    // refuses to start — the gate stays blocked and
    // last_error is set. A second startup on an already
    // open gate is a harmless no-op that returns true.
    bool startup();

    // Poll the flow after its clicks: while the flow is
    // visible the gate stays closed with no event; once the
    // flow hides the gate opens, emitting one kCompleted
    // when the walkthrough finished or one kSkipped when
    // the wearer skipped it. Refuses on an invalid gate or
    // before startup() has run. An update on an already
    // open gate is a no-op that returns true, so a second
    // update after the opening click emits nothing twice.
    bool update();

    // The flow this gate decides over (non-owning; null
    // where unwired).
    OnboardingFlow* flow() const { return flow_; }

    // This call's events, in order — what startup() /
    // update() did. A refused call leaves this empty.
    const std::vector<OnboardingGateEvent>& events() const {
        return events_;
    }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(OnboardingGateEventKind kind);

private:
    OnboardingFlow* flow_ = nullptr;
    OnboardingGateState state_ = OnboardingGateState::kBlocked;
    std::vector<OnboardingGateEvent> events_;
    std::string last_error_;
};

}  // namespace lpoculus
