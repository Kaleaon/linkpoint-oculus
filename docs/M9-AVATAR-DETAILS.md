# M9.2 avatar details panel (Dec 4, 2026)

`AvatarDetailsPanel` — one nearby avatar's details as rows
on the M7.1 panel pattern
(`include/linkpoint_oculus/xr_avatar_details.h`,
`src/xr_avatar_details.cpp`), the second item of the M9
queue (docs/M9-COMMUNICATION.md). The app opens it from a
friends-panel click: `open_from_friends_event()` takes a
FriendsPanel kFaced event straight off the M8.3 panel, and
the details panel shows that avatar until the wearer closes
it.

## Rows

Five fixed rows, top to bottom, read live from the M4
roster every time they are needed:

| Row | Label | Click |
| --- | --- | --- |
| 0 | `Name: Ada` | refused (read-only) |
| 1 | `Distance: 15.0 m` | refused (read-only) |
| 2 | `Speaking: yes` / `Speaking: no` | refused (read-only) |
| 3 | `Mute` / `Unmute` | toggles the roster's local mute |
| 4 | `Close` | hides the panel |

- The distance is the ground-plane distance from the rig's
  feet (z ignored, like the friends panel and the radar).
  The speaking state is the roster's hysteresis state, so a
  muted avatar reads `Speaking: no` — the roster forces it
  off on mute.
- The panel starts hidden with no subject: it only exists
  once the app opens it for an avatar (`open(agent_id)`
  refuses an empty or unknown id). `row_count()` is 0 until
  then, 5 once open; the panel height follows
  (0 m / 0.5 m). The default panel is 0.5 m high so it is
  valid at construction (`valid_ui_panel` rejects a
  zero-height panel); `refresh()` zeroes the height while
  no subject is open, and the panel is hidden until opened,
  so that geometry is never hit-tested or drawn.
- `row_at()` uses the family's `+1e-9` epsilon (a click
  exactly on a boundary belongs to the row below it).

## Leaving while open

The name row keeps the name the panel opened with, so if
the avatar leaves while the panel is open the row reads
`Name: Ada (left)` and the distance / speaking rows read
`—` instead of inventing a position for someone who is
gone. The mute row still works after a leave — the
roster's mute set survives leaves, and pre-muting an absent
id sticks (the M4 rule) — so the wearer can mute someone
who just walked out of range. `summary_line()` reads
`Ada (left)` in that case, and `details: none` with no
subject open.

## Events

One event per call that did something, in order:
`kOpened` (open / open_from_friends_event), `kMuted` /
`kUnmuted` (the mute toggle), `kClosed` (the Close row /
`close()`). Each carries the agent id and display name, so
the app can toast `Muted Ada` without re-reading the
roster. `open_from_friends_event()` refuses anything that
is not a kFaced event — a kClosed event has no subject, and
opening for it would invent one.

## Verification

Harness 3975 checks / 0 failures (172 new) — CMake build
clean, ctest passed, 3 sequential direct reruns clean,
console entry still prints the honest no-runtime /
not-linked lines. Coverage includes: default geometry + event / row-kind names,
invalid panels refusing every call, the no-subject state,
open / re-open / close, all five row labels, `row_at()`
boundaries (including the 0.8 epsilon case), read-only
click refusals, the mute / unmute toggle with the roster's
speaking state following it, live distance updates as the
avatar moves, the leave-while-open degradation (labels,
summary, mute still working), the friends-panel wiring
(kFaced opens, kClosed and a stale faced event refuse),
and the UiPointer end-to-end (aim at the Mute row, press,
release, the roster is muted).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. The mute is LOCAL
only — the grid-synced mute list waits on the `lp_*`
presence surface in linkpoint-base (follow-up, not a
blocker); the Filament leg drawing the panel is
Windows-gated.

## Next workable step

M9.3 mute / block panel, or the M2 Filament seam once the
Windows leg moves. Voice transport (M5.6) stays a
base/core question. Filament seam + grid content remain
Windows-gated.
