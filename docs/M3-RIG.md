# M3 avatar rig — applying locomotion intent to the avatar (Dec 3, 2026)

The second M3 chunk, and the logic half of it: the shell-side pose
state the locomotion intent (`LocomotionIntent`, xr_input.h) drives.
`include/linkpoint_oculus/xr_rig.h` + `src/xr_rig.cpp`, harness 522
checks / 0 failures (469 pre-existing + 53 new).

## What landed

- **AvatarRig** (feet position + heading): `reset(feet, yaw)` puts
  the avatar down anywhere, yaw normalised to [0, 360). Yaw 0 faces
  +X; positive yaw turns toward +Y, which the xr_math seam defines
  as right — so a +45 snap turn is a turn to the right.
- **apply_intent(intent, dt, teleport_target)** — one frame, in
  order:
  - *Smooth move:* left-stick forward/strafe rotated by the yaw
    (forward = (cos yaw, sin yaw, 0), right = (-sin yaw, cos yaw,
    0)), scaled by the walk speed (default 3 m/s) and the frame dt.
    dt is clamped to `max_dt_s` (default 0.25 s) so a stalled frame
    can never jump the avatar across the region. The move never
    changes z — the feet stay on the ground plane.
  - *Snap turn:* yaw += the intent's `snap_turn_degrees` (the
    intent already carries the signed total, steps * config
    degrees, per xr_input.h), normalised to [0, 360).
  - *Teleport:* only when the intent fired — the feet move to the
    supplied target with z forced to the ground plane. The move and
    the snap still apply on that frame; only the position is
    overridden.
- **teleport_target_from_ray(origin, direction)**: the aim ray's
  intersection with the ground plane z = `ground_z_m`. Refuses a
  ray parallel to the ground, pointing up, or starting below the
  ground (no target exists); the direction need not be unit length.
- **head_pose()**: position = feet + eye height (default 1.6 m),
  orientation = yaw as a quaternion about +Z — the pose the frame
  loop feeds to the per-eye views, so the stereo views follow the
  avatar instead of a fixed origin. `ground_forward()` /
  `ground_right()` expose the yaw basis. `frames_applied()` counts
  successful frames.
- **Refusals are fail-closed, in the seam's style:** a non-finite
  intent, a snap step outside {-1, 0, +1}, dt <= 0 / non-finite,
  a fired teleport with no (or a non-finite) target, a bad config,
  or a bad reset all return false, leave the rig untouched, and set
  `last_error`. Refused frames are not counted.

## What did NOT land

- **Sending the movement to the grid.** Per ARCHITECTURE.md,
  avatar movement goes through the core's agent-update path, and
  no such path exists in linkpoint-base yet — the rig is the
  shell-side pose that path will carry when it lands (follow-up,
  not a blocker). The shell invents no movement protocol; until
  then the rig moves the local view only.
- **The comfort vignette** (ARCHITECTURE.md: left-stick smooth
  move gets one) — the rig moves; the vignette is a render-side
  follow-up once the Filament leg exists.
- **Laser-pointer UI interaction** on the aim ray — the next M3
  chunk after this one.
- The real xr* action reads feeding the intent — still
  Windows-gated; the intent this rig consumes is the harness-proven
  one from M3-INPUT.md.

## Base seam note

No change: the `lp_xr_*` surface in linkpoint-base still has no
controller-input / action surface and no agent-update movement
path. Both are base follow-ups; neither blocks this shell-side
logic.

## Verification (Linux VM, Dec 3, 2026)

- Direct `g++ -std=c++17 -Wall -Wextra` on `src/xr_rig.cpp`: no
  warnings. CMake build clean (fresh `build/m3rig-fresh`), `ctest`
  passes.
- `probe_harness`: **522 checks, 0 failures** (469 pre-existing +
  53 new), 6 sequential + 4 parallel runs clean. Pins: config
  edges, reset + yaw normalisation, move forward/strafe at yaw 0
  and yaw 90, diagonal, half-stick, dt clamp, every refusal
  leaving the pose untouched, snap +45 / -45 / wrap 350+45=35 /
  zero-degree, teleport ray straight-down / angled / up / parallel
  / below-ground / NULL / non-finite, teleport apply + z-forcing +
  snap-on-teleport-frame + unfired-target ignored, head pose
  (yaw 90 quat) and the `eye_view` integration (left eye half an
  IPD to the left of the head).
- Two own mistakes caught by the harness before landing: the move
  tests used 1–2 s steps against the 0.25 s dt clamp (test config
  now raises `max_dt_s` for those cases, the clamp itself tested
  separately), and the snap-back test reused a -45° intent after
  setting steps to -1 without flipping the signed degrees (the
  intent carries the signed total — the seam's rule, now pinned in
  a comment).
- Console entry unchanged: honest no-runtime / not-linked lines +
  `diagnostics: 0 queued report(s)`.

## Still UNVERIFIED (labelled in code + docs)

- **UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET:** the real
  xr* action reads feeding the intent, and Touch hardware
  behaviour — no MSVC / OpenXR SDK / Rift here. The rig proves
  the pose math the SDK build must drive; it proves nothing about
  the runtime.
- **UNVERIFIED-AGAINST-REAL-DLL:** no grid movement is sent yet;
  the core agent-update path does not exist.
