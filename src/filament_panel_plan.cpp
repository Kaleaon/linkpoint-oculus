// filament_panel_plan.cpp — see
// filament_panel_plan.h. Pure logic: no
// Filament/OpenXR calls; hit-testing is UiPointer's.
#include "linkpoint_oculus/filament_panel_plan.h"

#include <cmath>

namespace lpoculus {
namespace {

// Centred quad corners in the z=0 plane, CCW seen
// from +z (front face toward the user): bottom-left,
// bottom-right, top-right, top-left.
constexpr double kPanelCorners[4][3] = {
    {-kFilamentPanelWidthM / 2, -kFilamentPanelHeightM / 2,
     0.0},
    {kFilamentPanelWidthM / 2, -kFilamentPanelHeightM / 2,
     0.0},
    {kFilamentPanelWidthM / 2, kFilamentPanelHeightM / 2,
     0.0},
    {-kFilamentPanelWidthM / 2, kFilamentPanelHeightM / 2,
     0.0},
};

}  // namespace

const char* filament_panel_button_name(
    FilamentPanelButton button) {
    switch (button) {
        case FilamentPanelButton::kCubeSpin:
            return "spin";
        case FilamentPanelButton::kAimRays:
            return "rays";
        case FilamentPanelButton::kCubeVisible:
            return "cube";
    }
    return "unknown";
}

int filament_panel_button_at(double u, double v) {
    if (!std::isfinite(u) || !std::isfinite(v)) return -1;
    // Button v span: centred, height ratio of panel.
    const double v_half =
        kFilamentPanelButtonHeightM /
        kFilamentPanelHeightM / 2.0;
    if (v < 0.5 - v_half || v > 0.5 + v_half) return -1;
    const double u_half = kFilamentPanelButtonWidthM /
                          kFilamentPanelWidthM / 2.0;
    for (size_t button = 0;
         button < kFilamentPanelButtonCount; ++button) {
        const double u_center =
            0.5 + kFilamentPanelButtonCenterXM[button] /
                      kFilamentPanelWidthM;
        if (u >= u_center - u_half &&
            u <= u_center + u_half)
            return static_cast<int>(button);
    }
    return -1;  // gap between buttons toggles nothing
}

void filament_panel_button_color(
    FilamentPanelButton button, bool on, bool hovered,
    bool pressed, double out[4]) {
    if (!out) return;
    if (pressed) {
        for (int axis = 0; axis < 4; ++axis)
            out[axis] = kFilamentPanelPressedColor[axis];
        return;
    }
    const double* hue = kFilamentPanelButtonOnColors
        [static_cast<size_t>(button) %
         kFilamentPanelButtonCount];
    for (int axis = 0; axis < 3; ++axis) {
        double value = on ? hue[axis] : hue[axis] * 0.22;
        if (hovered) value += (1.0 - value) * 0.45;
        out[axis] = value;
    }
    out[3] = 1.0;
}

const char* filament_panel_state_name(
    FilamentPanelState state) {
    switch (state) {
        case FilamentPanelState::kIdle:
            return "idle";
        case FilamentPanelState::kHover:
            return "hover";
        case FilamentPanelState::kPressed:
            return "pressed";
    }
    return "unknown";
}

const double* filament_panel_state_color(
    FilamentPanelState state) {
    switch (state) {
        case FilamentPanelState::kHover:
            return kFilamentPanelHoverColor;
        case FilamentPanelState::kPressed:
            return kFilamentPanelPressedColor;
        case FilamentPanelState::kIdle:
            return kFilamentPanelIdleColor;
    }
    return kFilamentPanelIdleColor;
}

FilamentPanelPlan build_filament_panel_plan(
    size_t material_package_size) {
    FilamentPanelPlan plan;
    plan.creation_order = {
        FilamentPanelCreateStep::kCreateVertexBuffer,
        FilamentPanelCreateStep::kCreateIndexBuffer,
        FilamentPanelCreateStep::kCreateInstance,
        FilamentPanelCreateStep::kCreateEntityTransform,
        FilamentPanelCreateStep::kCreateRenderable,
        FilamentPanelCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentPanelTeardownStep::kRemoveFromScene,
        FilamentPanelTeardownStep::kDestroyRenderable,
        FilamentPanelTeardownStep::kDestroyTransformEntity,
        FilamentPanelTeardownStep::kDestroyInstance,
        FilamentPanelTeardownStep::kDestroyIndexBuffer,
        FilamentPanelTeardownStep::kDestroyVertexBuffer};
    const double* colors[3] = {kFilamentPanelIdleColor,
                               kFilamentPanelHoverColor,
                               kFilamentPanelPressedColor};
    for (int state = 0; state < 3; ++state)
        for (int axis = 0; axis < 4; ++axis)
            plan.u_colors[state][axis] =
                colors[state][axis];
    // Translation only (header): identity basis, centre
    // in the translation column.
    for (int axis = 0; axis < 3; ++axis)
        plan.world_matrix[12 + axis] =
            kFilamentPanelCenterXr[axis];
    plan.bounding_half_extent[0] =
        kFilamentPanelWidthM / 2;
    plan.bounding_half_extent[1] =
        kFilamentPanelHeightM / 2;
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the panel shares that material "
            "and cannot be created");
        return plan;
    }
    for (size_t vertex = 0;
         vertex < kFilamentPanelVertexCount; ++vertex) {
        for (int axis = 0; axis < 3; ++axis) {
            plan.vertices[vertex].position[axis] =
                static_cast<float>(
                    kPanelCorners[vertex][axis]);
        }
        // White: uColor is the panel state colour
        // unshaded.
        plan.vertices[vertex].color[0] = 1.0f;
        plan.vertices[vertex].color[1] = 1.0f;
        plan.vertices[vertex].color[2] = 1.0f;
        plan.vertices[vertex].color[3] = 1.0f;
    }
    const uint32_t local[6] = {0, 1, 2, 0, 2, 3};
    for (size_t k = 0; k < kFilamentPanelIndexCount; ++k)
        plan.indices[k] = local[k];
    // M19.37 buttons: centred quad, same winding,
    // white vertices (uColor carries the state);
    // per-button translation-only world matrix at
    // panel centre + column offset, in front (+z).
    const double bw = kFilamentPanelButtonWidthM / 2;
    const double bh = kFilamentPanelButtonHeightM / 2;
    const double button_corners[4][2] = {
        {-bw, -bh}, {bw, -bh}, {bw, bh}, {-bw, bh}};
    for (size_t vertex = 0;
         vertex < kFilamentPanelVertexCount; ++vertex) {
        plan.button_vertices[vertex].position[0] =
            static_cast<float>(button_corners[vertex][0]);
        plan.button_vertices[vertex].position[1] =
            static_cast<float>(button_corners[vertex][1]);
        plan.button_vertices[vertex].position[2] = 0.0f;
        for (int axis = 0; axis < 4; ++axis)
            plan.button_vertices[vertex].color[axis] =
                1.0f;
    }
    for (size_t k = 0; k < kFilamentPanelIndexCount; ++k)
        plan.button_indices[k] = local[k];
    for (size_t button = 0;
         button < kFilamentPanelButtonCount; ++button) {
        double* m = plan.button_world_matrices[button];
        m[0] = m[5] = m[10] = m[15] = 1.0;
        m[12] = kFilamentPanelCenterXr[0] +
                kFilamentPanelButtonCenterXM[button];
        m[13] = kFilamentPanelCenterXr[1];
        m[14] = kFilamentPanelCenterXr[2] +
                kFilamentPanelButtonFrontZM;
    }
    plan.button_bounding_half_extent[0] = bw;
    plan.button_bounding_half_extent[1] = bh;
    return plan;
}

