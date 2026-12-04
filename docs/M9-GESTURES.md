# M9.4 gestures / emotes (Dec 4, 2026)

The fourth item of the M9 queue (docs/M9-COMMUNICATION.md):
`GesturePlayer` — the local gesture state machine, the
gesture the wearer's avatar is currently doing (wave, nod,
point, and the rest), as start / stop / tick over one
gesture at a time.

## What it is

- **One gesture at a time:** starting a gesture while
  one is playing stops the old one first (kStopped for
  the old gesture, then kStarted for the new one, in
  that order), so the avatar never plays two emotes at
  once.
- **One-shot vs looping:** each gesture in the table is
  one or the other. A one-shot gesture (nod 1.5 s,
  shrug 1.2 s, bow 2.0 s, laugh 2.5 s) finishes on its
  own after its default duration (kFinished, at the
  exact end time — the tick may have landed after it);
  a looping gesture (wave, point, clap, dance) plays
  until stop() is called and never finishes on a tick.
- **The gesture table:** wave, nod, point, shrug, bow,
  clap, laugh, dance — `all_gestures()` in display
  order, `gesture_name()` / `gesture_info()` /
  `gesture_from_name()` for lookup (names are exact
  lowercase identifiers, not user text).
- **The clock is absolute seconds**, like the chat log
  and the toast queue: start() / stop() / tick() take
  a now_s, a backwards clock is refused and leaves the
  state untouched, and a non-finite now is refused. The
  one-shot expiry boundary is inclusive: a tick at
  exactly start + duration finishes the gesture (the
  same convention as the chat bubble lifetime).
- **Queries:** current_kind() (kInvalid when idle),
  elapsed(now_s) (seconds since the start, -1 when
  idle), progress(now_s) (0..1 for a one-shot gesture,
  -1 when idle or looping — a looping gesture has no
  defined end). Both are pure queries: a now_s before
  the start reads 0, never an error.
- **Mirror window:** `summary_line(now_s)` reads
  "Gesture: wave (looping, 3.2 s)", "Gesture: nod
  (1.2 / 1.5 s)", "Gesture: none" when idle.

## What it is not

- **Not a grid-side gesture.** There is no `lp_*`
  animation surface in linkpoint-base yet — start() /
  stop() only *record* the request as events; sending a
  gesture to the grid (and the avatar actually
  animating) waits on the core animation path
  (follow-up, not a blocker), and the shell invents no
  gesture protocol. The queue item is "gestures /
  emotes"; only the local state machine is
  implementable in the shell today.
- **Not rendered yet.** The Filament leg that draws
  the avatar doing the gesture is Windows-gated. There
  is no picker panel yet — choosing a gesture from
  inside the headset is the next chunk (a panel on the
  M7.1 pattern over this player).

## Verification

Harness 4280 checks / 0 failures (153 new) — CMake build
clean, ctest passed, 3 sequential direct reruns clean,
console entry still prints the honest no-runtime /
not-linked lines.
Coverage: the gesture table (names, looping flags,
durations, lookup by name, unknown names refused),
start / stop / replace (old gesture stopped first,
events in order), one-shot expiry (before / at / past
the end, inclusive boundary, exact end time in the
event), looping gestures never finishing on a tick,
backwards-clock and non-finite refusals leaving the
state untouched, stop-when-idle refused, elapsed /
progress (idle -1, looping -1, one-shot clamped at 1),
and the summary line.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. Sending a gesture
to the grid waits on the `lp_*` animation surface in
linkpoint-base (follow-up, not a blocker); the Filament
leg drawing the avatar doing the gesture is
Windows-gated.

## Files

- `include/linkpoint_oculus/xr_gesture.h`
- `src/xr_gesture.cpp`
- `docs/M9-GESTURES.md` (this file)
- `docs/M9-COMMUNICATION.md` (M9.4 checked)
- `docs/SCOPE.md` (M9.4 checked)
