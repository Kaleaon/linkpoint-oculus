# M6.5 boundary / guardian proximity (Dec 4, 2026)

The M6.5 logic half: the shell-side play-space boundary the
viewer watches while the user is in the headset, so it can
warn before they walk into a wall — `BoundaryGuard`
(`include/linkpoint_oculus/xr_boundary.h` +
`src/xr_boundary.cpp`).

## What it holds

- **Play-space rectangle** — the OpenXR runtime hands the
  shell the bounds rect (`xrGetReferenceSpaceBoundsRect`:
  width and depth in metres, centred on the reference-space
  origin); `set_bounds()` records it. Each side must be
  0.5–20.0 m — smaller than 0.5 m is not a room, and the
  runtime never reports a side past 20 m. A refused set
  keeps the old rectangle and the old state. A new
  `set_bounds()` resets the evaluation (unknown state, no
  head pose, count back to 0) — a new room means a new
  evaluation — and emits two `kBoundsSet` events, in order:
  `"width_m"`, then `"depth_m"`.
- **Signed distance to the nearest edge** — `update()` takes
  the head position in the play-space ground plane (metres,
  x forward / y left, relative to the rectangle's centre)
  and records the signed distance: the smaller of
  `half_width - |x|` and `half_depth - |y|`. Positive
  inside, 0 on an edge, negative outside (the distance to
  the nearest edge from outside). On a 4 x 3 m rectangle
  the centre is 1.5 m from the nearest edge, a corner is
  0.1 m from it at (1.9, 1.4), and 0.5 m past the x edge
  reads -0.5 m.
- **Three-level proximity with hysteresis** — the state is
  `kClear`, `kNear`, or `kAtEdge` (`kUnknown` before bounds
  or before the first update). The user enters `kNear`
  below 0.5 m but only leaves it past 0.65 m; they enter
  `kAtEdge` below 0.15 m and only leave it past 0.30 m, so
  a head hovering near a threshold does not flicker the
  warning. Every threshold is exclusive — a distance exactly
  on it stays in the current state (0.5 m exactly stays
  clear; the 0.5 m threshold is dyadic, so that check is
  exact in binary floating point). The first update can jump
  straight to `kAtEdge` (a head at 0.1 m does not stop at
  `kNear` on the way). A state change emits one
  `kStateChanged` event carrying the new state name and the
  distance that caused it; an update that changes nothing
  emits nothing.
- **Outside the bounds** — a user who has stepped past the
  boundary is `kAtEdge` with a negative distance, and
  coming back inside re-enters `kNear` only past the 0.30 m
  exit, not the moment they cross the line: on the edge
  itself (0.0 m) and 0.25 m inside both stay `kAtEdge`;
  0.4 m inside is `kNear` again. (0.30 m itself is not
  exactly representable in binary floating point, so the
  harness pins the exclusive exit at 0.29 m and 0.31 m
  instead.)
- **Refusals leave the state untouched** — `update()` with
  no bounds set, or with a non-finite coordinate, refuses
  (the state, the distance, and the update count do not
  move). Both set `last_error`.
- **Status line** — one line the mirror window can print:
  `"no bounds yet"` with no bounds, `"boundary unknown, no
  head pose yet"` with bounds but no update, otherwise
  `"boundary <state>, <distance> m to edge"` with the
  distance to two decimals. Examples: `"boundary clear,
  1.50 m to edge"`, `"boundary at_edge, -0.50 m to edge"`.
- **Reset** — clears the bounds, the state, the last
  distance, and the update count; the status line goes back
  to `"no bounds yet"`. Emits one `kReset`.

## What it is not

- No OpenXR calls: the boundary rectangle comes from
  `xrGetReferenceSpaceBoundsRect` and the head position
  from the frame loop, both Windows-gated — the frame loop
  passes them in when it has them.
- Geometry only, no rendering — the Filament leg drawing
  the guardian grid / warning in the headset is
  Windows-gated; the mirror window prints `status_line()`
  and `warning_active()` tells it when to show a warning.
- No grid traffic — the boundary is pure shell geometry, so
  no `lp_*` surface is involved and the shell invents no
  protocol.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real Guardian
  setup.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1622 checks / 0 failures (176 new) direct,
1622 checks / 0 failures via CMake + ctest (login-controller
tests included), 6 sequential reruns + 4 parallel runs all
green, no leftover temp dirs.
