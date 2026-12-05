# M12.5 onboarding gate at startup (Dec 4, 2026)

The app owns the M7.6 first-run walkthrough at startup, so a
first-time wearer is onboarded before the first login and a
returning wearer goes straight to it. `OnboardingGate`
(`include/linkpoint_oculus/xr_onboarding_gate.h` +
`src/xr_onboarding_gate.cpp`) is the one object that knows
that rule: it holds the app's `OnboardingFlow` (non-owning —
null means no flow is wired, and the gate is simply open) and
answers the login question the mirror window and the app ask
before any `LoginController::start()`.

## Behaviour

- `startup()` — called once at launch. When the flow's
  persisted completion record is present (or no flow is
  wired) the gate opens at once and login proceeds, emitting
  nothing. When it is absent the gate starts the flow
  (visible, at Welcome) and stays closed until the flow ends,
  emitting one `kStarted` (named "welcome").
- `update()` — called after every flow click (or once per
  frame while onboarding runs). It reads the flow's own
  state, not its events: while the flow is visible the gate
  stays closed with no event; once the flow hides, the gate
  opens — with `kCompleted` when the wearer finished the
  walkthrough, `kSkipped` when they skipped it.
- `login_allowed()` — true only while the gate is open.
  A skip opens the gate for this session only: the flow
  still needs onboarding, so the next launch offers the
  walkthrough again. A finish writes the completion record,
  so a fresh gate on a fresh flow at the next launch opens
  without showing anything.

## Fail-closed

The gate starts blocked, so login is refused until
`startup()` has run and decided; a gate built on an invalid
flow refuses every call and never opens. A second `startup()`
while onboarding runs refuses; a second `startup()` on an
already open gate is a harmless no-op. An `update()` on an
already open gate is a no-op, so the opening click's event
is never emitted twice.

## The chain it sits in

The gate orders the walkthrough; it does not enforce the
acceptance itself. The flow's Terms step writes the M1 ToS
record for the grid, so by the time the gate opens the
`LoginController`'s `kTosNotAccepted` refusal no longer
applies — the controller still enforces the acceptance, and
a wearer who skipped onboarding and never accepted the ToS
is still refused at login. When the grid's ToS was already
accepted elsewhere (the mirror checkbox), the flow skips
its Terms step and the gate's behaviour is unchanged. The
gate never touches credentials and never calls the grid.

## Verification

Harness 6923 checks / 0 failures (95 new). The section
covers the state/event names, the no-flow gate (fail-closed
before startup, open after), the invalid-flow gate (every
call refuses, login never allowed), the already-completed
flow (startup opens without showing), the needed flow
(startup shows Welcome, a mid-flow update changes nothing,
login refused throughout), the full walkthrough (Finish
completes, the opening update emits `kCompleted` once, a
fresh gate on the same state file opens without showing),
the Skip path (gate opens with `kSkipped` for the session,
a fresh gate starts the flow again), and the pre-accepted
ToS path (Terms skipped inside the flow, gate still opens
only on completion). One ctest run in this session hit the
known pre-existing load flake (`app-resume` waiter timeouts
under parallel load, M12.1) — no `onbgate` failure in any
run; direct `g++ -Wall -Wextra` clean, CMake build clean,
sequential runs clean.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it. The Win32 leg that shows the
panel and asks the gate before login is Windows-gated.
