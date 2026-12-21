# M7.5 quick teleport panel (Dec 4, 2026)

Landmarks + home on one panel, so the wearer can jump
across the grid without taking the headset off.
`TeleportPanel`
(`include/linkpoint_oculus/xr_teleport_panel.h` +
`src/xr_teleport_panel.cpp`) is the logic half — the
panel geometry, the row layout, the click-to-teleport
mapping, and the labels, provable on the Linux dev VM;
the Filament leg that draws the panel and where it
floats in the world are the Windows-gated next chunk.

## The panel

A panel on the M7.1 pattern: one `UiPanel` (0.9 m
wide, 0.1 m per row, centred 1.5 m out at 1.6 m up —
the settings panel's reach and row height),
`handle_ui_event()` taking a `UiPointer` click
straight off the aim ray, `row_label()` for the
Filament leg and the mirror window. Rows, top to
bottom, read live from the M5.5 `LandmarkStore`:

- row 0 — Home: "Home";
- rows 1..N — one per landmark, in the store's order
  (name ascending, id breaks ties), labelled with the
  landmark's name;
- last row — Close: "Close".

The whole row is the button (u is ignored); v picks
the row, and a click exactly on a row boundary belongs
to the row below it, the same convention as the
settings and logout panels. A hidden panel refuses
clicks, non-finite coordinates are refused, and a
click on any other panel's id is ignored — a stray
click through a closed panel never teleports the
wearer somewhere they cannot see.

## Home and landmarks

Home is a stored feet position + yaw (default the
origin at yaw 0 — the app sets the real home with
`set_home()`, e.g. the login position). Clicking Home
moves the rig to home; clicking a landmark moves the
rig to that landmark's position. Both go through
`AvatarRig::reset()`, the rig's own repositioning
call: a landmark teleport keeps the wearer's yaw and
takes the landmark's feet position exactly as stored,
including an elevated z (SL landmarks can sit on a
platform at z = 100), while a Home click takes the
stored home yaw too. Every teleport emits a
`kTeleported` event carrying the destination name
("Home" or the landmark's name) and the feet position
the rig moved to; Close hides the panel and emits
`kClosed`.

The move is local only: the rig moves the local view,
and sending the movement to the grid waits on the
core agent-update path, which does not exist in
linkpoint-base yet (follow-up, not a blocker) —
exactly the M3 rig's caveat, and the shell invents no
movement protocol. Teleporting to a search result (as
opposed to a stored landmark) waits on the core's
teleport surface the same way.

## Live rows

The store is the app's, held as a non-owning pointer,
and the rows read it live: `row_count()`,
`row_label()`, `row_kind()`, and `row_at()` all
reflect the store as it stands when called, so a
landmark added or removed after the panel opened
simply appears or stops being a row. Only the panel
geometry can go stale — the height is
`row_count() * 0.1 m`, and `refresh()` recomputes it;
the frame loop calls `refresh()` after adding or removing
landmarks (the constructor calls it once), before
showing the panel. `set_home()` refuses a null or
non-finite position and leaves the stored home alone.

## Verification

Harness: **2511 checks / 0 failures (123 new)** — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest
passed, 5 sequential + 2 parallel runs clean, the console
entry still prints its honest no-runtime / not-linked
lines. The harness caught a real bug before landing: the
row-boundary mapping — `1.0 - 0.8` is `0.19999999999999996`
in binary floating point, so `(1.0 - v) * count` lands just
under the integer on an exact decimal boundary and maps
the click to the row above it; `row_at()` now adds a
`1e-9` epsilon (at most 1e-10 m on the panel). The same
latent float issue sits in the settings and logout panels'
identical formula — their tests never hit an inexact
decimal boundary (the 2-row 0.5 case is exact), so it is
a follow-up, not part of this step. The harness proves: the names, the default
geometry (0.9 m wide, 0.2 m high with an empty
store), null store / null rig / invalid panel
refusals, the row mapping at two and five rows
(including the boundary rule), the live landmark
order (name ascending) and labels, `set_home` and
its refusals, the Home click (feet + yaw), the
default home (origin, yaw 0), landmark clicks (feet
moved, yaw preserved, elevated z kept), Close
hiding the panel and refusing further clicks,
non-finite and out-of-range click refusals,
`refresh()` growing and shrinking the height with
the store, a removed landmark stopping being a row,
and the UiPointer wiring (only a click on this
panel's id applies, and only while it is visible).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the
Filament leg that draws the panel is not written, and
no Windows + Rift run has confirmed the flow. No
`lp_*` surface is involved — pure shell logic around
the store and the rig the shell already holds; the
grid-side agent update waits on the core.