std::string filament_panel_plan_summary(
    const FilamentPanelPlan& plan) {
    if (!plan.ready()) {
        return "Filament panel plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament panel plan ready: one world-fixed "
           "quad with three toggle buttons (spin/rays/"
           "cube), shared cube material, own instances, "
           "idle/hover/pressed colours, created in scene";
}

bool xr_point_to_sl(const double xr[3], double sl[3]) {
    if (!xr || !sl) return false;
    for (int axis = 0; axis < 3; ++axis)
        if (!std::isfinite(xr[axis])) return false;
    // Inverse of SL->XR (x,y,z) -> (-y,z,-x).
    sl[0] = -xr[2];
    sl[1] = -xr[0];
    sl[2] = xr[1];
    return true;
}

UiPanel filament_panel_ui_panel() {
    UiPanel panel;
    panel.id = kFilamentPanelId;
    xr_point_to_sl(kFilamentPanelCenterXr, panel.center);
    // 180 deg about SL z: local +X faces SL -X (= XR
    // +z toward the user), u along XR +x, v up.
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 1.0;
    panel.orientation[3] = 0.0;
    panel.width_m = kFilamentPanelWidthM;
    panel.height_m = kFilamentPanelHeightM;
    return panel;
}

FilamentPanelInteraction::FilamentPanelInteraction() {
    const UiPanel panel = filament_panel_ui_panel();
    for (int hand = 0; hand < 2; ++hand)
        pointers_[hand].add_panel(panel);
}

FilamentPanelFrameOutcome
FilamentPanelInteraction::collect() {
    FilamentPanelFrameOutcome outcome;
    for (int hand = 0; hand < 2; ++hand) {
        outcome.hover[hand] =
            pointers_[hand].hover().panel_id ==
            kFilamentPanelId;
        if (outcome.hover[hand])
            outcome.hover_button[hand] =
                filament_panel_button_at(
                    pointers_[hand].hover().u,
                    pointers_[hand].hover().v);
        for (const UiEvent& event :
             pointers_[hand].events()) {
            if (event.kind == UiEventKind::kPress) {
                press_outstanding_[hand] = true;
                pressed_button_[hand] =
                    filament_panel_button_at(event.u,
                                             event.v);
                ++outcome.presses;
            } else if (event.kind ==
                       UiEventKind::kRelease) {
                press_outstanding_[hand] = false;
                pressed_button_[hand] = -1;
            } else if (event.kind ==
                       UiEventKind::kClick) {
                ++outcome.clicks;
                // M19.37: a click on a button flips
                // its toggle; a gap click flips
                // nothing (button -1).
                const int button =
                    filament_panel_button_at(event.u,
                                             event.v);
                if (button >= 0) {
                    toggles_[button] = !toggles_[button];
                    ++outcome.button_clicks[button];
                }
            }
        }
    }
    if (press_outstanding_[kLeftHand] ||
        press_outstanding_[kRightHand])
        state_ = FilamentPanelState::kPressed;
    else if (outcome.hover[kLeftHand] ||
             outcome.hover[kRightHand])
        state_ = FilamentPanelState::kHover;
    else
        state_ = FilamentPanelState::kIdle;
    outcome.state = state_;
    outcome.pressed_button =
        pressed_button_[kLeftHand] >= 0
            ? pressed_button_[kLeftHand]
            : pressed_button_[kRightHand];
    for (size_t button = 0;
         button < kFilamentPanelButtonCount; ++button) {
        outcome.toggles[button] = toggles_[button];
        const bool hovered =
            outcome.hover_button[kLeftHand] ==
                static_cast<int>(button) ||
            outcome.hover_button[kRightHand] ==
                static_cast<int>(button);
        filament_panel_button_color(
            static_cast<FilamentPanelButton>(button),
            toggles_[button], hovered,
            outcome.pressed_button ==
                static_cast<int>(button),
            outcome.button_colors[button]);
    }
    return outcome;
}

FilamentPanelFrameOutcome FilamentPanelInteraction::update(
    const FilamentRayFramePlan& rays,
    const InputSession& input) {
    for (int hand = 0; hand < 2; ++hand) {
        const bool trigger_down =
            (input.controller(hand).raw.buttons_down &
             kButtonTrigger) != 0;
        const FilamentRayHandPlan& ray = rays.hands[hand];
        double origin_sl[3], direction_sl[3];
        if (ray.visible &&
            xr_point_to_sl(ray.origin, origin_sl) &&
            xr_point_to_sl(ray.direction, direction_sl)) {
            pointers_[hand].update(origin_sl, direction_sl,
                                   trigger_down);
        } else {
            // Hidden ray: hover clears, trigger edges
            // still tracked, no click invented.
            pointers_[hand].update_no_ray(trigger_down);
        }
    }
    return collect();
}

FilamentPanelFrameOutcome
FilamentPanelInteraction::update_no_ray() {
    for (int hand = 0; hand < 2; ++hand)
        pointers_[hand].update_no_ray(false);
    return collect();
}

std::string filament_panel_outcome_summary(
    const FilamentPanelFrameOutcome& outcome) {
    std::string out = "panel ";
    if (outcome.hover[kLeftHand] &&
        outcome.hover[kRightHand])
        out += "hover left+right";
    else if (outcome.hover[kLeftHand])
        out += "hover left";
    else if (outcome.hover[kRightHand])
        out += "hover right";
    else
        out += "not hovered";
    out += ", state ";
    out += filament_panel_state_name(outcome.state);
    if (outcome.presses > 0 || outcome.clicks > 0)
        out += ", " + std::to_string(outcome.presses) +
               " press(es), " +
               std::to_string(outcome.clicks) +
               " click(s)";
    out += ", buttons";
    for (size_t button = 0;
         button < kFilamentPanelButtonCount; ++button) {
        out += button == 0 ? " " : ", ";
        out += filament_panel_button_name(
            static_cast<FilamentPanelButton>(button));
        out += outcome.toggles[button] ? " on" : " off";
    }
    return out;
}

}  // namespace lpoculus
