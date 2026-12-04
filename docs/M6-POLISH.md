# M6 comfort, settings & session polish (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity. M6
is the polish pass: the comfort, settings, and session
behaviour that makes the viewer livable for long sessions in
a headset. Each item follows the same split as M1–M5 — the
harness-provable logic half lands here first, the Filament /
Win32 leg and any `lp_*` core surface follow when their gates
clear. The shell never reimplements protocol: anything that
needs the grid waits on linkpoint-base.

## Queue (in order)

- [x] **M6.1 comfort settings** (Dec 4, 2026):
  `ComfortSettings` — snap / smooth turn (snap angle 15 /
  30 / 45 / 90, default 45), smooth / teleport locomotion
  preference, seated / standing eye heights (1.7 m / 1.2 m
  defaults), walk speed (default 3.0 m/s), movement
  vignette strength (default off, active only while smooth)
  — see docs/M6-COMFORT.md. Pure shell preferences, no
  `lp_*` surface involved. The VR settings panel and the
  Filament vignette leg are Windows-gated.
- [x] **M6.2 settings persistence** (Dec 4, 2026):
  `ComfortSettingsStore` — save / load the M6.1 comfort
  settings to a per-user text file, DiagnosticsPrefs pattern
  (exact `key=value` lines, malformed lines ignored, missing
  file means defaults, setters gate every value,
  write-through on success) — see docs/M6-SETTINGS.md. No UI,
  no network.
- [x] **M6.3 recenter / play-space calibration** (Dec 4, 2026):
  `PlaySpaceCalibration` — recenter the yaw (the rig's
  forward becomes the headset's forward) and set the floor
  height from the headset's tracked position; the yaw offset
  is normalised to [0, 360), the floor offset is the tracked
  eye height minus the configured one clamped to [-1, +1] m
  — see docs/M6-RECENTER.md. The real `xrLocateSpace` reads
  are Windows-gated; the calibration is per-session, not
  persisted.
- [x] **M6.4 frame timing / performance HUD** (Dec 4, 2026):
  `FrameTiming` — rolling frame time (mean / p95 over the
  last 120 frames), dropped-frame count (frames past 2x the
  target interval), and a one-line HUD string the mirror
  window can print — see docs/M6-FRAME-TIMING.md. Logic
  half: statistics only, no rendering — the Filament leg
  drawing the HUD is Windows-gated.
- [x] **M6.5 boundary / guardian proximity** (Dec 4, 2026):
  `BoundaryGuard` — play-space rectangle (0.5–20.0 m per
  side), signed distance to the nearest edge (positive
  inside, negative outside), three-level proximity
  (clear / near / at-edge) with hysteresis (near enter
  0.5 m / exit 0.65 m, edge enter 0.15 m / exit 0.30 m,
  all thresholds exclusive), status line for the mirror
  window — see docs/M6-BOUNDARY.md. Logic half: geometry
  only — the real OpenXR boundary reads
  (`xrGetReferenceSpaceBoundsRect`) are Windows-gated.
- [x] **M6.6 in-VR text entry** (Dec 4, 2026):
  `VrKeyboard` — laser-pointer keyboard panel (fixed
  5-row key map, one-shot shift, edit buffer capped at
  the chat text cap, submit / dismiss) feeding the M4
  chat log's local echo via `submit_to_log()` — see
  docs/M6-KEYBOARD.md. Logic half: key map + edit buffer
  state machine. The Filament leg drawing the keyboard is
  Windows-gated; what the panel looks like is Joe's call
  when work reaches it.
- [x] **M6.7 idle / auto-away** (Dec 4, 2026):
  `IdleTracker` — idle timer from the last controller
  input, away after a configurable threshold (default 10
  minutes, settable 30–3600 s, exclusive boundary),
  auto-away clears on the next input, backwards clock
  refused, reset + status line for the mirror window —
  see docs/M6-IDLE.md. Logic half: timer + state only —
  whether away is reported to the grid waits on the `lp_*`
  presence surface (base-gated, follow-up). **The M6 queue
  is now complete.**

## Not in M6

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M6 either; it moves when the core does.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
