# M12.1 VrApp session lifecycle + per-frame tick (Dec 4, 2026)

The first item of the M12 queue (docs/M12-APP.md):
`VrApp` — the app object that owns the in-world session
lifecycle and the per-frame heartbeat, so main.cpp and the
Win32 leg stop driving five subsystems in the right order
by hand.

## What it is

- **One owner, non-owning pointers.** The app holds the
  subsystems the caller built: the M11.3 play-time
  session and the M6.7 idle tracker are required (a null
  either one makes an invalid app — every mutating call
  refuses), and the M7.2 resumer, the M11.5 panel manager,
  and the M7.3 mirror status are optional (each unwired
  part is simply skipped: no resumer means no retries and
  no password to zero, no panel manager means no panel to
  close, no status means no block). The app never owns a
  subsystem and never outlives them.
- **The lifecycle, in the M7.4 order.**
  `start_session(now)` notes activity on the idle tracker
  (a fresh session starts active) and then starts the
  play-time session; `stop_session(now)` closes the open
  panel (when a manager is wired and a panel is open),
  stops the play-time session (which writes the finished
  session back to the store), and stops the resumer
  (which zeroes the stored password). Starting while a
  session is running is refused; stopping with no session
  running is refused.
- **The per-frame heartbeat.** `tick(now, had_input)` is
  what the frame loop calls once per frame: a frame with
  controller input notes activity on the idle tracker, a
  quiet frame advances it instead, and the resumer's
  retry schedule advances when one is wired. Tick refuses
  with no session running — it is the in-world heartbeat,
  not a pre-login poll. The idle tracker's away / returned
  transitions are forwarded as the app's own `kWentAway` /
  `kReturned` events, so the frame loop reads one list to
  learn what this frame did. A resumer tick refusal (its
  own clock) never fails a frame.
- **The mirror block, live.** `status_block(now)` reads the
  wired MirrorStatus's seven-line block (login + frame
  timing + boundary + idle + comfort + the M11.6 voice
  line + the M18.1 play line) at the time asked; "" when
  no status is wired. A
  read-only call — it never moves the app's clock floor.
- **The clock is absolute seconds**, like the chat log,
  the toast queue, and the gesture player: every mutating
  call refuses a non-finite or negative time, a time
  earlier than the latest time already seen, a start while
  running, a stop / tick with no session running — each
  leaves the state untouched and sets `last_error`, and a
  refused call emits no events. One partial case, stated
  in the header: the panel is closed before the play-time
  session stops, and a play-time refusal after a good
  clock is only reachable when something outside the app
  drove the play-time clock past now_s — then the panel
  stays closed (reopened by the app, not rolled back),
  the resumer is not stopped, and the session is still
  running per the play-time clock, so the caller retries
  with a later time. In practice the branch is defensive:
  the app's own calls can never drive the play-time clock
  past the app's clock.

## What it is not

- **Not the frame loop.** VrApp does not run the OpenXR
  frame loop (M2), acquire swapchain images, or render —
  it is the session object the loop calls, once per frame,
  between the loop's own steps. The loop leg is
  Windows-gated.
- **Not input routing.** The per-frame routing of a
  controller gesture to a menu / click / teleport is
  M12.2's job — this item only advances the idle timer
  and the resumer schedule per frame.
- **Not a grid session.** The app owns the shell-side
  session (play-time, idle, panels, retries); the grid
  session is still the LoginController's `lp_login`
  replayed by the resumer, and there is still no
  `lp_reconnect` surface in linkpoint-base (follow-up,
  not a blocker).

## Verification

Harness 6354 checks / 0 failures (109 new) — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest
1/1 passed, 3 sequential reruns clean, console entry
still prints its honest no-runtime / not-linked lines.
(The run also surfaced a pre-existing load sensitivity:
under parallel runs on this shared cell — load average
7–10 — the waiter-based resumer tests can time out
waiting for the mock-login worker thread's outcome;
it hit the M7.2 resume-fail test as well as this
section's app-resume test, both with the same 5 s
pattern. This section's waits are 15 s for that reason.
10/10 sequential runs after the change were clean;
see the session note.)
Coverage: event / kind names; the invalid app (null
play-time, null idle) refusing every mutating call and
reading what is known for sure; start / double-start /
stop / stop-without-start refusals; the play-time totals
agreeing after a session (elapsed banked, persisted
total written back, a fresh store reloading the same
total); the idle tracker reset at start (active at the
start time, away only past the threshold); the panel
manager closing the open panel on stop; the resumer
stopped on stop (stored password zeroed, no more
retries) and its retry schedule advancing through the
app's tick after a drop; tick with and without input
(activity noted vs timer advanced, away / returned
forwarded with the tracker's idle seconds); tick with no
session and bad / backwards clocks refused; the status
block delegating to the wired MirrorStatus and "" when
unwired.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. The Win32 leg
calling `tick()` once per frame and the frame-loop leg
are Windows-gated; the resumer's login replay is
UNVERIFIED-AGAINST-REAL-DLL until proven against a real
DLL and the live grid.

## Files

- `include/linkpoint_oculus/xr_app.h`
- `src/xr_app.cpp`
- `docs/M12-APP-LIFECYCLE.md` (this file)
- `docs/M12-APP.md` (M12.1 checked)
- `docs/SCOPE.md` (M12.1 checked)
