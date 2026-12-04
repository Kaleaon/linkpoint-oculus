# M6.7 idle / auto-away (Dec 4, 2026)

The M6.7 logic half: the idle timer that watches for the
wearer going quiet in the headset, so the viewer can mark
them away — `IdleTracker`
(`include/linkpoint_oculus/xr_idle.h` +
`src/xr_idle.cpp`). This completes the M6 queue.

## What it holds

- **Idle timer from the last controller input** — the frame
  loop calls `note_activity(now_s)` on every controller
  input (button edge, thumbstick move, trigger, squeeze —
  the `xr_input` seam's edges are the activity source) and
  `update(now_s)` once per frame with the session clock.
  Headset movement alone does not count: a wearer who sits
  still looking around is still idle.
- **Away state after a configurable threshold** — default
  600 s (10 minutes), settable in [30, 3600] s via
  `set_away_after_s()`. The boundary is exclusive, like the
  family's other thresholds: idle exactly at the threshold
  stays active, idle past it goes away, so a frame landing
  exactly on the boundary does not flicker the state.
- **Auto-away clears on the next input** — activity while
  away returns the tracker to active and emits one
  `kReturned` carrying the idle seconds the return ended;
  going away emits one `kWentAway` carrying the idle
  seconds at the transition. Activity while active is
  silent (no event); an update while already away is
  silent too.
- **Backwards clock refused** — every mutating call
  refuses a non-finite time, a negative time, or a time
  earlier than the latest time already seen (a backwards
  clock is a broken clock, not idle time), leaving the
  state untouched and setting `last_error`. A refused call
  emits no events. The getters never invent idle time:
  `idle_seconds()` / `status_line()` read 0 s for a
  non-finite or earlier time.
- **Reset** — `reset(now_s)` returns the tracker to active
  at the given time, clears the activity / update / away
  counts, and emits one `kReset`. It refuses a bad clock
  or a bad config like the other mutating calls.
- **Bad config refuses until repaired** — a tracker built
  with a threshold outside [30, 3600] s refuses
  `note_activity()` / `update()` / `reset()`; a valid
  `set_away_after_s()` repairs it and work resumes.
  Changing the threshold never transitions the state
  itself: a tracker already idle past the new threshold
  goes away on the next `update()`, not at the setter.
- **Before any activity, idle since 0.0** — a fresh
  tracker reads as idle since session time 0.0, so one
  that never hears input goes away on schedule, honestly.
  The caller notes activity at session start.
- **Counts and status line** — `activity_count()` /
  `update_count()` / `away_count()` since construction /
  reset; `status_line(now_s)` is the one line the mirror
  window prints: `"active, idle 12 s"` /
  `"away, idle 642 s"`, whole seconds.

## What it is not

- No grid traffic: whether away is reported to the grid
  waits on the `lp_*` presence surface in linkpoint-base,
  which does not exist yet (follow-up, not a blocker).
  This class reports the state; it sends nothing, and the
  shell invents no presence protocol.
- No OpenXR calls and no rendering: the mirror-window
  status line and the in-headset away indicator are the
  Windows-gated next chunks.
- No headset-movement activity: only controller input
  counts, by design — see above.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real headset.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1958 checks / 0 failures (124 new) direct
and via CMake + ctest (login-controller tests included).
