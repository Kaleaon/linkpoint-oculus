// xr_router.h — M11 squeeze+trigger input routing.
//
// The M11.1 logic half: the answer to the open wiring question
// carried in docs/M10-HELP.md. Squeeze + trigger is TWO gestures
// at once —
//   * the M3 input seam fires teleport on a trigger press edge
//     while the squeeze is past its threshold
//     (LocomotionIntent::teleport_fired), and
//   * the M5.1 picker emits kContext (the object menu — sit /
//     pay / ...) on a press made with the squeeze held.
// Left to themselves both fire on the same squeeze + trigger
// while the wearer aims at an object: the avatar would teleport
// AND the object menu would open. The app must make one
// decision per gesture, by aim target, and this router is that
// decision:
//   * the aim ray hits a pickable object -> kObjectMenu;
//   * the aim ray hits a UI panel -> kUiClick (the panel's own
//     click path; the router only names it, UiPointer still
//     owns the click);
//   * the aim ray hits nothing -> kTeleport.
// The target is LATCHED at the squeeze press: the gesture starts
// when the squeeze starts, so swinging the aim off the object
// between squeeze and trigger does not change what the gesture
// means. A squeeze released before the trigger disarms with no
// decision, and a trigger press with no squeeze held is kNone —
// the plain trigger click belongs to UiPointer, not to this
// router. The router is per hand: the app owns one per
// controller, the same way it owns one ObjectPicker and one
// UiPointer per hand; two routers never share state.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: the router only reads the squeeze / trigger
// states and the aim target the app already computed from the
// picker and the panels, and the teleport / menu / click it
// names are executed by the subsystems that already own them.
// The Filament / Win32 leg feeding the real aim ray and the
// real action reads is Windows-gated, and the sit / pay
// execution behind the object menu waits on the lp_*
// object-action surface in linkpoint-base. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves the real action reads.
#pragma once

#include <cstdint>
#include <string>

namespace lpoculus {

// --- What the aim ray is on -------------------------------------------
// kEmpty: the ray hits nothing (open space / ground). kObject:
// the ray hits a pickable world object (the M5.1 picker's hover).
// kUiPanel: the ray hits a UI panel (the M3 UiPointer's hover).
// The app computes the target from the picker + the panels it
// already owns; the router never raycasts anything itself.
enum class RouterTarget : int32_t {
    kEmpty = 0,
    kObject = 1,
    kUiPanel = 2,
};

// --- The one decision per squeeze+trigger gesture ---------------------
// kNone: no gesture fires this frame. kTeleport: the M3 teleport
// fires (the rig moves to the aim-ray ground target). kObjectMenu:
// the M5.1 object menu opens for the hovered object. kUiClick:
// the trigger click goes to the hovered panel (UiPointer's
// path). Exactly one decision is ever returned per frame.
enum class RouteDecision : int32_t {
    kNone = 0,
    kTeleport = 1,
    kObjectMenu = 2,
    kUiClick = 3,
};

const char* router_target_name(RouterTarget target);
const char* route_decision_name(RouteDecision decision);

// --- Per-hand squeeze+trigger router ------------------------------------
// Owns the squeeze latch + trigger edge memory for one hand.
// update() is called once per frame with the squeeze / trigger
// states and the aim target; update_no_ray() is called instead
// when the controller is untracked (no aim ray, so no target
// can be known). Both return this frame's decision.
// The first update establishes the squeeze / trigger state
// without emitting edges — there is no previous frame to edge
// against — mirroring the input seam, the picker, and UiPointer.
// A refused call leaves the state untouched and sets
// last_error; queries never set an error.
class SqueezeTriggerRouter {
public:
    SqueezeTriggerRouter() = default;

    // One frame with an aim target. Refuses a target that is
    // not kEmpty / kObject / kUiPanel. Within a frame the
    // squeeze state is applied before the trigger edge is read,
    // so a squeeze released on the same frame as a trigger press
    // disarms first and the press decides nothing.
    RouteDecision update(bool squeeze_held, bool trigger_down,
                         RouterTarget target);
    // One frame with no aim ray (untracked controller): the
    // latch is cleared — a gesture that started blind never
    // fires — the squeeze / trigger edge memory is kept so no
    // phantom edge appears when tracking returns, and the
    // decision is always kNone. A squeeze still held when
    // tracking returns does not re-arm: the wearer re-squeezes
    // to start a fresh gesture.
    RouteDecision update_no_ray(bool squeeze_held, bool trigger_down);

    bool armed() const { return armed_; }
    RouterTarget latched_target() const { return latched_target_; }
    const std::string& last_error() const { return last_error_; }

private:
    bool squeeze_down_ = false;
    bool trigger_down_ = false;
    bool have_state_ = false;  // first update establishes state silently
    bool armed_ = false;       // a squeeze is held with a latched target
    RouterTarget latched_target_ = RouterTarget::kEmpty;
    mutable std::string last_error_;
};

}  // namespace lpoculus
