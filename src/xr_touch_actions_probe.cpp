// xr_touch_actions_probe.cpp — see xr_touch_actions_probe.h.
//
// Pure half shared by both builds; live half only with
// LINKPOINT_OCULUS_HAVE_OPENXR (real loader, M19.2). All
// info/state structs are handed over through the local
// mirrors (the M19.11-M19.14 pattern), verified against
// the pinned 1.1.65 headers.
#include "linkpoint_oculus/xr_touch_actions_probe.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#endif

namespace lpoculus {

namespace {

TouchActionDef def(const char* name, const char* localized,
                   int32_t type, uint32_t hands,
                   std::vector<std::string> bindings) {
    TouchActionDef d;
    d.name = name;
    d.localized_name = localized;
    d.action_type = type;
    d.hand_mask = hands;
    d.bindings = std::move(bindings);
    return d;
}

std::string hand_binding(int hand, const char* component) {
    return std::string(hand == kLeftHand ? kLeftHandPath
                                         : kRightHandPath) +
           "/input/" + component;
}

std::vector<std::string> both_hands(const char* component) {
    return {hand_binding(kLeftHand, component),
            hand_binding(kRightHand, component)};
}

bool starts_with(const std::string& s, const char* prefix) {
    const size_t n = std::strlen(prefix);
    return s.size() >= n && s.compare(0, n, prefix) == 0;
}

bool ends_with(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    return s.size() >= n &&
           s.compare(s.size() - n, n, suffix) == 0;
}

}  // namespace

TouchActionPlan build_touch_action_plan() {
    TouchActionPlan plan;
    plan.action_set_name = "linkpoint_touch";
    plan.localized_action_set_name = "Linkpoint Touch";
    plan.priority = 0;
    plan.interaction_profile = kTouchInteractionProfile;
    plan.actions = {
        def("aim_pose", "Aim pose", kActionTypePoseInput,
            kHandMaskBoth, both_hands("aim/pose")),
        def("thumbstick", "Thumbstick",
            kActionTypeVector2fInput, kHandMaskBoth,
            both_hands("thumbstick")),
        def("trigger", "Trigger", kActionTypeFloatInput,
            kHandMaskBoth, both_hands("trigger/value")),
        def("squeeze", "Squeeze", kActionTypeFloatInput,
            kHandMaskBoth, both_hands("squeeze/value")),
        def("thumbstick_click", "Thumbstick click",
            kActionTypeBooleanInput, kHandMaskBoth,
            both_hands("thumbstick/click")),
        def("button_a", "A button", kActionTypeBooleanInput,
            kHandMaskRight,
            {hand_binding(kRightHand, "a/click")}),
        def("button_b", "B button", kActionTypeBooleanInput,
            kHandMaskRight,
            {hand_binding(kRightHand, "b/click")}),
        def("button_x", "X button", kActionTypeBooleanInput,
            kHandMaskLeft,
            {hand_binding(kLeftHand, "x/click")}),
        def("button_y", "Y button", kActionTypeBooleanInput,
            kHandMaskLeft,
            {hand_binding(kLeftHand, "y/click")}),
    };
    plan.blockers = validate_touch_action_plan(plan);
    return plan;
}

std::vector<std::string> validate_touch_action_plan(
    const TouchActionPlan& plan) {
    std::vector<std::string> problems;
    if (plan.action_set_name.empty() ||
        plan.action_set_name.size() >= kMaxActionSetNameSize)
        problems.push_back("action set name empty or too long");
    if (plan.localized_action_set_name.empty() ||
        plan.localized_action_set_name.size() >=
            kMaxLocalizedNameSize)
        problems.push_back(
            "localized action set name empty or too long");
    if (plan.interaction_profile != kTouchInteractionProfile)
        problems.push_back(
            "interaction profile is not the Touch profile: " +
            plan.interaction_profile);
    if (plan.actions.empty())
        problems.push_back("plan has no actions");

    std::vector<std::string> seen_names;
    std::vector<std::string> seen_bindings;
    for (const TouchActionDef& a : plan.actions) {
        const std::string tag =
            "action '" + a.name + "': ";
        if (a.name.empty() ||
            a.name.size() >= kMaxActionNameSize)
            problems.push_back(tag + "name empty or too long");
        if (a.localized_name.empty() ||
            a.localized_name.size() >= kMaxLocalizedNameSize)
            problems.push_back(
                tag + "localized name empty or too long");
        if (std::find(seen_names.begin(), seen_names.end(),
                      a.name) != seen_names.end())
            problems.push_back(tag + "duplicate action name");
        seen_names.push_back(a.name);
        if (a.action_type != kActionTypeBooleanInput &&
            a.action_type != kActionTypeFloatInput &&
            a.action_type != kActionTypeVector2fInput &&
            a.action_type != kActionTypePoseInput)
            problems.push_back(tag + "unknown action type " +
                               std::to_string(a.action_type));
        if (a.hand_mask == 0 ||
            (a.hand_mask & ~kHandMaskBoth) != 0)
            problems.push_back(tag + "invalid hand mask");
        const size_t want_bindings =
            ((a.hand_mask & kHandMaskLeft) ? 1u : 0u) +
            ((a.hand_mask & kHandMaskRight) ? 1u : 0u);
        if (a.bindings.size() != want_bindings)
            problems.push_back(
                tag + "binding count " +
                std::to_string(a.bindings.size()) +
                " does not match hand mask");
        for (const std::string& b : a.bindings) {
            if (std::find(seen_bindings.begin(),
                          seen_bindings.end(),
                          b) != seen_bindings.end())
                problems.push_back(tag + "duplicate binding " +
                                   b);
            seen_bindings.push_back(b);
            const bool left =
                starts_with(b, "/user/hand/left/input/");
            const bool right =
                starts_with(b, "/user/hand/right/input/");
            if (!left && !right) {
                problems.push_back(
                    tag + "binding not under a hand input "
                          "path: " +
                    b);
                continue;
            }
            if (left && !(a.hand_mask & kHandMaskLeft))
                problems.push_back(
                    tag + "left binding on a right-only "
                          "action: " +
                    b);
            if (right && !(a.hand_mask & kHandMaskRight))
                problems.push_back(
                    tag + "right binding on a left-only "
                          "action: " +
                    b);
            const std::string component = b.substr(
                std::strlen(left ? "/user/hand/left/input/"
                                 : "/user/hand/right/input/"));
            // A/B live on the right controller, X/Y on the
            // left (xr_input.h); a crossed binding is a
            // plan bug, never silently suggested.
            if ((starts_with(component, "a/") ||
                 starts_with(component, "b/")) &&
                left)
                problems.push_back(
                    tag + "A/B component bound to the left "
                          "hand: " +
                    b);
            if ((starts_with(component, "x/") ||
                 starts_with(component, "y/")) &&
                right)
                problems.push_back(
                    tag + "X/Y component bound to the right "
                          "hand: " +
                    b);
            switch (a.action_type) {
                case kActionTypePoseInput:
                    if (!ends_with(component, "/pose"))
                        problems.push_back(
                            tag + "pose binding must end "
                                  "/pose: " +
                            b);
                    break;
                case kActionTypeVector2fInput:
                    if (component != "thumbstick")
                        problems.push_back(
                            tag + "vector2 binding must be "
                                  "the thumbstick: " +
                            b);
                    break;
                case kActionTypeFloatInput:
                    if (!ends_with(component, "/value"))
                        problems.push_back(
                            tag + "float binding must end "
                                  "/value: " +
                            b);
                    break;
                case kActionTypeBooleanInput:
                    if (!ends_with(component, "/click"))
                        problems.push_back(
                            tag + "boolean binding must end "
                                  "/click: " +
                            b);
                    break;
                default:
                    break;
            }
        }
    }
    return problems;
}

int32_t choose_touch_reference_space(
    const std::vector<int32_t>& enumerated_spaces,
    bool spaces_reported, std::vector<std::string>* blockers) {
    if (!spaces_reported) {
        if (blockers)
            blockers->push_back(
                "reference spaces not enumerated");
        return kNoReferenceSpace;
    }
    const auto has = [&](int32_t type) {
        return std::find(enumerated_spaces.begin(),
                         enumerated_spaces.end(),
                         type) != enumerated_spaces.end();
    };
    if (has(kReferenceSpaceLocal)) return kReferenceSpaceLocal;
    if (has(kReferenceSpaceView)) return kReferenceSpaceView;
    if (blockers) {
        std::string listed;
        for (size_t i = 0; i < enumerated_spaces.size(); ++i) {
            if (i) listed += ", ";
            listed +=
                reference_space_type_name(enumerated_spaces[i]);
        }
        blockers->push_back(
            "neither LOCAL nor VIEW reference space enumerated"
            " (runtime offered: " +
            (listed.empty() ? std::string("none") : listed) +
            ")");
    }
    return kNoReferenceSpace;
}

namespace {

// Range check with a small epsilon for runtime rounding:
// inside [lo-eps, hi+eps] clamps, outside refuses.
bool clamp_range(double v, double lo, double hi, double* out) {
    constexpr double kEps = 1e-3;
    if (!std::isfinite(v) || v < lo - kEps || v > hi + kEps)
        return false;
    *out = std::min(hi, std::max(lo, v));
    return true;
}

// Orientation basis change OpenXR -> SL. P maps OpenXR
// coordinates to SL ((x,y,z) -> (-z,-x,y), the inverse of
// the M19.27 cube conversion); the controller-local frame
// changes by P's transpose (SL local +X forward / +Y left /
// +Z up against OpenXR aim -Z forward / +X right / +Y up),
// so R_sl = P * R_xr * P^T. Identity aim pose converts to
// identity; an OpenXR yaw-left about +Y converts to an SL
// yaw-left about +Z (both pinned in the harness).
void convert_orientation(const float q[4], double out[4]) {
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    double r[3][3] = {
        {1 - 2 * (y * y + z * z), 2 * (x * y - z * w),
         2 * (x * z + y * w)},
        {2 * (x * y + z * w), 1 - 2 * (x * x + z * z),
         2 * (y * z - x * w)},
        {2 * (x * z - y * w), 2 * (y * z + x * w),
         1 - 2 * (x * x + y * y)}};
    const double p[3][3] = {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}};
    double m[3][3] = {};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            double s = 0.0;
            for (int k = 0; k < 3; ++k)
                for (int l = 0; l < 3; ++l)
                    s += p[i][k] * r[k][l] * p[j][l];
            m[i][j] = s;
        }
    const double trace = m[0][0] + m[1][1] + m[2][2];
    double qx, qy, qz, qw;
    if (trace > 0.0) {
        const double s = std::sqrt(trace + 1.0) * 2.0;
        qw = 0.25 * s;
        qx = (m[2][1] - m[1][2]) / s;
        qy = (m[0][2] - m[2][0]) / s;
        qz = (m[1][0] - m[0][1]) / s;
    } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
        const double s =
            std::sqrt(1.0 + m[0][0] - m[1][1] - m[2][2]) * 2.0;
        qw = (m[2][1] - m[1][2]) / s;
        qx = 0.25 * s;
        qy = (m[0][1] + m[1][0]) / s;
        qz = (m[0][2] + m[2][0]) / s;
    } else if (m[1][1] > m[2][2]) {
        const double s =
            std::sqrt(1.0 + m[1][1] - m[0][0] - m[2][2]) * 2.0;
        qw = (m[0][2] - m[2][0]) / s;
        qx = (m[0][1] + m[1][0]) / s;
        qy = 0.25 * s;
        qz = (m[1][2] + m[2][1]) / s;
    } else {
        const double s =
            std::sqrt(1.0 + m[2][2] - m[0][0] - m[1][1]) * 2.0;
        qw = (m[1][0] - m[0][1]) / s;
        qx = (m[0][2] + m[2][0]) / s;
        qy = (m[1][2] + m[2][1]) / s;
        qz = 0.25 * s;
    }
    const double norm =
        std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
    out[0] = qx / norm;
    out[1] = qy / norm;
    out[2] = qz / norm;
    out[3] = qw / norm;
}

}  // namespace

