# M8.6 session clock / play-time (Dec 4, 2026)

How long the wearer has been in-world this session, and how
long they have played in total — the answer to "how long
have I been in here?" for someone in a headset who cannot
glance at a desktop clock.

## What it is

`SessionClock` + `PlayTimeStore`
(`include/linkpoint_oculus/xr_session_clock.h` +
`src/xr_session_clock.cpp`) — the family's usual split
between logic and persistence:

- **`SessionClock`** — the live timer. The app starts it
  when the wearer enters the world (after login) and stops
  it when they leave (logout / quit). `elapsed_s()` is the
  time in-world this session; `total_play_s()` is the
  accumulated play-time across sessions in this process run
  plus the live session's elapsed. `format_duration()` prints
  a duration as `H:MM:SS` — hours unpadded, minutes and
  seconds zero-padded, whole seconds only (a fractional part
  is truncated, not rounded: 7.9 s has been in-world for 7
  whole seconds, not 8). `status_line()` is the mirror-window
  line — `"in-world 1:23:45, total 5:01:03"` — and
  `in_world_line()` / `total_line()` are the in-VR readout
  lines — `"In-world: 1:23:45"` / `"Total play-time: 5:01:03"`.
- **`PlayTimeStore`** — the persisted total, one
  `total_s=<seconds>` line in `play_time.txt`, in the same
  per-user app-data dir and the same style as
  `ComfortSettingsStore` (17 significant digits, so a save /
  load round-trip is exact; a missing file means 0;
  malformed lines and unknown keys ignored; a bad value
  leaves the stored total alone; a later valid line wins).
  Every successful set / add writes through immediately, so
  a crash right after a session still leaves the play-time
  on disk.

The app wiring is documented, not implemented in main yet:
at startup the store loads the total and the clock takes it
through `set_total_play_s()`; at session stop the app adds
the finished session's elapsed through
`add_session_s()`. The clock itself never touches the file
and the store never touches the clock — the app joins them.

The clock runs on the session clock in seconds, the same
clock the idle tracker, chat log, and frame timing use.
Every mutating call refuses a non-finite time, a negative
time, or a time earlier than the latest time already seen (a
backwards clock is a broken clock, not play-time), leaving
the state untouched and setting `last_error`; a refused
call emits no events. Starting while a session is already
running and stopping with no session running are refused
the same way. `reset()` forgets the sessions and the total
(the app uses it when a different wearer logs in); it does
not touch the persisted total — that is the store's job.

The elapsed / total boundaries are inclusive here, unlike
the family's exclusive thresholds: time is continuous, so a
session that ends exactly at its start lasted 0 s and a
total read at the exact stop second already includes the
session — there is nothing to flicker. A zero-length session
counts as a session with 0 s elapsed. The read-only queries
never refuse: `elapsed_s()` on a bad time reads 0.0 and
`total_play_s()` on a bad time reads the banked total —
what is known for sure.

## Verification

Harness 3470 checks / 0 failures (146 new) — direct `g++
-Wall -Wextra` clean, CMake build clean, ctest passed, 5
sequential reruns clean, console entry still prints the
honest no-runtime / not-linked lines. All 146 new checks
passed on the first run.

## What is NOT here

- The app wiring (store → clock at startup, session elapsed
  → store at stop) is done — `PlayTimeSession`, M11.3, see
  docs/M11-PLAY-TIME-SESSION.md. The Filament leg drawing
  the in-VR readout is the next chunk; where the readout
  floats is Joe's call when work reaches it.
- Nothing here talks to the grid: play-time is the shell's
  own clock, not a grid statistic, and no `lp_*` surface is
  involved.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing here has
run against a real headset.
