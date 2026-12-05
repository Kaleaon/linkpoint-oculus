# M10.7 name-tag display options (Dec 4, 2026)

`NameTagOptions` + `NameTagPanel` — the wearer's preferences
for how nearby avatars' name tags are shown, on the M4
roster: show / hide tags, the distance cutoff, and the
speaking highlight. This is the logic half only: the
options, the panel, their harness sections, and this doc.
The Filament leg that draws the tags (and the highlight)
and the Win32 leg that opens the panel are the
Windows-gated next chunks.

## What it does

- **Three preferences** — `NameTagOptions`:
  - `show_tags` (default on): off hides every tag, whatever
    the roster says — and hiding is not an error, so
    `tag_state_for()` still returns `true` with both flags
    false.
  - `max_distance_m` (default 32, the roster's own
    default): the tag cutoff in metres, in (0, 1000].
  - `speaking_highlight` (default on): whether a speaking
    avatar's tag is drawn highlighted.
  Every setter refuses an invalid value and leaves the
  options untouched; every successful mutation emits one
  `kSettingChanged` event (bools as 0 / 1); `reset()`
  restores the defaults and emits one `kReset`.
- **The options' cutoff replaces the roster's** — the
  roster still owns presence and the tag geometry, but the
  wearer's preference is the distance that counts. The
  roster gains `nametag_visible_at(id, head_pos,
  head_orient, max_distance_m, out)` for exactly this; the
  plain `nametag_visible()` is now that call with the
  config's distance, so its behaviour is unchanged. The
  options never reimplement the FOV math — a second copy
  of it would drift.
- **`tag_state_for()` is the application half** — for one
  avatar, from the roster + the head pose under these
  options, the `NameTagState` the Filament leg draws:
  - `visible` = `show_tags` AND the roster's tag
    visibility at this cutoff (range + the 0.9 rad
    half-FOV);
  - `highlighted` = `visible` AND `speaking_highlight`
    AND the avatar speaking (the roster's hysteresis state,
    not the raw voice level — a voice packet gap never
    flickers the highlight). A muted avatar never speaks
    (the roster's rule), so it is never highlighted either.
  The Filament leg calls this once per avatar per frame.
  Refusals (unknown id, null out, bad head args) leave
  `*out` untouched and set `last_error`.
- **The panel, on the M7.1 pattern** — `NameTagPanel`:
  four equal-height rows on a 0.9 x 0.4 m panel at the
  settings panel's placement (1.5 m out, 1.6 m up, facing
  +X): show tags (toggle shown / hidden), tag distance
  (cycle 8 / 16 / 32 / 64 m), speaking highlight (toggle
  on / off), reset to defaults. Labels read the live
  options (`"Name tags: shown"`, `"Tag distance: 32 m"`,
  `"Speaking highlight: on"`, `"Reset to defaults"`).
  Clicks forward the options' events as panel events; a
  hidden panel refuses clicks; `handle_ui_event()` takes a
  `UiPointer` click on this panel's id. The panel binds
  to the M11.2 store (M16.2), not a bare options object:
  every click goes through the store's setters, so it
  persists write-through exactly like an app call, and
  the panel and the app share the one store's options.
  The bare-options constructor is gone on purpose — a
  bare pointer has no save path.
- **Its own panel, not four more rows on M7.1** — the
  settings panel's seven-row contract is landed (row_at,
  labels, geometry), and growing it to eleven rows would
  change every one of those. The wiring is the same
  pattern — a panel owning a `UiPanel` plus a non-owning
  pointer to the store the app owns (M16.2) — and the app
  opens this panel from the settings area the way it opens any
  other panel.

## App wiring (not implemented in main yet)

Per frame, for each avatar the roster lists, the app calls
`options.tag_state_for(roster, id, head_pos, head_orient,
&state)` and hands the state to the Filament leg, which
draws the tag at the roster's `nametag_anchor()` when
`visible` and adds the speaking highlight when
`highlighted`. The panel opens from the settings area; its
clicks go through `UiPointer` the way the M7.1 panel's do.

## Files

- `include/linkpoint_oculus/xr_nametag.h` +
  `src/xr_nametag.cpp` (new)
- `include/linkpoint_oculus/xr_nametag_panel.h` +
  `src/xr_nametag_panel.cpp` (new)
- `include/linkpoint_oculus/xr_social.h` +
  `src/xr_social.cpp` (new `nametag_visible_at()`;
  `nametag_visible()` now delegates to it)
- `tools/probe_harness.cpp` (M10.7 section)
- `CMakeLists.txt` (new sources)
- `docs/M10-NAMETAG.md` (this file)
- `docs/M10-POLISH.md` + `docs/SCOPE.md` (M10.7 checked)

## Verification (Linux)

- probe_harness: 5617 checks / 0 failures (152 new). Direct
  g++ -Wall -Wextra clean; CMake + ctest clean. The harness
  caught nothing this run — all 152 new checks passed on
  the first run.

## Not in this chunk

- The Filament leg drawing the tags (and the highlight)
  and the Win32 leg opening the panel are Windows-gated.
- Persistence of the options across runs is a follow-up
  (the M6.2 `ComfortSettingsStore` pattern) — this module
  is the in-memory options only, the same split as M6.1 /
  M6.2.
- No `lp_*` surface is involved: the options change what
  the shell draws, never what the grid sees.
- Everything here is UNVERIFIED-ON-WINDOWS /
  UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
  it against a real user.
