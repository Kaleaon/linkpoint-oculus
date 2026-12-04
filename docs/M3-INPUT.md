# M3 Touch input seam — controller action/pose state machine (Dec 3, 2026)

The first M3 chunk: the Touch controller input logic the shell must
get right before any headset exists. `include/linkpoint_oculus/xr_input.h`
+ `src/xr_input.cpp`, harness 469 checks / 0 failures (379 pre-existing
+ 90 new).

## What landed

- **Per-hand controller state** (`ControllerState`): pose (position +
  orientation + OpenXR space-location validity/tracking flags),
  thumbstick axes (-1..1), trigger + squeeze analog values (0..1),
  Touch button bits. Validation refuses NaN / out-of-range values,
  a button bit for the wrong hand (A/B are right-only, X/Y
  left-only), and a tracked-without-valid pose — OpenXR guarantees
  valid when tracked, so a tracked-but-invalid pose is a bug, not
  data.
- **Radial deadzone** (`apply_deadzone`): magnitude below the
  deadzone (default 0.15) reads as (0, 0); above it the magnitude
  rescales to `(mag - deadzone) / (1 - deadzone)` so full deflection
  still reads as 1, direction preserved. Deadzone must be in
  [0, 0.9).
- **Laser-pointer aim ray** (`aim_ray`): origin = controller
  position, direction = orientation applied to +X, following the
  xr_math seam (identity looks along +X, up +Z). A pose whose
  position or orientation is not valid gives no ray — never guessed.
- **Button edges**: `InputSession` computes pressed / released per
  button, per hand, against the previous finished frame. The first
  frame has no edges (no previous frame to edge against).
- **Locomotion intent** (`LocomotionIntent`, computed at end_frame
  from the finished frame):
  - Left thumbstick moves: forward = +Y, strafe = +X, after the
    deadzone.
  - Right thumbstick X snap-turns in fixed steps (default 45°,
    threshold 0.7): a fresh crossing past the threshold turns one
    step; holding the stick does NOT repeat; the stick must return
    below the threshold (neutral) to re-arm; swinging from one side
    to the other without passing neutral does not turn.
  - Teleport: squeeze past its threshold (default 0.5) arms it on
    that hand; a trigger press edge while armed fires it. A held
    trigger does not re-fire; a loose grip never fires.
- **InputSession state machine** (mirrors the FrameLoop pattern):
  `begin_frame` (xrSyncActions) -> `update_controller` once per
  hand (xrLocateSpace + xrGetActionState* reads) -> `end_frame`
  (edges + intent computed, frame counted). Out-of-order calls,
  a double update of one hand, ending before both hands updated,
  or beginning with an invalid `InputConfig` all return false,
  change nothing, and set `last_error`. `abort_frame` drops a
  partial frame without counting it. `controller(hand)` /
  `locomotion()` return the last FINISHED frame.

## What did NOT land (Windows-gated)

- The real xr* action reads: `xrCreateActionSet` / action spaces /
  `xrSyncActions` / `xrGetActionStateFloat|Boolean` /
  `xrLocateSpace` for the controller aim/grip spaces. The SDK build
  feeds those reads through `update_controller`; nothing here calls
  OpenXR.
- Any binding of the intent to the avatar/world: the intent is
  computed and exposed; applying it (moving the avatar, rotating
  the view, teleporting) is the next M3 chunk once the intent is
  proven against the real reads.
- The mirror-window half (showing controller state / a
  reconnect prompt) — the seam is ready for it; the Win32 wiring
  is UNVERIFIED-ON-WINDOWS.

## Base seam note

The linkpoint-base `lp_xr_*` surface (as pinned in the Linux
shell's `linkpoint_base.h` / XR-SEAM-PARAMETERS.md) covers the
session controller, eye views, projection, and XR math — there is
**no controller-input / action surface in base yet**. This seam is
therefore shell-side only, fed by the SDK build's xr* calls; no
protocol was reimplemented in the shell. If base gains an
`lp_xr_*` input surface, this seam is the shell side to wire to
it — a follow-up, not a blocker.

## Verification (Linux VM, Dec 3, 2026)

- Direct `g++ -std=c++17 -Wall -Wextra`: no warnings.
- CMake build clean (fresh `build/m3input`), `ctest` passes.
- `probe_harness`: **469 checks, 0 failures** (379 pre-existing +
  90 new). Pins: validation refusals, deadzone rescale + direction,
  aim-ray direction under yaw, config edges, session ordering +
  abort, a 16-frame run covering press/hold/release edges per hand,
  move + strafe, snap-turn +45 / hold / swing-across / re-arm / -45 /
  sub-threshold, and teleport arm/fire/hold/loose-grip.
- Console entry unchanged: honest no-runtime / not-linked lines +
  `diagnostics: 0 queued report(s)`.

## Still UNVERIFIED (labelled in code + docs)

- **UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET:** the real
  xr* action reads and the Touch hardware behaviour — no MSVC /
  OpenXR SDK / Rift here. The seam proves the logic the SDK build
  must feed; it proves nothing about the runtime's action system.
