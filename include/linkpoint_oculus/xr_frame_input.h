// xr_frame_input.h — M12 per-frame input routing.
//
// The M12.2 logic half: one tick joining the M3 input seam, the
// M11.1 router, the M3 laser-pointer UI, the M5.1 picker, and the
// M3 rig — so the app never re-decides a gesture in two places.
// Each frame the controller state becomes one router decision per
// hand (object menu / UI click / teleport), and the decision is
// executed by the subsystem that already owns it:
//   * kTeleport -> the rig moves to the aim ray's ground target;
//   * kObjectMenu -> the M8.7 context menu opens for the hovered
//     object;
//   * kUiClick -> the UiPointer's click path (the pointer already
//     recorded the press on the hovered panel; the click itself
//     completes on the release frame and the panel consumes it
//     directly — this tick only names it, it never synthesises
//     a second click).
// The tick runs once per finished InputSession frame, after
// end_frame, next to VrApp::tick — the frame loop drives both.
//   * The aim target comes from the nearest hover: the picker's
//     object vs the pointer's panel, by distance along the ray.
//     A tie goes to the panel — the panel is drawn in front of
//     the world, so it occludes the object behind it.
//   * The seam's raw LocomotionIntent.teleport_fired is NOT
//     trusted: it fires on any squeeze + trigger, including one
//     the router redirected to a menu or a click. The rig only
//     teleports when a router decided kTeleport — the router is
//     the single decider, and the intent's move / snap always
//     apply with teleport_fired masked to the router's decision.
//     A hand with no router wired can never teleport: without
//     a target the app cannot know what the gesture meant, so
//     its fire is dropped rather than guessed at.
//   * One teleport per frame: two hands deciding kTeleport on
//     the same frame move the rig once (left first); the second
//     decision is recorded as kSkipped. A kTeleport whose ray
//     has no ground target (parallel to the ground, or pointing
//     up) is likewise skipped — the move / snap on that frame
//     still apply.
//   * The plain trigger click belongs to UiPointer / the
//     picker, not to this tick: a trigger press with no squeeze
//     held routes nothing and emits no event here. The pointer's
//     click and the picker's click / context events stay in
//     their own event lists; the frame loop feeds the pointer
//     events to the panels and never feeds a picker kContext to
//     the menu — the menu opens exactly once per gesture, from
//     the router decision.
// The input session and the rig are required (a null either
// one makes an invalid input — every mutating call refuses);
// the per-hand routers / pointers / pickers and the context
// menu are optional (each unwired part is simply skipped: no
// router for a hand means no decision from that hand, no
// pointer means no panel hover, no picker means no object
// hover, no menu means a menu decision is recorded as
// skipped). The input never owns a subsystem and never
// outlives them — the caller keeps them alive for the input's
// lifetime.
// The clock is the codebase's double now_s (monotonic caller
// clock, seconds): route_frame refuses a non-finite or
// negative time, a time earlier than the latest time already
// seen, a bad dt (non-finite or <= 0), a call with no
// finished frame (the session is mid-frame, or no frame has
// finished yet), or a second call for a frame already routed
// (routing the same frame twice would move the rig twice) —
// each leaves the state untouched and sets last_error, except
// the rig-refusal case below. A refused call emits no events;
// a successful call clears events() first and then pushes
// that call's events, so events() always reads as "what this
// call did".
// The one partial case: the rig apply runs after the
// per-hand state machines have advanced for the frame, and a
// rig refusal after the input's own validation is only
// reachable when something outside the input drove the rig
// into a state the validated intent cannot satisfy. In that
// case route_frame returns false with last_error set, the
// per-hand machines stay advanced (they are driven by the
// finished frame, not by the rig), the menu may already be
// open, and the frame is NOT marked routed — the caller
// retries with the next frame. In practice the branch is
// defensive: the input's own calls can never produce it.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid except through the subsystems it drives
// (the rig's local pose, the menu's open state). All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset, and
// UNVERIFIED-AGAINST-REAL-DLL until proven against live grid
// data.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_context_menu.h"
#include "linkpoint_oculus/xr_input.h"
#include "linkpoint_oculus/xr_pick.h"
#include "linkpoint_oculus/xr_rig.h"
#include "linkpoint_oculus/xr_router.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- One hand's routing wiring ----------------------------------------
// The three per-hand state machines the tick drives. Any of
// them may be null (unwired): a hand with no router makes no
// decision, a hand with no pointer never hovers a panel, a
// hand with no picker never hovers an object.
struct FrameInputHand {
    SqueezeTriggerRouter* router = nullptr;
    UiPointer* pointer = nullptr;
    ObjectPicker* picker = nullptr;
};

