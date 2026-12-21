# M11.7 teleport panel history rows (Dec 4, 2026)

The M7.5 quick teleport panel gains Back / Forward rows from
the M8.4 history, so the wearer can step back through visited
positions from the panel instead of only from the history
object. The logic half lands here; the Filament leg that draws
the panel is Windows-gated.

## What landed

- `TeleportPanel` takes an optional `TeleportHistory*`
  (`include/linkpoint_oculus/xr_teleport_panel.h` +
  `src/xr_teleport_panel.cpp`) — two new constructors and a
  `set_history()` for wiring after construction, following
  the M11.4 optional-pointer pattern. A null or invalid
  history leaves the panel unwired and it behaves exactly
  as before: no Back / Forward rows, no recording. Every
  existing call site compiles unchanged.
- Rows, top to bottom, with a history wired: row 0 Home,
  row 1 Back, row 2 Forward, rows 3..N+2 the landmarks in
  the store's order, last row Close. Without a history the
  rows are unchanged (Home, landmarks, Close). `row_count()`,
  `row_kind()`, `row_label()`, and `row_at()` all read the
  live wiring, and `refresh()` recomputes the height — the
  the frame loop calls it after wiring or unwiring a history, the same
  as after adding or removing landmarks. Two new row kinds
  (`kBack`, `kForward`) and labels ("Back", "Forward").
- A Home or landmark teleport records its departure — the
  rig's position before the move — into the history, so
  Back can return to it. The record happens only once the
  move has succeeded, so a refused move records nothing
  and Back never returns the wearer to a position they
  never left. A teleport to where the wearer already is
  is a no-op in the history (the duplicate-departure rule),
  so one Back is the whole chain.
- Back / Forward are history navigation, NOT new teleports:
  they call `history->back()` / `forward()` directly, are
  never recorded, and emit their own event kinds
  (`kWentBack` / `kWentForward`, names "Back" / "Forward",
  carrying the destination feet) instead of `kTeleported`,
  so the app can tell a history step from a fresh teleport
  when counting teleports. A Back / Forward click with an
  empty stack is refused with the rig untouched, the same
  as any other refused click. `can_go_back()` /
  `can_go_forward()` are live passthroughs for the Filament
  leg (greying the rows when there is nothing to step to).

## Verification

Harness **6245 checks / 0 failures (129 new)** — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest passed
(1/1), 3 sequential reruns clean. (Three earlier reruns
showed 55 failures on my own wrong mock path — a bare
`libmock_base.so` that dlopen will not find without a slash;
with `./libmock_base.so` they pass. The console entry still
prints its honest no-runtime / not-linked lines.)
The new checks: the names, the unwired panel (no history,
explicit null, invalid history — all two rows), the wired
layout (four rows empty, six with two landmarks, the
landmarks shifted down by two, the height following),
`row_at` at four and six rows (the boundary rule still
belongs to the row below), the empty-stack refusals, the
full flow (Home records, landmark records, Back restores
feet + yaw, Forward returns, a new teleport after Back
abandons the forward path, the last Back restores the
original feet and yaw, Back past the start refused), the
duplicate-departure no-op, `set_history()` wiring and
unwiring after construction (row count live, height stale
until refresh), and the UiPointer wiring (only a click on
this panel's id applies, Back stepping through it, hidden
panel refusing).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the Filament
leg that draws the panel has not been written or run. No
`lp_*` surface is involved — pure shell wiring between the
panel and the history the shell already holds; the move stays
local only, and sending it to the grid waits on the core
agent-update path in linkpoint-base (follow-up, not a
blocker).

## Next workable step

The M11 queue is now complete (M11.1–M11.7 all landed). Next
workable step: scope an M12 queue from the follow-ups the
earlier queues deferred, or the M2 Filament seam once the
Windows leg moves. Voice transport (M5.6) stays a base/core
question. Filament seam + grid content remain Windows-gated.
