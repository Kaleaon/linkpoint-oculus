// xr_frame_input.cpp — M12 per-frame input routing (M12.2).
#include "linkpoint_oculus/xr_frame_input.h"

#include <cmath>

namespace lpoculus {

bool FrameInput::valid_now(double now_s) const {
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "FrameInput: invalid time";
        return false;
    }
    if (last_now_s_ >= 0.0 && now_s < last_now_s_) {
        last_error_ = "FrameInput: backwards clock";
        return false;
    }
    return true;
}

bool FrameInput::route_frame(double now_s, double dt_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "FrameInput: invalid input (null session or rig)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!std::isfinite(dt_s) || dt_s <= 0.0) {
        last_error_ = "FrameInput: invalid dt";
        return false;
    }
    if (session_->state() != InputState::kIdle ||
        session_->frame_index() == 0) {
        last_error_ = "FrameInput: no finished frame";
        return false;
    }
    if (session_->frame_index() == last_routed_frame_) {
        last_error_ = "FrameInput: frame already routed";
        return false;
    }

    // The intent is the finished frame's, read once. Its
    // teleport_fired is deliberately overwritten below: the
    // seam fires on any squeeze + trigger, including one the
    // router redirected to a menu or a click — the router is
    // the single decider, so the rig only teleports on a
    // router kTeleport.
    LocomotionIntent intent = session_->locomotion();
    const double squeeze_threshold =
        session_->config().teleport_squeeze_threshold;

    // Staged events: published only once the rig apply has
    // succeeded, so a refused call leaves events() empty
    // like every other refused call in this codebase.
    std::vector<FrameInputEvent> staged;
    bool teleport_pending = false;
    int teleport_hand = -1;
    double teleport_target[3] = {0.0, 0.0, 0.0};

    for (int hand = 0; hand < 2; ++hand) {
        FrameInputHand& wiring = hands_[hand];
        const FinishedControllerState& finished =
            session_->controller(hand);
        const ControllerState& raw = finished.raw;
        const bool trigger_down =
            (raw.buttons_down & kButtonTrigger) != 0;
        const bool squeeze_held =
            raw.squeeze >= squeeze_threshold;

        double origin[3] = {0.0, 0.0, 0.0};
        double direction[3] = {0.0, 0.0, 0.0};
        const bool have_ray = aim_ray(raw.pose, origin, direction);

        if (have_ray) {
            if (wiring.picker != nullptr) {
                (void)wiring.picker->update(origin, direction,
                                            trigger_down, squeeze_held);
            }
            if (wiring.pointer != nullptr) {
                (void)wiring.pointer->update(origin, direction,
                                             trigger_down);
            }
        } else {
            // Untracked controller: no aim ray, no target, no
            // gesture — the picker / pointer / router take
            // their no-ray paths, which clear the hover and
            // the router latch without inventing anything.
            if (wiring.picker != nullptr) {
                (void)wiring.picker->update_no_ray(trigger_down,
                                                   squeeze_held);
            }
            if (wiring.pointer != nullptr) {
                (void)wiring.pointer->update_no_ray(trigger_down);
            }
            if (wiring.router != nullptr) {
                (void)wiring.router->update_no_ray(squeeze_held,
                                                   trigger_down);
            }
        }

        // The aim target: the nearest hover, picker object vs
        // pointer panel by distance along the ray. A tie goes
        // to the panel — it is drawn in front of the world,
        // so it occludes the object behind it.
        RouterTarget target = RouterTarget::kEmpty;
        bool have_object = false;
        bool have_panel = false;
        double object_distance = 0.0;
        double panel_distance = 0.0;
        if (have_ray && wiring.picker != nullptr &&
            !wiring.picker->hover().object_id.empty()) {
            have_object = true;
            object_distance = wiring.picker->hover().distance_m;
        }
        if (have_ray && wiring.pointer != nullptr &&
            wiring.pointer->hover().panel_id >= 0) {
            have_panel = true;
            panel_distance = wiring.pointer->hover().distance_m;
        }
        if (have_object && have_panel) {
            target = (panel_distance <= object_distance)
                         ? RouterTarget::kUiPanel
                         : RouterTarget::kObject;
        } else if (have_object) {
            target = RouterTarget::kObject;
        } else if (have_panel) {
            target = RouterTarget::kUiPanel;
        }

        RouteDecision decision = RouteDecision::kNone;
        if (have_ray && wiring.router != nullptr) {
            decision = wiring.router->update(squeeze_held, trigger_down,
                                             target);
        }

        switch (decision) {
            case RouteDecision::kNone:
                break;
            case RouteDecision::kTeleport: {
                if (teleport_pending) {
                    // One teleport per frame: the first hand
                    // (left, then right) moves the rig.
                    FrameInputEvent skipped;
                    skipped.kind = FrameInputEventKind::kSkipped;
                    skipped.hand = hand;
                    skipped.decision = RouteDecision::kTeleport;
                    staged.push_back(skipped);
                    break;
                }
                double ground[3] = {0.0, 0.0, 0.0};
                if (!rig_->teleport_target_from_ray(origin, direction,
                                                    ground)) {
                    // No ground target on this ray (parallel
                    // to the ground, or pointing up): the
                    // teleport is dropped, the move / snap on
                    // this frame still apply.
                    FrameInputEvent skipped;
                    skipped.kind = FrameInputEventKind::kSkipped;
                    skipped.hand = hand;
                    skipped.decision = RouteDecision::kTeleport;
                    staged.push_back(skipped);
                    break;
                }
                teleport_pending = true;
                teleport_hand = hand;
                teleport_target[0] = ground[0];
                teleport_target[1] = ground[1];
                teleport_target[2] = ground[2];
                FrameInputEvent event;
                event.kind = FrameInputEventKind::kTeleport;
                event.hand = hand;
                event.target[0] = ground[0];
                event.target[1] = ground[1];
                event.target[2] = ground[2];
                staged.push_back(event);
                break;
            }
            case RouteDecision::kObjectMenu: {
                const std::string object_id =
                    (wiring.picker != nullptr)
                        ? wiring.picker->hover().object_id
                        : std::string();
                if (context_menu_ == nullptr || object_id.empty() ||
                    !context_menu_->open(object_id)) {
                    FrameInputEvent skipped;
                    skipped.kind = FrameInputEventKind::kSkipped;
                    skipped.hand = hand;
                    skipped.decision = RouteDecision::kObjectMenu;
                    staged.push_back(skipped);
                    break;
                }
                FrameInputEvent event;
                event.kind = FrameInputEventKind::kObjectMenu;
                event.hand = hand;
                event.object_id = object_id;
                staged.push_back(event);
                break;
            }
            case RouteDecision::kUiClick: {
                // The click itself belongs to the pointer: it
                // recorded the press on the hovered panel this
                // frame and completes the click on the release
                // frame, where the panel consumes it directly.
                // This event only names the press, so the
                // gesture is never executed twice.
                FrameInputEvent event;
                event.kind = FrameInputEventKind::kUiClick;
                event.hand = hand;
                if (wiring.pointer != nullptr) {
                    event.panel_id = wiring.pointer->hover().panel_id;
                    event.u = wiring.pointer->hover().u;
                    event.v = wiring.pointer->hover().v;
                }
                staged.push_back(event);
                break;
            }
        }
    }

    // The rig applies the intent with the teleport masked to
    // the router's decision — never the seam's raw fire.
    intent.teleport_fired = teleport_pending;
    intent.teleport_hand = teleport_hand;
    if (!rig_->apply_intent(intent, dt_s,
                            teleport_pending ? teleport_target : nullptr)) {
        // Defensive only: after the input's own validation
        // the intent is finite, the snap step is in range,
        // dt is positive, and a fired teleport always has a
        // target. The per-hand machines stay advanced and the
        // frame is not marked routed; the caller retries
        // with the next frame.
        last_error_ = rig_->last_error();
        return false;
    }

    events_ = staged;
    last_routed_frame_ = session_->frame_index();
    last_now_s_ = now_s;
    return true;
}

const char* FrameInput::event_name(FrameInputEventKind kind) {
    switch (kind) {
        case FrameInputEventKind::kTeleport: return "teleport";
        case FrameInputEventKind::kObjectMenu: return "object-menu";
        case FrameInputEventKind::kUiClick: return "ui-click";
        case FrameInputEventKind::kSkipped: return "skipped";
    }
    return "unknown";
}

}  // namespace lpoculus
