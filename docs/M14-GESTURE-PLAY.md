# M14.6 gesture play owned by the app (Dec 5, 2026)

## What it is

`VrApp` takes an optional trailing `GesturePlayer*` and owns
the M9.4 player: `play_gesture()` / `stop_gesture()` are app
calls at the app clock, and `tick()` advances the player once
per frame so a one-shot gesture finishes on a frame and the
finish is forwarded as the app's own `kGestureFinished`
event. It closes the follow-up the M14 queue left open:
main.cpp stops driving the player by hand, and the picker
panel's clicks and the app's calls join on one player — the
panel still starts the player directly on a row click, the
app owns the same start as a call for the mirror window and
any non-panel trigger (a Touch shortcut that plays a gesture
without opening the picker).

The player's own events are forwarded as the app's —
`kGestureStarted` / `kGestureStopped` / `kGestureFinished`,
carrying the gesture and the time it happened at, in the
player's own order. A play that replaces a playing gesture
forwards the stop for the old one first, then the start for
the new one. A finish carries the exact end time (start +
duration), not the tick's time — the tick may have landed
after it, and the frame loop reads the finish off the app's
events the way it reads the toast postings.

## Why play requires a session (and the reads do not)

Every app call that moves the avatar requires a session
running — the scope sets, the keyboard openings, the details
open — and the gesture calls follow them: a gesture is the
avatar doing something in-world, on the picker panel the
session registers at start. The mic is the documented
exception because it is process state the wearer drives from
launch; a gesture is not that. But the reads never require a
session — `current_gesture()` / `gesture_is_playing()` /
`gesture_player()` are pure reads of the player, and the
mirror window prints the gesture before login and after
logout. The calls are clock calls, unlike the scope sets:
the player keeps a clock, so they take a `now_s`, refuse a
non-finite or backwards clock, and move the app's clock
floor on success, the way `start_session` / `stop_session` /
`tick` do.

## Why a stop ends the gesture

A gesture is in-world state, not process state like the
mic's mute: the avatar leaves the world at logout, so a
looping wave must not resume waving in the next session
when its tick resumes. `stop_session` stops a gesture still
playing, silently — the player's own `kStopped` carries it,
the way the keyboard disarm emits no app event — and the
stop joins the teardown's not-rolled-back list with the
panel close and the keyboard disarm: a stopped gesture is
re-played by the app, not restored. A stop never touches
the mic or the scope; only the gesture ends, because only
the gesture is the avatar acting in a world that just
closed.

## Rules

- A successful play or stop clears `events()` first and
  then forwards the player's events, so `events()` always
  reads as "what this call did" — the `start_session` /
  `tick` pattern, not the `clear_chat_search` pattern
  (which emits no app event and leaves `events()` alone).
  A refused call leaves the player untouched, sets
  `last_error` from the player, and leaves `events()`
  empty.
- Refusals: an invalid app, no gesture player wired, no
  session running, or a player refusal — an invalid kind,
  stopping while idle, or a backwards clock (reachable
  only when the picker panel drove the player past the app
  clock by hand). The player is always valid — it keeps no
  pointers and has no invalid state — so a wired player
  never makes an invalid app, the way a wired mic never
  does.
- `tick()` advances the player once per successful tick,
  after the session check and alongside the notifier poll:
  a refused player tick never fails a frame — the player
  keeps its place and the finish surfaces when the app
  clock catches up. The panel's own `tick()` is harmless
  alongside the app's — a second tick at the same time is
  a no-op — so the frame loop calls `app.tick()` and the
  panel tick stays for the unwired case.
- The player fills the app's gesture calls from
  `VrAppPanels` too: when it is wired only through the
  picker panel in the struct (the trailing argument left
  null), the player behind the picker is the player the
  app drives — the caller names it once, in the panel, and
  gets both the panel registration (M13.3) and the gesture
  ownership; a trailing player, when one is given, wins,
  the way the trailing details panel wins over the struct's.
  A picker panel with no player behind it fills nothing.
- `play_gesture()` does not count the gesture in the
  session summary — the caller notes the play with
  `note_gesture()` afterwards, the way the picker click
  handler does after a panel start (see
  xr_session_summary.h: "`note_gesture()` on every
  `GesturePlayer::start()`"). The summary counts plays,
  the player holds only the gesture playing now.
- `gesture_player()` exposes the wired player for the
  Win32 leg to read `summary_line()` through; the leg
  that refreshes the panel geometry once per frame is
  still the frame loop's — the app does not refresh the
  panel in `tick()`.

## What it does not do

- It does not send a gesture to the grid: sending still
  waits on the `lp_*` animation surface in
  linkpoint-base, which does not exist yet. The player
  only records the request as events, and the shell
  invents no gesture protocol.
- It does not change the player, the picker panel, or the
  session lifecycle: the one-gesture-at-a-time rule, the
  one-shot vs looping table, and the inclusive end
  boundary are all M9.4's, unchanged, and the picker
  still starts the player directly on a click.
- It does not touch the Win32 leg: the leg binding the
  picker panel's rows to the Touch click and painting the
  panel is still Windows-gated. No `lp_*` surface is
  involved.

## Verification

Harness section `appgesture` in
`tools/probe_harness.cpp`: the play case (wave starts and
emits one started, a nod replaces it with stopped-then-
started in order, a stop ends it, the calls move the app's
clock floor); the tick-finish case (a one-shot nod
finishes on the frame that reaches its end time, at the
exact end time even when the tick lands late, and a
looping wave never finishes on a tick); the no-session
case (play and stop refuse before the first start and
after logout, a stop ends the playing gesture silently
with the player's own stopped carrying it, and no gesture
survives into the next session); the summary case (a play
noted with `note_gesture()` counts, a refused play counts
nothing); refusals (no player wired — the calls refuse
and the reads fall back to invalid / not playing / null; a
backwards or negative clock refuses with the player
untouched; an invalid app — the calls refuse with the
player untouched); wiring (a player wired only through
the picker panel in `VrAppPanels` drives the app's calls
and the picker row marks the playing gesture, a picker
click starts the nod and the app's tick finishes it, a
trailing player wins over the panel's, a picker with no
player behind it wires nothing). Harness total rises from
7954 to 8063 checks (109 new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
