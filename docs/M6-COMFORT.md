# M6.1 comfort settings (Dec 4, 2026)

The M6.1 logic half: the shell-side comfort settings for VR —
`ComfortSettings` (`include/linkpoint_oculus/xr_comfort.h` +
`src/xr_comfort.cpp`).

## What it holds

- **Turn mode** — snap (default, the M3 default) or smooth.
  The snap angle is one of 15 / 30 / 45 / 90 degrees (default
  45); a free angle is refused, so the world can always line
  up again after a turn. Smooth turning ignores the angle —
  `turn_step_deg()` returns 0 while smooth.
- **Locomotion mode** — smooth (default) or teleport. This is
  the user's preference only: it never rewrites an intent.
  The M3 input seam still arms the teleport gesture and the
  rig still applies whichever intent arrives.
- **Seated / standing** — standing by default. Each mode
  keeps its own eye height (standing default 1.7 m, range
  1.0–2.2; seated default 1.2 m, range 0.8–1.6);
  `effective_eye_height_m()` returns the one for the current
  mode. Heights are the user's own eye height above the
  floor — the rig adds them to the feet position for the head
  pose, they are not a camera offset.
- **Walk speed** — metres per second, default 3.0 (the rig's
  walk speed), 0.5–6.0.
- **Vignette** — comfort tunnelling strength during smooth
  movement, 0.0 (off, default) to 1.0. `vignette_active()`
  is true exactly while locomotion is smooth and the
  strength is above 0 — teleporting never tunnels.

## Rules the harness proves

- Every setter refuses an invalid value (unknown enum, free
  snap angle, out-of-range or NaN double) and leaves the
  settings untouched, with `last_error()` set and no event
  emitted.
- Every successful mutation emits exactly one
  `kSettingChanged` event carrying the setting name and the
  new value (enums and seated as their numeric value);
  `reset()` restores all defaults and emits one `kReset`.
  `events()` is cleared at the start of every mutating call.
- The snap step follows the stored angle when snap turning
  resumes; changing the angle while smooth never re-snaps.
- The standing height never moves a seated user (and vice
  versa) — each mode's height is stored separately and only
  the current mode's is effective.
- `is_default()` is true exactly at the defaults, before
  any change and after a reset.

## What it is not

- No persistence: saving / loading these settings to disk
  is M6.2 (the DiagnosticsPrefs text-file pattern).
- No OpenXR calls, no rendering, no grid traffic — the
  settings are pure shell preferences, so no `lp_*` surface
  is involved and the shell invents no protocol.
- The VR settings panel that edits these, and the Filament
  leg that draws the vignette, are Windows-gated next
  chunks; which panel shows which setting is Joe's call
  when work reaches it, batched with the other open
  questions.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real user.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1200 checks / 0 failures (89 new), 6
sequential reruns + ctest all green.
