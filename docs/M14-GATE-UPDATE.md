# M14.2 onboarding gate update driven by the app (Dec 5, 2026)

## What it is

`VrApp::tick` polls the wired M12.5 `OnboardingGate`'s
`update()` once per tick that passes validation, so the
gate opens the moment the onboarding flow hides. It
closes the follow-up the M13.4 doc left open: "The
gate's `update()` — polling the flow after its clicks
— is still driven by the caller (the Win32 leg, once
per frame while onboarding runs, as M12.5 describes).
The app owns the startup decision; owning the
per-frame poll is a follow-up (the M13.5 pattern —
the app draining a subsystem once per tick — is the
shape it would take)". The shape is the same as
M13.5's notifier poll, with one difference the
purpose forces: the poll runs before the session
check, not after it.

## Why the poll sits before the session check

The flow shows while onboarding runs, and while
onboarding runs there is no session — `start_session`
refuses until the gate opens, and `tick` refuses with
no session running. A poll placed after the session
check, where the notifier poll sits, would never run
during onboarding: the gate could only open by a hand
`update()` from the Win32 leg after every flow click,
which is exactly the hand-driving this item removes.
So the gate poll is the one per-frame drain that runs
on every tick that passes validation, including the
ticks that then refuse for no session. The frame loop
ticks from launch; the first tick after the wearer
finishes or skips the walkthrough opens the gate, and
the next `start_session` runs.

## Rules

- The poll runs in `tick()`, after the validity and
  clock checks and before the session-running check —
  so a bad clock or an invalid app still refuses
  before anything is polled, and the gate update is
  the same single call whether the tick is an
  onboarding-phase tick (no session yet) or a
  successful in-session tick (the gate already open,
  the update a no-op).
- A refused update never fails a frame and never sets
  the app's `last_error`: the gate stays as it was
  and its error stays on the gate. The only refusal
  reachable on a valid app is a blocked gate
  (`startup()` never ran) on an onboarding-phase tick
  — and that tick still refuses for "no session
  running", with the session's error, not the gate's.
  An invalid gate makes an invalid app at
  construction, the same as a mis-wired summary, so
  there is no in-session refusal case to test.
- The poll emits no app event: `tick` still emits
  only the idle transitions (and the toasts, when a
  notifier is wired). The gate's own events carry the
  open transition (`kCompleted` / `kSkipped`), the
  way `startup()`'s own events carry the start — the
  leg reads `gate->events()` after `tick()` on the
  opening frame, before the next tick's update clears
  them. A poll while the flow is still showing clears
  the startup's `kStarted` event with nothing to
  report, which is the gate's own per-call event
  rule (every `update()` clears first); the leg that
  wants the start event reads it after `startup()`,
  before the first tick.
- A refused tick is otherwise unchanged: no session
  running still refuses with the subsystems untouched
  — except the gate poll, which is the one exception,
  and the clock floor still does not move on a refused
  tick. `start_session` does not poll the gate: a
  start right after the flow hides, with no tick in
  between, still refuses until the next frame's tick
  opens it — the leg ticks once per frame, so the
  wait is one frame at most, and the fail-closed
  start is unchanged.
- With no gate wired the tick runs as before — the
  poll is a no-op, not a requirement.

## What it does not do

- It does not change `startup()`, the gate, or the
  flow: the startup decision, the fail-closed start,
  and the Skip-for-this-session-only rule are all
  M13.4's, unchanged.
- It does not forward the gate's open transition as
  an app event: the leg learns the gate opened by
  polling `login_allowed()`, which is what decides
  the next `start_session` — the event kind is
  diagnostics, and the gate's own events carry it.
- It does not touch the Win32 leg: the leg calling
  `tick()` once per frame is still Windows-gated, and
  the leg showing the onboarding panel is still
  Windows-gated. No `lp_*` surface is involved.

## Verification

Harness section `appgate` in
`tools/probe_harness.cpp`: no gate wired (tick runs
as before); onboarding needed (ticks while the flow
shows keep the gate closed and refuse for no session,
the first tick after the walkthrough finishes opens
the gate with `kCompleted` on the gate and no app
event, the start runs, and the next tick clears the
completed event); Skip (the tick after the Skip
opens the gate with `kSkipped`, the start runs);
blocked gate (the tick refuses for no session with
the session's error, the gate stays blocked, and a
later `startup()` still runs); bad clock (a negative
tick refuses before polling — the gate stays closed
— and the next good tick opens it). Harness total
rises from 7620 to 7676 checks (56 new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
