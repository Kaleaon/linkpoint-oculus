// filament_teleport_marker_plan.cpp — see
// filament_teleport_marker_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_teleport_marker_plan.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {
namespace {

constexpr double kPi = 3.14159265358979323846;

// Fixed 2-decimal formatting for the summary target;
// -0.00 normalises to 0.00.
std::string format_fixed2(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    std::string out = buffer;
    if (out == "-0.00") out = "0.00";
    return out;
}

}  // namespace

FilamentTeleportMarkerPlan
build_filament_teleport_marker_plan(
    size_t material_package_size) {
    FilamentTeleportMarkerPlan plan;
    plan.creation_order = {
        FilamentTeleportMarkerCreateStep::
            kCreateVertexBuffer,
        FilamentTeleportMarkerCreateStep::
            kCreateIndexBuffer,
        FilamentTeleportMarkerCreateStep::kCreateInstance,
        FilamentTeleportMarkerCreateStep::
            kCreateEntityTransform,
        FilamentTeleportMarkerCreateStep::
            kCreateRenderable};
    plan.teardown_order = {
        FilamentTeleportMarkerTeardownStep::
            kRemoveFromScene,
        FilamentTeleportMarkerTeardownStep::
            kDestroyRenderable,
        FilamentTeleportMarkerTeardownStep::
            kDestroyTransformEntity,
        FilamentTeleportMarkerTeardownStep::
            kDestroyInstance,
        FilamentTeleportMarkerTeardownStep::
            kDestroyIndexBuffer,
        FilamentTeleportMarkerTeardownStep::
            kDestroyVertexBuffer};
    for (int axis = 0; axis < 4; ++axis)
        plan.u_color[axis] =
            kFilamentTeleportMarkerColor[axis];
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the teleport marker shares "
            "that material and cannot be created");
        return plan;
    }
    // Annulus in the XZ plane: per segment an inner
    // then an outer vertex at angle theta (x = cos,
    // z = sin). Indices wind each quad so the top
    // face normal is +y (CCW from above).
    for (size_t segment = 0;
         segment < kFilamentTeleportMarkerSegments;
         ++segment) {
        const double theta =
            2.0 * kPi *
            static_cast<double>(segment) /
            static_cast<double>(
                kFilamentTeleportMarkerSegments);
        const double c = std::cos(theta);
        const double s = std::sin(theta);
        FilamentCubeVertex& inner =
            plan.vertices[segment * 2];
        FilamentCubeVertex& outer =
            plan.vertices[segment * 2 + 1];
        inner.position[0] = static_cast<float>(
            c * kFilamentTeleportMarkerInnerRadiusM);
        inner.position[1] = 0.0f;
        inner.position[2] = static_cast<float>(
            s * kFilamentTeleportMarkerInnerRadiusM);
        outer.position[0] = static_cast<float>(
            c * kFilamentTeleportMarkerOuterRadiusM);
        outer.position[1] = 0.0f;
        outer.position[2] = static_cast<float>(
            s * kFilamentTeleportMarkerOuterRadiusM);
        // White: uColor is the marker colour unshaded.
        for (FilamentCubeVertex* vertex :
             {&inner, &outer})
            for (int axis = 0; axis < 4; ++axis)
                vertex->color[axis] = 1.0f;
        const uint32_t inner_i =
            static_cast<uint32_t>(segment * 2);
        const uint32_t outer_i = inner_i + 1;
        const uint32_t inner_next = static_cast<uint32_t>(
            ((segment + 1) %
             kFilamentTeleportMarkerSegments) *
            2);
        const uint32_t outer_next = inner_next + 1;
        uint32_t* indices = &plan.indices[segment * 6];
        indices[0] = inner_i;
        indices[1] = inner_next;
        indices[2] = outer_next;
        indices[3] = inner_i;
        indices[4] = outer_next;
        indices[5] = outer_i;
    }
    return plan;
}

std::string filament_teleport_marker_plan_summary(
    const FilamentTeleportMarkerPlan& plan) {
    if (!plan.ready()) {
        return "Filament teleport-marker plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament teleport-marker plan ready: "
           "ground ring, shared cube material, green "
           "instance colour, created out of scene";
}

FilamentTeleportMarkerFramePlan
build_filament_teleport_marker_frame_plan(
    const InputSession& input,
    const std::vector<ViewMirror>& views,
    const FilamentLocomotionState& pre_frame_locomotion) {
    FilamentTeleportMarkerFramePlan plan;
    FilamentTeleportAim aim;
    std::string error;
    if (!filament_teleport_preview_aim_from_input(
            input, views, &aim, &error)) {
        plan.blocker = error;
        return plan;
    }
    // The shared resolution: the exact target a fired
    // teleport would land on, no state mutated.
    if (!pre_frame_locomotion.preview_teleport_target(
            &aim, plan.target, &plan.blocker))
        return plan;
    plan.hand = input.locomotion().teleport_armed_hand;
    // World-fixed translation (header): the target
    // already carries the offset; lift 2 cm over the
    // ground plane, carry nothing a second time.
    plan.world_matrix[12] = plan.target[0];
    plan.world_matrix[13] =
        kFilamentTeleportMarkerHeightM;
    plan.world_matrix[14] = plan.target[2];
    plan.visible = true;
    return plan;
}

std::string filament_teleport_marker_frame_summary(
    const FilamentTeleportMarkerFramePlan& plan) {
    if (!plan.visible)
        return "teleport marker hidden: " + plan.blocker;
    return std::string("teleport marker shown (") +
           (plan.hand == kLeftHand ? "left" : "right") +
           " hand) at (" + format_fixed2(plan.target[0]) +
           ", " + format_fixed2(plan.target[2]) + ") m";
}

}  // namespace lpoculus