// --- Frame input events -----------------------------------------------
// One event per router decision this call executed (or tried
// to), in hand order (left, then right). kTeleport carries
// the ground target the rig moved to; kObjectMenu carries
// the object the menu opened for; kUiClick carries the panel
// the pointer's press landed on (u / v at the press); kSkipped
// carries, in `decision`, the router decision that could not
// be executed — a second kTeleport in the same frame, a
// kTeleport with no ground target, or a kObjectMenu with no
// menu wired.
enum class FrameInputEventKind : int {
    kTeleport = 0,
    kObjectMenu = 1,
    kUiClick = 2,
    kSkipped = 3,
};

struct FrameInputEvent {
    FrameInputEventKind kind = FrameInputEventKind::kTeleport;
    int hand = -1;
    RouteDecision decision = RouteDecision::kNone;  // kSkipped only
    std::string object_id;                          // kObjectMenu
    int panel_id = -1;                              // kUiClick
    double u = 0.0;                                 // kUiClick
    double v = 0.0;                                 // kUiClick
    double target[3] = {0.0, 0.0, 0.0};             // kTeleport
};

// --- Per-frame input routing ------------------------------------------
// Owns the join between the finished InputSession frame and
// the rig / menu, over the per-hand routers, pointers, and
// pickers the caller hands it. The input session and the rig
// are required; the per-hand wiring and the context menu are
// optional (null means unwired).
class FrameInput {
public:
    FrameInput(InputSession* session, AvatarRig* rig,
               const FrameInputHand& left = FrameInputHand(),
               const FrameInputHand& right = FrameInputHand(),
               ObjectContextMenu* context_menu = nullptr)
        : session_(session),
          rig_(rig),
          context_menu_(context_menu),
          valid_(session != nullptr && rig != nullptr) {
        hands_[kLeftHand] = left;
        hands_[kRightHand] = right;
    }

    // True when the input was built on a live session and
    // rig. False inputs refuse every mutating call.
    bool is_valid() const { return valid_; }

    // Route one finished frame at now_s with frame delta dt_s:
    // drive each hand's picker + pointer + router from the
    // finished controller state, execute each router decision
    // through the subsystem that owns it, and apply the
    // session's locomotion intent to the rig with the
    // teleport masked to the router's decision. Refuses on an
    // invalid input, a bad / backwards clock, a bad dt, no
    // finished frame, or a frame already routed — the
    // subsystems untouched, last_error set, no events. See
    // the header comment for the one partial case (a rig
    // refusal after the per-hand machines advanced). On
    // success emits one event per decision (kTeleport /
    // kObjectMenu / kUiClick / kSkipped), in hand order.
    bool route_frame(double now_s, double dt_s);

    // The subsystems this input drives (non-owning; null
    // where unwired).
    InputSession* session() const { return session_; }
    AvatarRig* rig() const { return rig_; }
    ObjectContextMenu* context_menu() const { return context_menu_; }
    SqueezeTriggerRouter* router(int hand) const {
        return (hand == kLeftHand || hand == kRightHand)
                   ? hands_[hand].router
                   : nullptr;
    }
    UiPointer* pointer(int hand) const {
        return (hand == kLeftHand || hand == kRightHand)
                   ? hands_[hand].pointer
                   : nullptr;
    }
    ObjectPicker* picker(int hand) const {
        return (hand == kLeftHand || hand == kRightHand)
                   ? hands_[hand].picker
                   : nullptr;
    }

    // The latest session time any mutating call has seen;
    // the backwards-clock floor for the next call (-1
    // before any call).
    double last_seen_s() const { return last_now_s_; }

    // The input session frame index the last successful
    // route consumed (0 before any route).
    uint64_t last_routed_frame() const { return last_routed_frame_; }

    // This call's events, in order — what route_frame did.
    // A refused call leaves this empty.
    const std::vector<FrameInputEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(FrameInputEventKind kind);

private:
    // Validates now_s against the input clock: finite, >= 0,
    // and not earlier than the last time seen. Sets
    // last_error and returns false on refusal.
    bool valid_now(double now_s) const;

    InputSession* session_ = nullptr;
    AvatarRig* rig_ = nullptr;
    FrameInputHand hands_[2]{};
    ObjectContextMenu* context_menu_ = nullptr;
    bool valid_ = false;
    double last_now_s_ = -1.0;
    uint64_t last_routed_frame_ = 0;
    std::vector<FrameInputEvent> events_;
    mutable std::string last_error_;
};

}  // namespace lpoculus
