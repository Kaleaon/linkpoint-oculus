# M7.1 in-VR settings panel (Dec 4, 2026)

The M7.1 logic half: the in-VR settings panel that wires
the M6 comfort settings to the M3 laser-pointer UI, so the
wearer can change their comfort settings without taking
the headset off — `SettingsPanel`
(`include/linkpoint_oculus/xr_settings_panel.h` +
`src/xr_settings_panel.cpp`). This opens the M7 queue.

## What it holds

- **A view onto the live settings, not a copy** — the
  panel holds a non-owning `ComfortSettings*` (the app's
  settings) and one `UiPanel` (the panel the Filament leg
  draws). A change made here is the change the rig and
  the renderer read, and a setting changed behind the
  panel's back shows in its labels on the next read.
  A null settings pointer or an invalid panel makes an
  invalid panel, and an invalid panel refuses every
  click.
- **Seven equal-height rows, top to bottom** — turn mode
  (toggle snap / smooth), snap angle (cycle 15 / 30 /
  45 / 90), locomotion (toggle smooth / teleport),
  posture (toggle standing / seated), walk speed (+0.5
  m/s per click, wrapping 6.0 back to 0.5), vignette
  (cycle 0.00 / 0.25 / 0.50 / 0.75 / 1.00), reset to
  defaults. Every row is one button across the panel's
  full width: `u` does not matter, `v` picks the row.
  The default panel is 0.9 m wide by 0.7 m high (7 rows
  of 0.1 m), centred 1.5 m in front of the origin at
  1.6 m up, facing +X.
- **Click to setting** — `handle_click(u, v)` applies the
  row's action to the settings and forwards the
  settings' own events as panel events, so the caller
  sees exactly what changed (a reset emits one `kReset`
  with an empty name). `handle_ui_event()` is the wiring
  shortcut for the frame loop: it takes a `UiPointer`
  event, ignores anything that is not a click on this
  panel's id, and applies the click's u/v.
- **Row mapping with an honest boundary rule** —
  `row_at(v)` maps v in [0, 1] to rows 0..6 top to
  bottom and returns -1 for a non-finite v or one
  outside [0, 1]; a click exactly on a row boundary
  belongs to the row below it (the higher index).
- **Labels for the renderer and the mirror window** —
  `row_label(row)` reads the live settings: "Turn mode:
  snap", "Snap angle: 45 deg", "Locomotion: smooth",
  "Posture: standing", "Walk speed: 3.0 m/s",
  "Vignette: 0.00", "Reset to defaults". Out-of-range
  rows and invalid panels have no label ("").
- **A hidden panel refuses clicks** — the panel only
  takes input while it is shown (`set_visible`), so a
  stray click through a closed panel never flips a
  setting the wearer cannot see. Refused clicks (hidden,
  invalid, non-finite coordinates, v outside [0, 1])
  leave the settings untouched, emit nothing, and set
  `last_error`.

## What it is not

- No OpenXR calls and no rendering: the Filament leg
  that draws the panel and feeds the real aim ray is
  the Windows-gated next chunk.
- No placement decision: where the panel floats in the
  world and how it opens is Joe's call when work
  reaches it — the default geometry is a sensible
  starting point, not a decision.
- No grid traffic: these are pure shell preferences,
  no `lp_*` surface is involved, and the shell invents
  no protocol.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real headset.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 2103 checks / 0 failures (145 new) direct
and via CMake + ctest (login-controller tests included).
All 145 new checks passed on the first run, including the
end-to-end one: the panel registered in a `UiPointer`,
aimed at with the ray, clicked with the trigger — the
click event drives the panel and flips posture to seated.
