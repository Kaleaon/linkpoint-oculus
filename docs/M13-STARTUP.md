# M13.4 VrApp startup: onboarding gate before first session (Dec 4, 2026)

The app owns `startup()`: it runs the M12.5 onboarding
gate, and `start_session` refuses until the gate is open.
Until now the app owned the session lifecycle but the
gate lived outside it — main.cpp (or the Win32 leg)
had to remember to run the gate before the first login,
and nothing stopped it from calling `start_session`
first and starting a session past an unanswered
first-run walkthrough. This item closes that gap:
`VrApp` takes an optional trailing `OnboardingGate*`,
and the start refuses while the gate is closed.

## What the app does

- **The gate.** `VrApp` takes an optional trailing
  `OnboardingGate*` — null means no onboarding is
  wired, and the app behaves as before. The caller
  keeps the gate alive for the app's lifetime, the
  same as every other subsystem. A wired gate must be
  valid: a gate on an invalid flow makes an invalid
  app, fail-closed, the same as a mis-wired summary.
- **startup().** Called once at launch. With no gate
  wired it is a harmless no-op that returns true —
  there is nothing to decide, so login proceeds.
  With a gate wired it delegates to the gate's
  `startup()`: a persisted completion opens at once
  with no event, a flow that still needs onboarding
  starts at Welcome and the gate stays closed until
  the flow ends. A refusal (a second startup while
  onboarding runs, or a flow that refuses to start)
  returns false with the gate's error and leaves the
  gate as it was. A second startup on an already open
  gate is a harmless no-op that returns true.
  `startup()` is not a clock call — it never moves
  the app's clock floor — and it emits no app event:
  the gate's own events carry the transition (the
  kStarted / kCompleted / kSkipped the startup or a
  later update produced), the way `open_avatar_details`
  emits no app event and leaves the open to the
  panel's and the manager's events.
- **The start refuses while the gate is closed.**
  `start_session` checks the gate after the
  already-running check and before panel
  registration: while the gate is not open — a start
  before `startup()` has run and decided, or while
  the walkthrough is still showing — it refuses with
  "onboarding gate not open" and nothing touched:
  no panels registered, no idle reset, no play-time
  start, the clock floor unmoved, no event. The gate
  is fail-closed, so a blocked gate is the refusal,
  not the session. Once the gate opens the start runs
  as before, registering the wired panels.
- **Skip opens for the session only.** A Skip opens
  the gate through the gate's own `update()`, so the
  session starts — but the flow still needs
  onboarding, so a fresh gate and app on the same
  state file start the walkthrough again and the
  fresh app's start refuses before its startup. The
  harness proves both halves.
- **Refusals.** `startup()` refuses on an invalid app
  or when the gate itself refuses. `start_session`
  refuses on an invalid app, a bad / backwards clock,
  a session already running, as before — and now
  while the gate is closed. `tick` / `stop_session`
  need no gate check of their own: they require a
  running session, and a session can only be running
  after the gate opened.

## What this closes

- The Win32 leg can no longer start a session past
  an unanswered first-run walkthrough by calling
  `start_session` first: the app itself refuses
  until `startup()` has run and the gate has decided.
- A first-time wearer is onboarded before the first
  login and a returning wearer goes straight to it,
  owned by the one object that also owns the session
  — main.cpp no longer joins the gate to the session
  by hand.

## Harness

77 new checks (`appstart:`), 7370 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7370 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers the unwired app (startup is a
no-op, the session starts without any startup call),
the persisted completion (the start refuses before
startup with nothing registered and the clock floor
unmoved, then runs after startup and registers the
wired settings + onboarding panels), onboarding
needed (startup shows the flow at Welcome, the start
and a second startup refuse while it runs, the
walkthrough + opening update open the gate and the
start runs), the Skip (the gate opens for the
session, the start runs, and a fresh gate + app on
the same state file still need onboarding and refuse
before startup), the invalid gate (an invalid app,
every mutating call refuses, login never opens), and
the invalid app (startup refuses, the gate stays
closed). The harness caught one of my own test bugs
before landing (the done case wires two panels, so
the registration count is 2, not 1 — the
implementation was right). One ctest run in this
session hit the known pre-existing app-resume load
flake (load average ~6); no `appstart:` failure in
any run.

## What is NOT here

- The gate's `update()` — polling the flow after its
  clicks — is still driven by the caller (the Win32
  leg, once per frame while onboarding runs, as
  M12.5 describes). The app owns the startup
  decision; owning the per-frame poll is a follow-up
  (the M13.5 pattern — the app draining a subsystem
  once per tick — is the shape it would take).
- The Win32 leg showing the onboarding panel and
  calling the app's `startup()` at launch is
  Windows-gated (main.cpp does not construct VrApp
  yet). The Filament leg drawing the panel is
  Windows-gated. No `lp_*` surface is involved.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
