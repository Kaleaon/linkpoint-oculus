# M12.7 mirror status live assembly per frame (Dec 4, 2026)

The last item of the M12 queue (docs/M12-APP.md): the app
refreshes the M7.3 block (including the M11.6 voice line)
once per tick and hands the mirror window the fresh block,
so the desktop view never shows a stale block while the
headset runs.

## What the app holds now

`VrApp` keeps a cached status block and the time it was
assembled at:

- `cached_status_block()` — the block assembled on the
  latest successful tick. `""` before the first tick,
  while no status is wired, or after the session stops.
- `status_block_time_s()` — the `now_s` the cached block
  was assembled at, or `-1` in the same three cases.

Both are read-only calls: they never move the app's clock
floor and never re-read the subsystems.

## When the cache moves

- `tick()` refreshes it once per successful tick, after
  the idle tracker and the resumer have advanced — so the
  login, idle, and voice lines are the frame's own, not
  the previous frame's. The refresh reads
  `MirrorStatus::block(now_s)`; a block refusal keeps
  the last good block (and its time) rather than
  blanking the mirror. Unreachable after tick's own clock
  validation — `block()` only refuses a bad clock — but
  the cache must never depend on it, and the refresh
  never fails a tick or sets `last_error`.
- `start_session()` does **not** refresh it: the queue
  item says once per tick, and before the first frame the
  mirror window reads `status_block(now)` live, as it
  already does.
- A refused tick leaves the cache untouched (the frame
  never happened, so the block stays the last good
  frame's).
- A live `status_block(now)` read never moves the cache
  or its time — only `tick()` does. The mirror window
  can read live at any time (before the first frame,
  after logout) without disturbing what the next frame
  will paint.
- `stop_session()` clears the cache on success, so no
  stale in-session block survives logout. The M10.6
  session summary is the post-logout block instead. A
  refused stop leaves the cache alone (the session is
  still running).

## What this does not do

- It does not change what the block contains — the seven
  lines are still the M7.3 assembly with the M11.6 voice
  line and the M18.1 play line; this item only decides
  *when* the assembly runs.
- It does not add a thread or a timer: the refresh rides
  the tick the frame loop already calls once per frame.
- It does not touch the Win32 leg: painting the cached
  block in the mirror window (reading it once per frame
  and repainting on change) is Windows-gated, like the
  rest of the mirror window. `main.cpp` does not
  construct `VrApp` yet.

## Harness

45 new checks (`mirrstat:`), 7037 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7037 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers: the cache empty with time -1 before
any tick, a live read before the session reporting idle
since 0.0 without touching the cache, start not
refreshing the cache, the first tick caching exactly the
frame's own live block (idle 0 s, voice line reading the
live mic), a quiet tick advancing the idle line to 19 s
and the cache time, a backwards tick refused with the
cache and its time untouched, the away tick caching
"away, idle 99 s" and forwarding `kWentAway`, a live
read at a later time seeing 109 s away without moving
the cache, muting the mic mid-session and the next tick
caching "voice: muted" with the return to active and a
`kReturned` event, the stop clearing the cache and
resetting its time while the live read still works, a
tick after the stop refused with the cache still empty,
the unwired app ticking fine with an empty cache, and
the invalid app having no cache to assemble.

One ctest run in the verification loop failed with 8
`resume-fail:` failures and no `mirrstat:` failure —
the known pre-existing M7.2 resumer load flake (the
waiter-based retry tests timing out under load on this
shared cell); the runs around it passed clean.

## Files

- `include/linkpoint_oculus/xr_app.h` (cached block +
  time accessors, `refresh_status_block()`)
- `src/xr_app.cpp` (refresh on tick, clear on stop)
- `tools/probe_harness.cpp` (the `mirrstat:` section)
- `docs/M12-MIRROR-STATUS-LIVE.md` (this file)
- Queue docs: `docs/M12-APP.md` (M12.7 checked — **the
  M12 queue is now complete**) + `docs/SCOPE.md` (M12.7
  line)

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the
Win32 leg painting the cached block is Windows-gated.
UNVERIFIED-AGAINST-REAL-DLL: the block's login line is
only proven against the mock base.
