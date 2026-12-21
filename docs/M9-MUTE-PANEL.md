# M9.3 mute / block panel (Dec 4, 2026)

The third item of the M9 queue (docs/M9-COMMUNICATION.md):
`MutePanel` — the M4 roster's local mute set as clickable
rows on the M7.1 panel pattern, so the wearer can see who
they have muted and unmute them from inside the headset.

## What it is

- **Rows, top to bottom, read live from the roster:**
  one row per muted avatar in display-name order (the
  display name when the avatar is still listed, the agent
  id + " (left)" when they left — the mute set survives
  leaves, the M4 rule, so a muted avatar who walked out
  of range stays listed until the wearer unmutes them),
  then an "Unmute all" row (only when at least one avatar
  is muted), and "Close" as the last row. With an empty
  mute set the panel shows Close only, like the friends
  panel with an empty roster.
- **Clicks:** a muted-avatar row unmutes that avatar
  (kUnmuted, carrying the id and the name shown on the
  row); Unmute all unmutes every muted avatar at once
  (one kUnmutedAll event carrying the count — including
  avatars past the display cap); Close hides the panel
  (kClosed). A click on a row whose avatar is no longer
  muted is refused rather than inventing an unmute.
- **Display cap:** at most max_rows muted avatars are
  listed (default 32, the same cap as the friends panel).
  The cap is a display limit, not a roster limit — the
  name-sorted first max_rows win. Unmute all always
  unmutes the whole set.
- **Geometry:** 0.9 m wide, centred 1.5 m in front of
  the origin at 1.6 m up, facing +X — the same reach and
  height as the settings, teleport, and friends panels.
  Height is row_count() * 0.1 m, recomputed by refresh();
  the frame loop calls refresh() once per frame (the mute set
  moves whenever any panel mutes or unmutes).
- **Mirror window:** `summary_line()` reads
  "Muted: Ada, Bo (2)", "Muted: none" with an empty set,
  "mute panel: invalid" when the panel is invalid. It
  lists the whole mute set, not just the display-capped
  rows.
- **Roster addition:** `SocialRoster::muted_ids()` returns
  a copy of the muted ids in mute order — the panel needs
  to enumerate the set, and the roster previously exposed
  only `is_muted()` / `muted_count()`. The panel re-sorts
  by display name for display.

## What it is not

- **Not a grid-side block or mute.** The mute is LOCAL
  only — the grid-synced mute list waits on the `lp_*`
  presence surface in linkpoint-base (follow-up, not a
  blocker). There is no block action here at all: no
  `lp_*` block surface exists, and the shell invents no
  mute or block protocol. The queue item is named
  "mute / block panel"; only the mute half is
  implementable in the shell today, so the panel ships
  the mute half and the block half waits on the core.
- **Not rendered yet.** The Filament leg drawing the
  panel and where it floats in the world are
  Windows-gated; where the panel lives is Joe's call
  when work reaches it.

## Verification

Harness 4127 checks / 0 failures (152 new) — CMake build
clean, ctest passed, 3 sequential direct reruns clean,
console entry still prints the honest no-runtime /
not-linked lines.
Coverage: default geometry + names, invalid panels
refusing every call, the empty mute set (Close only),
name-ordered rows (including a muted avatar who left,
shown by id + " (left)"), the display cap, `row_at()`
boundaries (including the 0.8 epsilon case), per-avatar
unmute, unmute-all (including past the display cap and
the count), Close, the UiPointer end-to-end (aim at an
Unmute row, press, release, the roster is unmuted),
`muted_ids()` order + survival after a leave, and the
summary line.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. The mute is LOCAL
only — the grid-synced mute list waits on the `lp_*`
presence surface in linkpoint-base (follow-up, not a
blocker); the Filament leg drawing the panel is
Windows-gated.

## Files

- `include/linkpoint_oculus/xr_mute_panel.h`
- `src/xr_mute_panel.cpp`
- `include/linkpoint_oculus/xr_social.h` +
  `src/xr_social.cpp` (`muted_ids()` only)
- `docs/M9-MUTE-PANEL.md` (this file)
- `docs/M9-COMMUNICATION.md` (M9.3 checked)
- `docs/SCOPE.md` (M9.3 checked)
