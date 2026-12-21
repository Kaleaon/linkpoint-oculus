# M17.5 session summary teleport watch owned by the app (Dec 20, 2026)

## What it is

`VrApp::tick()` drains the wired teleport panel's
events and notes a genuine teleport into the wired
session summary, so the caller stops calling
`note_teleport()` by hand. It closes the third of the
three M13.1 watches (chat M17.3, gesture M17.4,
teleport here). `kTeleported` is noted;
`kWentBack` / `kWentForward` are history navigation,
never noted, and `kClosed` is drained unnoted with
them. Sending the move to the grid still waits on the
core agent-update path.

## Consume, not remember

The panel's `events()` is a single-slot "what this
click did" buffer: `handle_click()` clears it first,
then pushes at most one event, and nothing else
cleared it — the panel has no per-frame tick. A naive
tick drain would note the same teleport on every
frame until the next click. Two shapes fix that, and
the landing run picked consume:

- **Consume (landed):** `TeleportPanel::clear_events()`
  is new; the watch copies the buffer, clears it, and
  notes a `kTeleported` from the copy. Every click
  counts exactly once — including a repeat teleport
  to the same landmark, whose event is byte-identical
  to the last (same name, same feet; the event carries
  no sequence number or timestamp).
- **Remember (rejected):** the watch keeps the last
  event it processed and skips a matching buffer. No
  panel change, but the identical repeat above is
  wrongly skipped — a real undercount, not a corner
  case. The harness pins the repeat counting again,
  which only consume passes.

Ordering note for the future leg: the leg reads
subsystem events after `tick()` (the M16.6 pattern),
so a leg that also wants the panel's events must read
them before `tick()` in the frame, or the app must
forward them as its own events the way M14.6 forwards
the player's. Not a blocker now: no leg exists, and
`main.cpp` does not construct `VrApp` yet.

## Rules

- The watch needs a teleport panel wired
  (`VrAppPanels.teleport`; there is no trailing
  argument). With a summary but no panel, the caller
  keeps calling `note_teleport()` by hand. With a
  panel but no summary, the tick still drains, so a
  stale click never surfaces later.
- The caller must not call `note_teleport()` for a
  panel teleport the watch will see, or it counts
  twice — the M17.3/M17.4 rule.
- Two clicks before any tick count only the second:
  the panel keeps only the latest click. That loss is
  the panel buffer's shape, pinned in the harness.
- A refused tick (backwards clock, no session) notes
  nothing and leaves the click buffered; the next
  good tick counts it.
- `start_session` drains the buffer unnoted with the
  counter reset, so a pre-session click or the last
  session's unticked tail never counts in the new
  session — the chat resync's rule for old history.
- The watch emits no app event, and a refused note
  never fails a frame.

## Harness

Section `appsummteleport` in `tools/probe_harness.cpp`:
basic watch (click counts on the first tick, buffer
drained, second tick counts nothing twice, identical
repeat counts again), Back / Forward / Close drained
unnoted, two clicks one tick, refused tick, no-panel
hand note, no-summary drain, pre-session click and
second-session reset. See docs/M17-APP.md for the
check count.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET, and
UNVERIFIED-AGAINST-REAL-DLL — nothing here has run on
Windows or a Rift.
