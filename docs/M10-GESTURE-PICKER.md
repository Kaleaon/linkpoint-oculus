# M10.1 gesture picker panel (Dec 4, 2026)

The M9.4 gesture state machine, as a panel the wearer can
click from inside the headset — the follow-up M9-GESTURES.md
left open ("no picker panel yet"). `GesturePickerPanel`
(`include/linkpoint_oculus/xr_gesture_picker.h`,
`src/xr_gesture_picker.cpp`) wraps the M9.4 `GesturePlayer`
on the M7.1 panel pattern: one row per gesture, a Stop row,
and a Close row, all clickable through the M3 laser-pointer
UI.

## What it is

- **Rows:** ten, top to bottom — the eight gestures in
  display order (wave, nod, point, shrug, bow, clap, laugh,
  dance), then Stop, then Close. One row is 0.1 m high, the
  panel is 0.9 m wide, centred 1.5 m in front of the origin
  at 1.6 m up, facing +X — the same reach and height as the
  settings, teleport, and friends panels.
- **Labels:** "Wave (looping)" / "Nod (1.5 s)" — the table's
  looping flag or default duration, capitalised — with
  " [playing]" on the gesture that is playing now; "Stop
  gesture" for row 8; "Close" for row 9.
- **Clicks:** a gesture row starts that gesture through the
  player at the click's time (`kGestureStarted`); starting
  while one is playing stops the old one first, inside the
  player. Stop stops the playing gesture (`kGestureStopped`)
  — while idle it is a no-op success with no event, like
  clicking the current scope in the M9.6 selector. Close
  hides the panel (`kClosed`, carrying the gesture that was
  playing, `kInvalid` when idle).
- **Clock:** the player is clocked (absolute seconds), so
  `handle_click()` / `handle_ui_event()` take the click's
  `now_s` and pass it straight through — a backwards clock
  is refused by the player and the panel refuses the click
  with the player's error, leaving the gesture untouched.
  `tick(now_s)` is the app's once-per-frame call: it forwards
  to the player's tick, so a one-shot gesture finishes while
  the panel is open, surfacing as a `kGestureFinished` panel
  event at the exact end time.
- **Row math:** `row_at()` follows the family convention — a
  click exactly on a row boundary belongs to the row below
  it (the higher index), with the same `+1e-9` epsilon the
  settings, logout, teleport, friends, region, chat, details,
  mute, and scope panels use (1.0 − 0.8 is 0.19999999999999996
  in binary floating point, so a click on the 2/10 boundary
  at v = 0.8 maps to row 2, not row 1).

## What it is not

- No rendering: the Filament leg drawing the panel is
  Windows-gated, like every other panel.
- No grid traffic: sending a gesture to the grid waits on
  the `lp_*` animation surface in linkpoint-base, which does
  not exist yet (follow-up, not a blocker); the shell invents
  no gesture protocol.

## Verification

Harness section "M10.1 gesture picker panel" in
`tools/probe_harness.cpp`: invalid panel refusals, default
geometry, row kinds / labels / boundaries (including the
1.0 − 0.8 epsilon case), start / replace / stop / close
clicks, the idle-Stop no-op, hidden-panel refusal, backwards
and non-finite clock refusals, tick finishing a one-shot
gesture at its exact end time, the looping gesture never
finishing on a tick, and an end-to-end UiPointer click that
starts a wave. Direct `g++ -Wall -Wextra` clean, CMake +
ctest clean.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset.
