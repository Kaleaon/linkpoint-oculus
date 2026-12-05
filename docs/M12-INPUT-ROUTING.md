# M12.2 per-frame input routing (Dec 4, 2026)

The second item of the M12 queue (docs/M12-APP.md):
`FrameInput` — one tick joining the M3 input seam, the
M11.1 router, the M3 laser-pointer UI, the M5.1 picker,
and the M3 rig, so the app never re-decides a gesture in
two places.

## What it is

- **One tick, one decision per hand.** `route_frame(now,
  dt)` runs once per finished `InputSession` frame, after
  `end_frame`, next to `VrApp::tick` — the frame loop
  drives both. Per hand it drives the picker and the
  pointer from the finished controller state, computes
  the aim target from the nearest hover (picker object
  vs pointer panel, by distance along the ray; a tie
  goes to the panel — it is drawn in front of the world,
  so it occludes the object behind it), feeds the target
  to the hand's `SqueezeTriggerRouter`, and executes the
  decision through the subsystem that already owns it:
  `kTeleport` moves the rig to the aim ray's ground
  target, `kObjectMenu` opens the M8.7 context menu for
  the hovered object, `kUiClick` names the press the
  pointer already recorded on the hovered panel (the
  click itself completes on the release frame, where the
  panel consumes it directly — this tick never
  synthesises a second click).
- **The router is the single decider.** The seam's raw
  `LocomotionIntent.teleport_fired` is NOT trusted: it
  fires on any squeeze + trigger, including one the
  router redirected to a menu or a click. The rig only
  teleports when a router decided `kTeleport` — the
  intent's move / snap always apply, with
  `teleport_fired` masked to the router's decision. A
  hand with no router wired can never teleport: without
  a target the app cannot know what the gesture meant,
  so its fire is dropped rather than guessed at.
- **One teleport per frame.** Two hands deciding
  `kTeleport` on the same frame move the rig once (left
  first); the second decision is recorded as `kSkipped`.
  A `kTeleport` whose ray has no ground target (parallel
  to the ground, or pointing up) is likewise skipped —
  the move / snap on that frame still apply. A
  `kObjectMenu` with no menu wired is skipped the same
  way.
- **The plain trigger click stays out.** A trigger press
  with no squeeze held routes nothing and emits no event
  here — it belongs to `UiPointer` / the picker. The
  pointer's click and the picker's click / context events
  stay in their own event lists; the frame loop feeds
  the pointer events to the panels and never feeds a
  picker `kContext` to the menu, so the menu opens
  exactly once per gesture, from the router decision.
- **Untracked is honest.** A hand with no valid pose
  takes the no-ray path everywhere (picker, pointer,
  router): the hover clears, the router latch clears,
  and nothing is decided. A squeeze still held when
  tracking returns does not re-arm — the wearer
  re-squeezes for a fresh gesture.
- **Guards.** `route_frame` refuses a bad / backwards
  clock, a bad dt, a call with no finished frame (the
  session is mid-frame, or no frame has finished yet),
  or a second call for a frame already routed (routing
  the same frame twice would move the rig twice). The
  input session and the rig are required; the per-hand
  routers / pointers / pickers and the context menu are
  optional, each unwired part simply skipped. One
  defensive partial case, stated in the header: the rig
  apply runs after the per-hand machines advanced, and
  a rig refusal after the input's own validation is only
  reachable from outside interference — then the call
  returns false, the machines stay advanced, the menu
  may already be open, and the frame is not marked
  routed.

## What it is not

- **Not the frame loop.** `FrameInput` does not run the
  OpenXR frame loop, acquire swapchain images, or
  render — it is the routing the loop calls once per
  finished input frame, between the loop's own steps.
  The loop leg is Windows-gated.
- **Not the app object.** `VrApp` owns the session
  lifecycle and the idle / resumer heartbeat; it does
  not own this tick, because `tick()` carries no frame
  data — the frame loop drives `FrameInput::route_frame`
  next to `VrApp::tick`. The two share the same clock
  discipline (monotonic `now_s`, refusals on backwards
  time) but keep separate floors.
- **Not a grid call.** The rig move is the shell-side
  pose only — sending it to the grid waits on the core
  agent-update path, which does not exist in
  linkpoint-base yet (follow-up, not a blocker). The
  sit / pay execution behind the object menu waits on
  the `lp_*` object-action surface (follow-up, not a
  blocker). The shell invents no movement or object
  protocol.

## Verification

Harness 6545 checks / 0 failures (191 new) — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest
1/1 passed, sequential reruns clean, console entry
still prints its honest no-runtime / not-linked lines.
The harness caught one of my own test bugs before
landing: the menu-redirect test expected the picker to
record `kContext` on the trigger frame, but the picker
only emits `kContext` on the release edge (the squeeze
held at the press decides it) — the test now drives the
release frame and checks the context there, and checks
there is none before the release. The implementation
was right.
Coverage: event / kind names; the invalid input (null
session, null rig) refusing every mutating call and
moving nothing; no finished frame / mid-frame / same
frame twice refused; clock and dt refusals leaving
the frame unrouted so a good retry works; teleport over
empty space (down ray ground target, event carries the
target, rig moves); the object-menu redirect (menu
opens once for the object, rig does NOT move even
though the seam's raw fire is true — the mask); the UI
click (event names the panel + uv, pointer press
recorded, click completes on the release frame, rig
does not move); nearest hover wins (object nearer,
panel nearer, tie goes to the panel); untracked hand
(no decision, no re-arm on return, fresh gesture
fires); plain trigger click is the pointer's / picker's
own (this tick emits nothing, picker selects); move +
snap every frame (forward 0.3 m at dt 0.1, snap 45
degrees, held stick never repeats, move follows the
new yaw); two teleports in one frame (left wins, right
skipped); level-ray teleport skipped; unwired-menu
decision skipped; unwired hand never teleports blind.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. The Win32 /
frame-loop leg calling `route_frame()` once per
finished frame is Windows-gated; the rig move and the
menu choice are UNVERIFIED-AGAINST-REAL-DLL until
proven against a real DLL and the live grid.

## Files

- `include/linkpoint_oculus/xr_frame_input.h`
- `src/xr_frame_input.cpp`
- `docs/M12-INPUT-ROUTING.md` (this file)
- `docs/M12-APP.md` (M12.2 checked)
- `docs/SCOPE.md` (M12.2 checked)