bool convert_touch_hand(int hand, const TouchRawHand& raw,
                        ControllerState* out,
                        std::vector<std::string>* problems) {
    std::vector<std::string> found;
    if (hand != kLeftHand && hand != kRightHand)
        found.push_back("hand is neither left nor right");
    if (!out) found.push_back("no output state");
    if (!found.empty()) {
        if (problems) *problems = found;
        return false;
    }
    ControllerState state;

    if (raw.pose_active) {
        const bool pos_valid =
            (raw.location_flags &
             kViewStatePositionValidBit) != 0;
        const bool ori_valid =
            (raw.location_flags &
             kViewStateOrientationValidBit) != 0;
        const bool pos_tracked =
            (raw.location_flags &
             kViewStatePositionTrackedBit) != 0;
        const bool ori_tracked =
            (raw.location_flags &
             kViewStateOrientationTrackedBit) != 0;
        if (pos_tracked && !pos_valid)
            found.push_back(
                "position tracked without position valid");
        if (ori_tracked && !ori_valid)
            found.push_back(
                "orientation tracked without orientation "
                "valid");
        state.pose.position_valid = pos_valid;
        state.pose.orientation_valid = ori_valid;
        state.pose.position_tracked = pos_tracked;
        state.pose.orientation_tracked = ori_tracked;
        if (pos_valid) {
            for (float v : raw.position)
                if (!std::isfinite(v))
                    found.push_back("position not finite");
            // OpenXR (x right, y up, z back) -> SL
            // (x forward, y left, z up).
            state.pose.position[0] = -raw.position[2];
            state.pose.position[1] = -raw.position[0];
            state.pose.position[2] = raw.position[1];
        }
        if (ori_valid) {
            double norm2 = 0.0;
            for (float v : raw.orientation) {
                if (!std::isfinite(v))
                    found.push_back("orientation not finite");
                norm2 += static_cast<double>(v) * v;
            }
            if (found.empty() &&
                std::fabs(std::sqrt(norm2) - 1.0) > 1e-3)
                found.push_back("orientation not normalized");
            if (found.empty())
                convert_orientation(raw.orientation,
                                    state.pose.orientation);
        }
    }
    if (raw.thumbstick_active) {
        if (!clamp_range(raw.thumbstick_x, -1.0, 1.0,
                         &state.thumbstick_x) ||
            !clamp_range(raw.thumbstick_y, -1.0, 1.0,
                         &state.thumbstick_y))
            found.push_back("thumbstick axes out of range");
    }
    if (raw.trigger_active &&
        !clamp_range(raw.trigger, 0.0, 1.0, &state.trigger))
        found.push_back("trigger value out of range");
    if (raw.squeeze_active &&
        !clamp_range(raw.squeeze, 0.0, 1.0, &state.squeeze))
        found.push_back("squeeze value out of range");

    uint32_t buttons = 0;
    if (raw.thumbstick_click_active && raw.thumbstick_click)
        buttons |= kButtonThumbstick;
    if (raw.primary_active && raw.primary_click)
        buttons |= (hand == kRightHand ? kButtonA : kButtonX);
    if (raw.secondary_active && raw.secondary_click)
        buttons |= (hand == kRightHand ? kButtonB : kButtonY);
    // No trigger/click on the Touch profile: derived from
    // the analog value at the named threshold.
    if (raw.trigger_active &&
        state.trigger >= kTouchTriggerClickThreshold)
        buttons |= kButtonTrigger;
    state.buttons_down = buttons;

    if (!found.empty()) {
        if (problems) *problems = found;
        return false;
    }
    if (!valid_controller_state(hand, state)) {
        if (problems)
            *problems = {"converted state fails xr_input "
                         "validation"};
        return false;
    }
    *out = state;
    if (problems) problems->clear();
    return true;
}

