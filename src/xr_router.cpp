// xr_router.cpp — M11 squeeze+trigger input routing.
//
// See xr_router.h. The one decision per gesture, by the aim
// target latched at the squeeze press.

#include "linkpoint_oculus/xr_router.h"

namespace lpoculus {

const char* router_target_name(RouterTarget target) {
    switch (target) {
        case RouterTarget::kEmpty: return "empty";
        case RouterTarget::kObject: return "object";
        case RouterTarget::kUiPanel: return "ui_panel";
        default: return "";
    }
}

const char* route_decision_name(RouteDecision decision) {
    switch (decision) {
        case RouteDecision::kNone: return "none";
        case RouteDecision::kTeleport: return "teleport";
        case RouteDecision::kObjectMenu: return "object_menu";
        case RouteDecision::kUiClick: return "ui_click";
        default: return "";
    }
}

RouteDecision SqueezeTriggerRouter::update(bool squeeze_held,
                                           bool trigger_down,
                                           RouterTarget target) {
    const int32_t raw = static_cast<int32_t>(target);
    if (raw < static_cast<int32_t>(RouterTarget::kEmpty) ||
        raw > static_cast<int32_t>(RouterTarget::kUiPanel)) {
        last_error_ = "invalid router target";
        return RouteDecision::kNone;
    }

    if (!have_state_) {
        // First frame: establish the state, no edges, no
        // decision — there is no previous frame to edge against.
        have_state_ = true;
        squeeze_down_ = squeeze_held;
        trigger_down_ = trigger_down;
        if (squeeze_held) {
            armed_ = true;
            latched_target_ = target;
        }
        return RouteDecision::kNone;
    }

    const bool squeeze_pressed = squeeze_held && !squeeze_down_;
    const bool squeeze_released = !squeeze_held && squeeze_down_;
    const bool trigger_pressed = trigger_down && !trigger_down_;

    // Squeeze first: a press latches the target, a release
    // disarms. A same-frame release wins over the trigger
    // press below, so a gesture released as it fires fires
    // nothing.
    if (squeeze_pressed) {
        armed_ = true;
        latched_target_ = target;
    } else if (squeeze_released) {
        armed_ = false;
        latched_target_ = RouterTarget::kEmpty;
    }

    RouteDecision decision = RouteDecision::kNone;
    if (trigger_pressed && armed_) {
        switch (latched_target_) {
            case RouterTarget::kObject:
                decision = RouteDecision::kObjectMenu;
                break;
            case RouterTarget::kUiPanel:
                decision = RouteDecision::kUiClick;
                break;
            case RouterTarget::kEmpty:
            default:
                decision = RouteDecision::kTeleport;
                break;
        }
    }

    squeeze_down_ = squeeze_held;
    trigger_down_ = trigger_down;
    return decision;
}

RouteDecision SqueezeTriggerRouter::update_no_ray(bool squeeze_held,
                                                  bool trigger_down) {
    // No aim ray, no target, no gesture: the latch is cleared
    // and nothing is decided. The edge memory is still updated
    // so a press that started untracked does not appear as a
    // fresh edge when tracking returns.
    have_state_ = true;
    armed_ = false;
    latched_target_ = RouterTarget::kEmpty;
    squeeze_down_ = squeeze_held;
    trigger_down_ = trigger_down;
    return RouteDecision::kNone;
}

}  // namespace lpoculus
