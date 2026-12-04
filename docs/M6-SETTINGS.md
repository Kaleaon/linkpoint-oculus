# M6.2 settings persistence (Dec 4, 2026)

The M6.2 logic half: the comfort settings survive a restart —
`ComfortSettingsStore` (`include/linkpoint_oculus/xr_settings.h` +
`src/xr_settings.cpp`).

## What it holds

- **File** — `comfort_settings.txt`, one `key=value` line per
  setting, in the per-user app-data dir (same parent as the
  diagnostics prefs file):
  `%LOCALAPPDATA%\Linkpoint\comfort_settings.txt` on Windows,
  `~/.local/share/linkpoint/comfort_settings.txt` on the Linux
  console build. No secrets ever live in it — eight shell
  preferences.
- **Format** — eight lines, fixed order on save: `turn_mode`,
  `snap_turn_angle_deg`, `locomotion_mode`, `seated`,
  `standing_eye_height_m`, `seated_eye_height_m`,
  `walk_speed_m_s`, `vignette_strength`. Doubles are written
  with 17 significant digits, so a save / load round-trip is
  exact — what was set is what comes back, bit for bit.
- **Defaults** — a missing file starts on the M6.1 defaults;
  that is not an error.
- **Malformed lines ignored** — no `=`, unknown key, empty
  value, a bad enum word, a free snap angle, an out-of-range
  height / speed / vignette, `nan`, a number with junk after
  it (`3.5junk`), `seated=yes` — all leave that one setting
  alone and never touch the others. A later valid line for the
  same key wins; a later invalid line does not clobber the
  earlier valid one.
- **Setters are the gate** — every value from the file is
  applied through the `ComfortSettings` setters, so the file
  can never smuggle in a value the setters would refuse. The
  file is data; the setters decide.
- **Write-through** — every successful setter rewrites the
  file immediately, so a crash right after changing a setting
  still leaves the new choice on disk. A refused setter
  returns false, leaves the settings untouched, and does not
  rewrite the file.
- **In-memory mode** — an empty path means no file is read or
  written; the setters still work and `save()` reports that
  nothing was written.

## What it is not

- No UI: the VR settings panel and the mirror window will
  edit through the store; their leg is Windows-gated. Which
  panel shows which setting is Joe's call when work reaches
  it, batched with the other open questions.
- No OpenXR calls, no rendering, no grid traffic — the
  settings are pure shell preferences, so no `lp_*` surface
  is involved and the shell invents no protocol.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real user.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1257 checks / 0 failures (57 new), 6
sequential reruns + 4 parallel runs all green, no leftover
temp dirs.