std::string xr_touch_actions_summary(
    const XrTouchActionsProbe& probe) {
    if (probe.attached && probe.torn_down) {
        std::string out =
            "OpenXR Touch actions (probe): action set "
            "'linkpoint_touch' attached, " +
            std::to_string(probe.actions_created) +
            " actions, " +
            std::to_string(probe.bindings_suggested) +
            " bindings for oculus/touch_controller, synced " +
            std::to_string(probe.frames_synced) +
            " frame(s) (" +
            std::to_string(probe.frames_not_focused) +
            " not focused), converted " +
            std::to_string(probe.frames_converted) +
            ", input session finished " +
            std::to_string(probe.input_frames_finished) +
            " frame(s), " +
            (probe.any_hand_active
                 ? "a hand reported active"
                 : "no hand reported active") +
            ", torn down";
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        std::string out = "OpenXR Touch actions failed: " +
                          (probe.reason.empty()
                               ? std::string("setup incomplete")
                               : probe.reason);
        if (probe.xr_result_reported)
            out += " (result " +
                   std::to_string(probe.xr_result) + ")";
        return out;
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR Touch actions not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR Touch actions not attempted: " +
               probe.reason;
    return "OpenXR Touch actions not attempted: " +
           xr_frame_summary(probe.frame_probe);
}

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

namespace {

bool fail(XrTouchActionsProbe* out, XrResult rc,
          const char* what) {
    out->xr_result_reported = true;
    out->xr_result = static_cast<int32_t>(rc);
    out->reason = what;
    return false;
}

void copy_name(char* dst, size_t cap, const std::string& src) {
    std::strncpy(dst, src.c_str(), cap - 1);
    dst[cap - 1] = '\0';
}

int action_index(const TouchActionPlan& plan,
                 const char* name) {
    for (size_t i = 0; i < plan.actions.size(); ++i)
        if (plan.actions[i].name == name)
            return static_cast<int>(i);
    return -1;
}

}  // namespace

// Live handles, owned here; setup fills, teardown (or a
// setup rollback) empties in reverse creation order.
struct XrTouchSession::Impl {
    TouchActionPlan plan = build_touch_action_plan();
    XrInstance instance = XR_NULL_HANDLE;
    XrSession session = XR_NULL_HANDLE;
    XrActionSet action_set = XR_NULL_HANDLE;
    std::vector<XrAction> actions;
    XrPath hand_paths[2] = {XR_NULL_PATH, XR_NULL_PATH};
    XrSpace aim_spaces[2] = {XR_NULL_HANDLE, XR_NULL_HANDLE};
    XrSpace reference_space = XR_NULL_HANDLE;
    bool setup_ok = false;
    bool sync_failed = false;

    Impl() : actions(plan.actions.size(), XR_NULL_HANDLE) {}
};

void XrTouchSession::setup(
    const XrSwapchainLiveHandles& live) {
    Impl& impl = *impl_;
    XrTouchActionsProbe& out = state_;
    const TouchActionPlan& plan = impl.plan;
    XrInstance& instance = impl.instance;
    XrSession& session = impl.session;
    XrActionSet& action_set = impl.action_set;
    std::vector<XrAction>& actions = impl.actions;
    XrPath (&hand_paths)[2] = impl.hand_paths;
    XrSpace (&aim_spaces)[2] = impl.aim_spaces;
    XrSpace& reference_space = impl.reference_space;
    bool& setup_ok = impl.setup_ok;
    if (setup_ok) return;  // already attached
    instance = static_cast<XrInstance>(live.instance);
    session = static_cast<XrSession>(live.session);
    if (!plan.ready()) {
        out.blockers = plan.blockers;
        return;
    }
    out.attempted = true;
    XrResult rc = xrStringToPath(instance, kLeftHandPath,
                                 &hand_paths[kLeftHand]);
    if (XR_SUCCEEDED(rc))
        rc = xrStringToPath(instance, kRightHandPath,
                            &hand_paths[kRightHand]);
    if (XR_FAILED(rc)) {
        fail(&out, rc, "xrStringToPath hand path failed");
        return;
    }

    ActionSetCreateInfoMirror set_info;
    copy_name(set_info.action_set_name,
              sizeof(set_info.action_set_name),
              plan.action_set_name);
    copy_name(set_info.localized_action_set_name,
              sizeof(set_info.localized_action_set_name),
              plan.localized_action_set_name);
    set_info.priority = plan.priority;
    rc = xrCreateActionSet(
        instance,
        reinterpret_cast<const XrActionSetCreateInfo*>(
            &set_info),
        &action_set);
    if (XR_FAILED(rc) || action_set == XR_NULL_HANDLE) {
        if (XR_SUCCEEDED(rc)) rc = XR_ERROR_RUNTIME_FAILURE;
        fail(&out, rc, "xrCreateActionSet failed");
        return;
    }
    out.action_set_created = true;

    for (size_t i = 0; i < plan.actions.size(); ++i) {
        const TouchActionDef& def = plan.actions[i];
        std::vector<XrPath> subactions;
        if (def.hand_mask & kHandMaskLeft)
            subactions.push_back(hand_paths[kLeftHand]);
        if (def.hand_mask & kHandMaskRight)
            subactions.push_back(hand_paths[kRightHand]);
        ActionCreateInfoMirror info;
        copy_name(info.action_name,
                  sizeof(info.action_name), def.name);
        copy_name(info.localized_action_name,
                  sizeof(info.localized_action_name),
                  def.localized_name);
        info.action_type = def.action_type;
        info.count_subaction_paths =
            static_cast<uint32_t>(subactions.size());
        info.subaction_paths =
            reinterpret_cast<const uint64_t*>(
                subactions.data());
        rc = xrCreateAction(
            action_set,
            reinterpret_cast<const XrActionCreateInfo*>(
                &info),
            &actions[i]);
        if (XR_FAILED(rc) ||
            actions[i] == XR_NULL_HANDLE) {
            if (XR_SUCCEEDED(rc))
                rc = XR_ERROR_RUNTIME_FAILURE;
            fail(&out, rc, "xrCreateAction failed");
            teardown();
            return;
        }
        ++out.actions_created;
    }

    std::vector<ActionSuggestedBindingMirror> bindings;
    for (size_t i = 0; i < plan.actions.size(); ++i) {
        for (const std::string& b :
             plan.actions[i].bindings) {
            XrPath binding_path = XR_NULL_PATH;
            rc = xrStringToPath(instance, b.c_str(),
                                &binding_path);
            if (XR_FAILED(rc)) {
                fail(&out, rc,
                     "xrStringToPath binding failed");
                teardown();
                return;
            }
            ActionSuggestedBindingMirror binding;
            binding.action = actions[i];
            binding.binding = binding_path;
            bindings.push_back(binding);
        }
    }
    XrPath profile_path = XR_NULL_PATH;
    rc = xrStringToPath(instance,
                        plan.interaction_profile.c_str(),
                        &profile_path);
    if (XR_FAILED(rc)) {
        fail(&out, rc,
             "xrStringToPath interaction profile failed");
        teardown();
        return;
    }
    InteractionProfileSuggestedBindingMirror suggest;
    suggest.interaction_profile = profile_path;
    suggest.count_suggested_bindings =
        static_cast<uint32_t>(bindings.size());
    suggest.suggested_bindings = bindings.data();
    out.bindings_suggested =
        static_cast<uint32_t>(bindings.size());
    rc = xrSuggestInteractionProfileBindings(
        instance,
        reinterpret_cast<
            const XrInteractionProfileSuggestedBinding*>(
            &suggest));
    if (XR_FAILED(rc)) {
        fail(&out, rc,
             "xrSuggestInteractionProfileBindings failed");
        teardown();
        return;
    }
    out.bindings_accepted = true;

    const XrActionSet sets[1] = {action_set};
    SessionActionSetsAttachInfoMirror attach;
    attach.count_action_sets = 1;
    attach.action_sets =
        reinterpret_cast<const void* const*>(sets);
    rc = xrAttachSessionActionSets(
        session,
        reinterpret_cast<
            const XrSessionActionSetsAttachInfo*>(&attach));
    if (XR_FAILED(rc)) {
        fail(&out, rc, "xrAttachSessionActionSets failed");
        teardown();
        return;
    }
    out.attached = true;

    const int aim = action_index(plan, "aim_pose");
    for (int hand = 0; hand < 2; ++hand) {
        ActionSpaceCreateInfoMirror space_info;
        space_info.action = actions[aim];
        space_info.subaction_path = hand_paths[hand];
        rc = xrCreateActionSpace(
            session,
            reinterpret_cast<
                const XrActionSpaceCreateInfo*>(&space_info),
            &aim_spaces[hand]);
        if (XR_FAILED(rc) ||
            aim_spaces[hand] == XR_NULL_HANDLE) {
            if (XR_SUCCEEDED(rc))
                rc = XR_ERROR_RUNTIME_FAILURE;
            fail(&out, rc, "xrCreateActionSpace failed");
            teardown();
            return;
        }
        ++out.aim_spaces_created;
    }

    // Reference space for locating aim poses, M19.14
    // policy (LOCAL preferred, VIEW fallback).
    std::vector<int32_t> enumerated;
    uint32_t count = 0;
    rc = xrEnumerateReferenceSpaces(session, 0, &count,
                                    nullptr);
    if (XR_SUCCEEDED(rc) &&
        count <= kLocateViewsMaxReferenceSpaces) {
        enumerated.resize(count);
        uint32_t written = 0;
        rc = xrEnumerateReferenceSpaces(
            session, count, &written,
            reinterpret_cast<XrReferenceSpaceType*>(
                enumerated.data()));
        if (XR_SUCCEEDED(rc)) enumerated.resize(written);
    }
    if (XR_FAILED(rc)) {
        fail(&out, rc,
             "xrEnumerateReferenceSpaces failed");
        teardown();
        return;
    }
    if (count > kLocateViewsMaxReferenceSpaces) {
        out.reason =
            "runtime reported " + std::to_string(count) +
            " reference spaces, above the bounded cap " +
            std::to_string(kLocateViewsMaxReferenceSpaces);
        teardown();
        return;
    }
    std::vector<std::string> blockers;
    out.reference_space_type = choose_touch_reference_space(
        enumerated, true, &blockers);
    if (out.reference_space_type == kNoReferenceSpace) {
        out.blockers = blockers;
        teardown();
        return;
    }
    ReferenceSpaceCreateInfoMirror ref_info;
    ref_info.reference_space_type =
        out.reference_space_type;
    rc = xrCreateReferenceSpace(
        session,
        reinterpret_cast<
            const XrReferenceSpaceCreateInfo*>(&ref_info),
        &reference_space);
    if (XR_FAILED(rc) ||
        reference_space == XR_NULL_HANDLE) {
        if (XR_SUCCEEDED(rc)) rc = XR_ERROR_RUNTIME_FAILURE;
        fail(&out, rc, "xrCreateReferenceSpace failed");
        teardown();
        return;
    }
    out.reference_space_created = true;
    setup_ok = true;
}

bool XrTouchSession::sync_frame(
    const XrFrameLiveHandles& live) {
    Impl& impl = *impl_;
    XrTouchActionsProbe& out = state_;
    const TouchActionPlan& plan = impl.plan;
    XrSession& session = impl.session;
    XrActionSet& action_set = impl.action_set;
    std::vector<XrAction>& actions = impl.actions;
    XrPath (&hand_paths)[2] = impl.hand_paths;
    XrSpace (&aim_spaces)[2] = impl.aim_spaces;
    XrSpace& reference_space = impl.reference_space;
    bool& setup_ok = impl.setup_ok;
    bool& sync_failed = impl.sync_failed;
    if (!setup_ok || sync_failed) return false;
    ActiveActionSetMirror active;
    active.action_set = action_set;
    ActionsSyncInfoMirror sync;
    sync.count_active_action_sets = 1;
    sync.active_action_sets = &active;
    const XrResult rc = xrSyncActions(
        session,
        reinterpret_cast<const XrActionsSyncInfo*>(&sync));
    if (XR_FAILED(rc)) {
        fail(&out, rc, "xrSyncActions failed");
        sync_failed = true;
        return false;
    }
    ++out.frames_synced;
    if (rc == kXrSessionNotFocused)
        ++out.frames_not_focused;

    TouchRawHand raw[2];
    for (int hand = 0; hand < 2; ++hand) {
        TouchRawHand& r = raw[hand];
        const auto get_info = [&](const char* name) {
            ActionStateGetInfoMirror info;
            info.action = actions[action_index(plan, name)];
            info.subaction_path = hand_paths[hand];
            return info;
        };
        ActionStatePoseMirror pose_state;
        ActionStateGetInfoMirror info = get_info("aim_pose");
        if (XR_SUCCEEDED(xrGetActionStatePose(
                session,
                reinterpret_cast<
                    const XrActionStateGetInfo*>(&info),
                reinterpret_cast<XrActionStatePose*>(
                    &pose_state))))
            r.pose_active = pose_state.is_active != 0;
        if (r.pose_active) {
            SpaceLocationMirror location;
            const XrResult locate_rc = xrLocateSpace(
                aim_spaces[hand], reference_space,
                live.predicted_display_time,
                reinterpret_cast<XrSpaceLocation*>(
                    &location));
            if (XR_SUCCEEDED(locate_rc)) {
                r.location_flags = location.location_flags;
                r.position[0] = location.pose.position.x;
                r.position[1] = location.pose.position.y;
                r.position[2] = location.pose.position.z;
                r.orientation[0] =
                    location.pose.orientation.x;
                r.orientation[1] =
                    location.pose.orientation.y;
                r.orientation[2] =
                    location.pose.orientation.z;
                r.orientation[3] =
                    location.pose.orientation.w;
            } else {
                // Pose inactive this frame, named once;
                // the other reads still convert.
                r.pose_active = false;
                if (out.reason.empty())
                    out.reason =
                        "xrLocateSpace aim pose failed "
                        "(result " +
                        std::to_string(
                            static_cast<int32_t>(
                                locate_rc)) +
                        "); pose read inactive";
            }
        }
        ActionStateVector2fMirror stick;
        info = get_info("thumbstick");
        if (XR_SUCCEEDED(xrGetActionStateVector2f(
                session,
                reinterpret_cast<
                    const XrActionStateGetInfo*>(&info),
                reinterpret_cast<XrActionStateVector2f*>(
                    &stick)))) {
            r.thumbstick_active = stick.is_active != 0;
            r.thumbstick_x = stick.current_x;
            r.thumbstick_y = stick.current_y;
        }
        const auto read_float = [&](const char* name,
                                    bool* active,
                                    float* value) {
            ActionStateFloatMirror state;
            ActionStateGetInfoMirror get = get_info(name);
            if (XR_SUCCEEDED(xrGetActionStateFloat(
                    session,
                    reinterpret_cast<
                        const XrActionStateGetInfo*>(&get),
                    reinterpret_cast<XrActionStateFloat*>(
                        &state)))) {
                *active = state.is_active != 0;
                *value = state.current_state;
            }
        };
        read_float("trigger", &r.trigger_active, &r.trigger);
        read_float("squeeze", &r.squeeze_active, &r.squeeze);
        const auto read_bool = [&](const char* name,
                                   bool* active,
                                   bool* value) {
            ActionStateBooleanMirror state;
            ActionStateGetInfoMirror get = get_info(name);
            if (XR_SUCCEEDED(xrGetActionStateBoolean(
                    session,
                    reinterpret_cast<
                        const XrActionStateGetInfo*>(&get),
                    reinterpret_cast<
                        XrActionStateBoolean*>(&state)))) {
                *active = state.is_active != 0;
                *value = state.current_state != 0;
            }
        };
        read_bool("thumbstick_click",
                  &r.thumbstick_click_active,
                  &r.thumbstick_click);
        read_bool(hand == kRightHand ? "button_a"
                                     : "button_x",
                  &r.primary_active, &r.primary_click);
        read_bool(hand == kRightHand ? "button_b"
                                     : "button_y",
                  &r.secondary_active, &r.secondary_click);
        if (r.pose_active || r.thumbstick_active ||
            r.trigger_active || r.squeeze_active ||
            r.primary_active || r.secondary_active)
            out.any_hand_active = true;
    }

    ControllerState converted[2];
    std::vector<std::string> problems;
    if (!convert_touch_hand(kLeftHand, raw[kLeftHand],
                            &converted[kLeftHand],
                            &problems) ||
        !convert_touch_hand(kRightHand, raw[kRightHand],
                            &converted[kRightHand],
                            &problems)) {
        if (out.reason.empty() && !problems.empty())
            out.reason = "Touch read conversion refused: " +
                         problems[0];
        return false;
    }
    if (!(input_.begin_frame() &&
          input_.update_controller(kLeftHand,
                                   converted[kLeftHand]) &&
          input_.update_controller(kRightHand,
                                   converted[kRightHand]) &&
          input_.end_frame()))
        return false;
    ++out.frames_converted;
    out.input_frames_finished = input_.frame_index();
    // Record (do not yet apply) locomotion intent: a
    // frame counts when the finished intent would move,
    // snap-turn, fire a teleport, or request a
    // recenter (M19.42). Merely armed does not count.
    const LocomotionIntent& intent = input_.locomotion();
    if (intent.move_forward != 0.0 ||
        intent.move_strafe != 0.0 ||
        intent.snap_turn_steps != 0 ||
        intent.teleport_fired ||
        intent.recenter_requested)
        ++out.frames_with_locomotion_intent;
    return true;
}

void XrTouchSession::teardown() {
    Impl& impl = *impl_;
    XrTouchActionsProbe& out = state_;
    XrActionSet& action_set = impl.action_set;
    std::vector<XrAction>& actions = impl.actions;
    XrSpace (&aim_spaces)[2] = impl.aim_spaces;
    XrSpace& reference_space = impl.reference_space;
    bool& setup_ok = impl.setup_ok;
    // The M19.29 hooks.teardown guard, now internal:
    // nothing created (or already rolled back) = no-op.
    if (!setup_ok && action_set == XR_NULL_HANDLE) return;
    bool clean = true;
    if (reference_space != XR_NULL_HANDLE) {
        clean &= XR_SUCCEEDED(xrDestroySpace(reference_space));
        reference_space = XR_NULL_HANDLE;
    }
    for (int hand = 1; hand >= 0; --hand) {
        if (aim_spaces[hand] != XR_NULL_HANDLE) {
            clean &=
                XR_SUCCEEDED(xrDestroySpace(aim_spaces[hand]));
            aim_spaces[hand] = XR_NULL_HANDLE;
        }
    }
    for (size_t i = actions.size(); i-- > 0;) {
        if (actions[i] != XR_NULL_HANDLE) {
            clean &= XR_SUCCEEDED(xrDestroyAction(actions[i]));
            actions[i] = XR_NULL_HANDLE;
        }
    }
    if (action_set != XR_NULL_HANDLE) {
        clean &= XR_SUCCEEDED(xrDestroyActionSet(action_set));
        action_set = XR_NULL_HANDLE;
    }
    if (clean) out.torn_down = true;
    setup_ok = false;
}

#else  // no OpenXR SDK at build time

struct XrTouchSession::Impl {};

void XrTouchSession::setup(
    const XrSwapchainLiveHandles& /*live*/) {
    // Named no-op: no SDK, so no action set is created
    // and the state stays not-attempted.
    if (state_.blockers.empty() && state_.reason.empty())
        state_.reason =
            "built without the OpenXR SDK — no Touch "
            "actions created";
}

bool XrTouchSession::sync_frame(
    const XrFrameLiveHandles& /*live*/) {
    return false;  // nothing attached to sync
}

void XrTouchSession::teardown() {
    // Nothing was created; nothing to destroy.
}

#endif

XrTouchSession::XrTouchSession()
    : impl_(std::make_unique<Impl>()) {}

XrTouchSession::~XrTouchSession() = default;

XrTouchActionsProbe probe_xr_touch_actions(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path, uint32_t max_frames) {
    // The standalone leg is just a host leg: an
    // XrTouchSession wired into the frame cycle's hooks
    // and observer (M19.30 — the Filament frame leg wires
    // the same component into its own session).
    XrTouchSession touch;
    XrFrameSessionHooks hooks;
    hooks.setup = [&touch](
                      const XrSwapchainLiveHandles& live) {
        touch.setup(live);
    };
    hooks.teardown = [&touch]() { touch.teardown(); };
    XrFrameObserver observer =
        [&touch](const XrFrameLiveHandles& live) {
            touch.sync_frame(live);
        };
    const XrFrameProbe frame_probe = probe_xr_frame_cycle(
        probe, loader, path, observer,
        XrAcquiredImagesObserver{},
        XrFrameEndLayerProvider{}, max_frames, hooks);
    XrTouchActionsProbe out = touch.state();
    out.frame_probe = frame_probe;
    out.input_frames_finished = touch.input().frame_index();
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The frame leg stopped before setup ran; its
        // blockers/reason are the honest Touch line too.
        out.blockers = out.frame_probe.blockers;
        out.reason = out.frame_probe.reason;
    }
#if !defined(LINKPOINT_OCULUS_HAVE_OPENXR)
    if (out.blockers.empty() && out.reason.empty())
        out.reason =
            "built without the OpenXR SDK — no Touch "
            "actions created";
#endif
    return out;
}

}  // namespace lpoculus
