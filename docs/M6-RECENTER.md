# M6.3 recenter / play-space calibration (Dec 4, 2026)

The M6.3 logic half: the play-space calibration a user
triggers when the headset's forward no longer matches the
world's forward, or the tracked floor no longer matches the
rig's ground plane — `PlaySpaceCalibration`
(`include/linkpoint_oculus/xr_recenter.h` +
`src/xr_recenter.cpp`).

## What it holds

- **Yaw offset** — `normalise(headset_yaw - rig_yaw)` at the
  moment of the press, in [0, 360). The rig's effective yaw
  becomes rig yaw + the offset, so the rig's forward becomes
  the headset's forward at the press; as the user turns their
  head afterwards the frame loop adds the relative head
  rotation on top. A 720-degree headset yaw is the same
  facing as 0; a -45-degree facing records 315.
- **Floor offset** — the tracked eye height above the floor
  minus the configured eye height, clamped to [-1, +1] m.
  The rig's effective eye height becomes eye height + the
  offset — i.e. the real tracked eye height — so a user who
  recenters while sitting, crouching, or standing on a step
  does not float above or sink below the floor. A difference
  beyond a metre means the user recentred while lying down,
  on a ladder, or with bad tracking, so the offset clamps
  instead of sinking the avatar under the floor; the clamp is
  reported via `floor_offset_clamped()`. Exactly +/-1.0 m is
  not clamped.
- **Identity before any recenter** — uncalibrated, the
  effective yaw is the rig yaw (still normalised) and the
  effective eye height is the configured one; both offsets
  read 0 and the count reads 0.
- **Refusals leave the calibration untouched** — non-finite
  yaws, a headset height outside [0.2, 3.0] m, or an eye
  height outside [0.5, 2.5] m are refused with `last_error`
  set: the offsets, the calibrated flag, and the count do not
  move, and no event is emitted. A headset height outside
  that range is not a user standing or sitting on a floor —
  it is a tracking failure, a headset on a desk, or a unit
  error.
- **A second recenter overwrites the first** — the offsets
  are the latest press, not an accumulation; the count
  increments and the clamped flag follows the latest press.
- **Events** — every successful recenter emits two
  `kRecentered` events in order, "yaw_offset_deg" then
  "floor_offset_m", carrying the post-clamp values the rig
  will apply. `reset()` clears the calibration (offsets to 0,
  calibrated false, count to 0) and emits one `kReset`.
- **Rig composition** — the calibration is checked against
  the real `AvatarRig`: after a recenter the rig's effective
  yaw is the headset's yaw at the press, and the effective
  eye height is the tracked height.

## What it is not

- No OpenXR calls: the real headset pose comes from
  `xrLocateSpace`, which is Windows-gated — the frame loop
  passes the tracked yaw and height in when it has them.
  Which button or gesture triggers a recenter (a mirror
  button, a long-press on a Touch controller) is not decided
  here.
- No rendering, no grid traffic — the calibration is pure
  shell pose state, so no `lp_*` surface is involved and the
  shell invents no protocol.
- The calibration is not persisted: it is a per-session
  alignment between the user's body and the play space, and
  a new session starts uncalibrated. Persisting it across
  sessions would be wrong — the user will not be standing
  in the same spot next time.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real user.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1322 checks / 0 failures (65 new) direct,
1357 checks / 0 failures via CMake + ctest (login-controller
tests included), 6 sequential reruns + 4 parallel runs all
green, no leftover temp dirs.
