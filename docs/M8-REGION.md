# M8.5 region info panel (Dec 4, 2026)

Region name, parcel, and the wearer's position as a read-only
panel — the answer to "where am I?" for someone in a headset
who cannot glance at a desktop.

## What it is

`RegionInfoPanel` (`include/linkpoint_oculus/xr_region_panel.h` +
`src/xr_region_panel.cpp`) — six fixed rows on the M7.1 panel
pattern, 0.9 m wide and 0.6 m high, centred 1.5 m in front of
the wearer at 1.6 m up, facing +X:

- **Region: \<name\>** — the region name the app fed in, or
  "—" until any region data exists.
- **Parcel: \<name\>** — the parcel name, or "—".
- **Owner: \<name\>** — the parcel owner, or "—".
- **Position: (x, y, z)** — the M3 `AvatarRig`'s feet, one
  decimal, read live every time the label is asked for.
- **Facing: \<yaw\> deg** — the rig's yaw, one decimal, live.
- **Close** — hides the panel.

The panel is read-only by design: clicking an info row is
refused (last_error says so, no event, the rig untouched).
Only Close does anything — it hides the panel and emits
kClosed. A click exactly on a row boundary belongs to the row
below it, the same convention as the settings, logout,
teleport, and friends panels, with the same `+1e-9` epsilon:
`1.0 - 5.0/6.0` is `0.16666666666666663` in binary floating
point, so the 5/6 boundary would otherwise map to the row
above it.

`set_region_info()` feeds in the grid data (the app's job,
once the core surface exists); `clear()` forgets it again.
An empty region is not an invalid panel — the name rows go
back to "—" and the position / facing rows keep reading the
rig, so the panel is useful from the first frame even before
any region data arrives. `summary_line()` is one line for the
mirror window — `"region: Home Island — My Parcel (128.0,
64.0, 21.5)"`, or `"region: no data"`.

## Verification

Harness 3324 checks / 0 failures (98 new) — direct `g++
-Wall -Wextra` clean, CMake build clean, ctest passed, 5
sequential reruns clean, console entry still prints the honest
no-runtime / not-linked lines. The harness caught my own test
bug before landing (the end-to-end pointer test first assumed
a hover at v 0.5 was a clickable row — it is the position row,
read-only, so the click is correctly refused).

## What is NOT here

- The region / parcel data itself: no `lp_*` surface exists
  in linkpoint-base yet (follow-up, not a blocker). The shell
  displays what the app feeds it and invents no region
  protocol — a region name the app has not set reads "—",
  never a guess.
- The Filament leg drawing the panel and where it floats are
  Windows-gated; where the panel lives is Joe's call when
  work reaches it.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing here has
run against a real headset. UNVERIFIED-AGAINST-REAL-DLL: the
region data has never come from live grid data.
