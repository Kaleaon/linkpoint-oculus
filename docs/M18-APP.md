# M18 the last app-ownable gap (Dec 20, 2026)

M17 finished the named-follow-up layer. The M18
survey found the well nearly dry: every named
app-ownable follow-up in the M1–M14 docs is closed
by M15–M17, and everything left is base-gated,
Windows/leg-gated, or Joe's call. M18 is therefore
one item long, stated plainly rather than padded:
the play-time line the M8.6 clock always had a
mirror-window line for, which the M7.3 status block
never carried. Each item follows the same split as
M1–M17 — the harness-provable logic half lands here
first, the Filament / Win32 leg follows when its
gate clears.

## Queue (in order)

- [x] **M18.1 play-time line on the mirror status
  block** (Dec 20, 2026): `MirrorStatus` takes an
  optional trailing `SessionClock*` and `block()`
  gains a seventh line, last after voice —
  `play: in-world 1:23:45, total 5:01:03` from the
  clock's `status_line(now_s)`, `play: no data`
  unwired. Play time is never a warning. The clock
  argument goes in at the VrApp-assembly caller when
  it exists (the clock lives on the play-time
  session the app owns), not main.cpp; painting the
  block is the M7.3 leg half, separate. See
  docs/M18-PLAY-TIME-LINE.md. Harness 9483 checks,
  0 failures (7 new).

## Not in M18

- Anything SteamVR-specific; Quest standalone
  (different model, different repo if Joe ever wants
  it — see SCOPE.md).
- The M2 Filament seam, the real `xr*` action reads,
  and painting the status block in the mirror window
  stay Windows-gated wherever they sit; the M1 first
  Windows build and first run against a real
  `linkpoint_base.dll` stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core
  question; the sit / pay execution behind M11.1
  stays base-gated on the `lp_*` object-action
  surface.
- No panel `refresh()` runs in `tick()` — the frame
  loop wires it when the panels are drawn (the
  22-spot staleness fix landed with M17.6's queue
  close).

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run
proves it, and UNVERIFIED-AGAINST-REAL-DLL until
proven against live grid data.
