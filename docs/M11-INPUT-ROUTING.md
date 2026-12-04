# M11.1 input routing — squeeze+trigger by aim target (Dec 4, 2026)

The answer to the open wiring question carried in
docs/M10-HELP.md: squeeze + trigger is both the M3 teleport
gesture and the M5.1 object-menu gesture, and the app
routing must decide by aim target. `SqueezeTriggerRouter`
(`include/linkpoint_oculus/xr_router.h` +
`src/xr_router.cpp`) is that decision, as pure logic: one
decision per gesture, no OpenXR calls, no rendering, no
grid traffic.

## The conflict

- The M3 input seam fires teleport on a trigger press edge
  while the squeeze is past its threshold
  (`LocomotionIntent::teleport_fired`).
- The M5.1 picker emits `kContext` — the object menu
  (sit / pay / ...) — on a press made with the squeeze
  held.
- Left to themselves both fire on the same squeeze +
  trigger while the wearer aims at an object: the avatar
  teleports AND the object menu opens. The wearer asked
  for one of them.

## The decision

The app computes the aim target from the picker and the
panels it already owns and feeds it to the router once per
frame, with the squeeze / trigger states:

- aim ray hits a pickable object -> `kObjectMenu`;
- aim ray hits a UI panel -> `kUiClick` (the router only
  names it; `UiPointer` still owns the click);
- aim ray hits nothing -> `kTeleport`.

The target is **latched at the squeeze press**: the
gesture starts when the squeeze starts, so swinging the
aim off the object between squeeze and trigger does not
change what the gesture means. A squeeze released before
the trigger disarms with no decision. A trigger press with
no squeeze held is `kNone` — the plain trigger click
belongs to `UiPointer`, not to this router. Within a
frame the squeeze state is applied before the trigger edge
is read, so a squeeze released on the same frame as a
trigger press disarms first and the press decides nothing.

The router is per hand: the app owns one per controller,
the same way it owns one `ObjectPicker` and one
`UiPointer` per hand. Two routers never share state.

## Untracked controllers

`update_no_ray()` is the honest path when the controller
is untracked: the latch is cleared — a gesture that
started blind never fires — the squeeze / trigger edge
memory is kept so no phantom edge appears when tracking
returns, and the decision is always `kNone`. A squeeze
still held when tracking returns does not re-arm: the
wearer re-squeezes to start a fresh gesture.

## What the router does not do

- It never raycasts: the app supplies the target from the
  picker hover and the panel hover it already computed.
- It never teleports, opens a menu, or clicks a panel: the
  teleport is the M3 rig's, the menu is the M5.1 picker's
  `kContext` / M8.7 menu's, the click is `UiPointer`'s.
  The router only names which one fires.
- It never holds the trigger state past one frame: after a
  decision the router stays armed while the squeeze is
  held, so a second trigger press edge fires again with
  the same latched target — the same way the input seam's
  `teleport_fired` fires on each edge while armed, and
  the picker's `kContext` fires per press.
- The first update establishes the squeeze / trigger state
  without emitting edges — there is no previous frame to
  edge against — mirroring the input seam, the picker, and
  `UiPointer`. A squeeze already held on the first frame
  arms with that frame's target, the way the input seam's
  `teleport_armed` is true while the squeeze is past its
  threshold.

## Verification

Harness checks (in `tools/probe_harness.cpp`, M11.1
section): names; first update silent; squeeze latches
the target and the trigger fires the latched decision
(object -> menu, panel -> click, empty -> teleport); a
target change between squeeze and trigger does not
change the decision; squeeze release before trigger
disarms; trigger without squeeze decides nothing;
trigger release decides nothing; a second trigger press
while the squeeze is still held fires again; same-frame
squeeze release wins over the trigger press; invalid
targets refused with the state untouched; `update_no_ray`
disarms, decides nothing, and a squeeze held through the
untracked period does not re-arm; two router instances
are independent. 5690 checks / 0 failures (73 new), all
passing on the first run.

## Gating

The Filament / Win32 leg feeding the real aim ray and the
real `xr*` action reads is Windows-gated. The sit / pay
execution behind the object-menu decision waits on the
`lp_*` object-action surface in linkpoint-base (a
follow-up, not a blocker). UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET.
