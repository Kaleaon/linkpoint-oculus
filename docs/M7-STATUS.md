# M7.3 mirror-window status consolidation (Dec 4, 2026)

One status block for the mirror window: login + frame timing +
boundary proximity + idle / away + a comfort summary, so the
desktop view is one glance instead of five lines. The logic
half — the string assembly — lands here; the Win32 leg that
paints the block in the mirror window is Windows-gated.

## What landed

- `MirrorStatus` (`include/linkpoint_oculus/xr_mirror_status.h` +
  `src/xr_mirror_status.cpp`) — a view, not a state machine:
  it owns nothing and stores no session state of its own. The
  caller hands it non-owning pointers to the subsystems that
  already exist (any may be null: an unwired subsystem reads
  as "no data" instead of crashing the block, so the block
  keeps its shape while the shell grows), and `block(now_s)`
  assembles the lines, joined with '\n', no trailing newline.
  The block was five lines at M7.3 and gained a sixth (voice)
  line in M11.6 — see docs/M11-VOICE-LINE.md:

      login: connected
      frame 11.1 ms mean, 11.1 ms p95, 90.0 fps, 0 dropped
      boundary clear, 2.00 m to edge
      idle: active, idle 12 s
      comfort: snap 45°, smooth, standing, eye 1.70 m, walk 3.0 m/s, vignette off
      voice: live (open mic) | nearby (20 m) | 2 speaking

- The login line prefers the SessionResumer's line when one
  is wired ("connected" / "connection dropped — retry 1/5 in
  1s" / "reconnecting (attempt 2/5)" / "reconnect failed
  after 5 attempts" / "reconnect stopped"), so the mirror
  window shows reconnecting vs failed without a second line.
  When the resumer's line comes back empty — a bad or
  backwards clock — it falls back to the LoginController's
  state name ("login: idle" / "login: failed" / ...) rather
  than inventing a line; with neither wired it reads
  "login: no session".
- The other four lines flow through verbatim from the
  subsystems' own one-liners, so there is exactly one place
  that formats each fact: the frame timing's `hud_line()`
  ("no frames yet" before any frame), the boundary guard's
  `status_line()` ("no bounds yet" / "boundary near, 0.30 m
  to edge"), the idle tracker's `status_line(now_s)` under
  an "idle: " prefix, and a comfort summary composed from
  the live settings — turn ("snap 45°" while snap turning,
  "smooth turn" while smooth), locomotion, posture, the
  effective eye height, the walk speed, and the vignette
  ("off" or its strength). The summary reads the settings,
  not a copy: a panel click changes the block's next line.
- `warning_active()` is the mirror window's highlight
  signal: true while the boundary guard is warning, the
  wearer is away, the login failed / is not linked / was
  refused for ToS, or the resumer has failed its retries.
  Dropped frames are deliberately not a warning — the count
  is in the frame line, not a highlight. The block never
  hides a warning behind a summary: every line is always
  present.
- `block()` refuses a non-finite or negative `now_s`
  (returns "" and sets `last_error`), the same clock rule
  the resumer uses.

## Verification

Harness **2300 checks / 0 failures (76 new)** — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest passed,
5 sequential + 2 parallel runs clean. The harness caught
one of my own test bugs before landing: after the 0.4 s
countdown check, the stopped-line check called
`login_line(0.0)` — a backwards clock against the resumer,
so the line correctly fell back to the controller's "idle"
and the check failed; the test now moves forward to 0.5 s
and says so in the code. The implementation was right.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the Win32
leg that paints the block in the mirror window has not been
written or run. UNVERIFIED-AGAINST-REAL-DLL: the login line
is proven against the mock base only. No `lp_*` surface is
involved — this is pure shell presentation of shell state.

## Next workable step

M7.4 in-VR logout / quit flow (a confirm panel on the M7.1
pattern, logout through the base bridge, session teardown
order — the confirm state machine is pure shell logic), or
the M2 Filament seam once the Windows leg moves. Voice
transport (M5.6) stays a base/core question. Filament seam
+ grid content remain Windows-gated.
