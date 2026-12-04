# M8.4 teleport history (Dec 4, 2026)

Back / forward through the rig positions the wearer has actually
visited this session, browser-style — one Back gets them home
without opening a panel and hunting for a landmark.

## What it is

`TeleportHistory` (`include/linkpoint_oculus/xr_teleport_history.h` +
`src/xr_teleport_history.cpp`) — two stacks over the M3
`AvatarRig`'s feet + yaw:

- **record() before every new teleport.** The app calls
  `record(feet, yaw)` with the position being left, before a
  genuine new teleport (M7.5 panel click, M5.5 landmark jump,
  the M3 rig's teleport intent). The record goes on the back
  stack; the forward stack is cleared — a new teleport after
  going back abandons the forward path, exactly like a browser.
  A record identical to the back stack's top is a no-op, so a
  double record of one departure never stacks two identical
  entries (one Back would land the wearer where they already
  are and the next Back would be the one that moves them).
  Same feet with a different yaw is a different departure and
  records. When the back stack is full (default cap 32) the
  oldest entry drops — the recent hops are the ones Back is
  for.
- **back() / forward() restore feet and yaw.** Both move the rig
  through `AvatarRig::reset()`, so the yaw comes back with the
  feet: back() pops the back stack's top onto the rig and pushes
  the rig's current position onto the forward stack, forward()
  reverses it. An empty stack is refused with the rig untouched.
  The yaw is normalised to [0, 360) on record, so 370 stores as
  10 and -90 as 270, and Back restores the normalised value.
- **History navigation is not a teleport.** back() / forward()
  must NOT be recorded — the app records only genuine new
  teleports, or the stacks corrupt themselves (a Back would
  record the position it is leaving, and the next Back would
  undo it). Walking between teleports still records correctly:
  the departure is wherever the feet are when the teleport
  fires, not the last destination.
- **clear() and a status line.** `clear()` empties both stacks
  and leaves the rig exactly where it is; `status_line()` is
  one line for the mirror window — `"history: 2 back, 1
  forward"`, or `"history: empty"`.

## Verification

Harness 3226 checks / 0 failures (157 new) — direct `g++ -Wall
-Wextra` clean, CMake build clean, ctest passed, 5 sequential
reruns clean, console entry still prints the honest no-runtime /
not-linked lines. The harness caught my own test bugs before
landing (the walk test used a dt above the rig's 0.25 s clamp
and a yaw-0 forward that moves +X, not +Y; the yaw test's
departures did not carry the yawed values; the duplicate-yaw
tail assumed forward() still worked after a record cleared it
— the implementation was right each time).

## What is NOT here

- The move is local only: sending it to the grid waits on the
  core agent-update path, which does not exist in linkpoint-base
  yet (follow-up, not a blocker) — exactly the M3 rig's caveat,
  and the shell invents no movement protocol.
- No panel: the queue asked for the history itself, not a UI
  for it. A Back / Forward control on the M7.1 panel pattern is
  a later decision, not smuggled in here.
- The Filament leg drawing any history UI and where it floats
  are Windows-gated; where it lives is Joe's call when work
  reaches it.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing here has
run against a real headset. No `lp_*` surface is involved — pure
shell state on data the shell already holds.
