// filament_origin_marker_plan.cpp — see
// filament_origin_marker_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_origin_marker_plan.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {
namespace {

// Fixed 2-decimal formatting for the summary.
std::string format_fixed2(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    std::string out = buffer;
    if (out == "-0.00") out = "0.00";
    return out;
}

bool finite_positive(double value) {
    return std::isfinite(value) && value > 0.0;
}

void append_vertex(FilamentOriginMarkerPlan& plan,
                   double x, double z,
                   const double color[4]) {
    FilamentCubeVertex vertex;
    vertex.position[0] = static_cast<float>(x);
    vertex.position[1] =
        static_cast<float>(plan.params.height_m);
    vertex.position[2] = static_cast<float>(z);
    for (int axis = 0; axis < 4; ++axis)
        vertex.color[axis] =
            static_cast<float>(color[axis]);
    plan.vertices.push_back(vertex);
}

}  // namespace

FilamentOriginMarkerPlan
build_filament_origin_marker_plan(
    size_t material_package_size,
    const FilamentOriginMarkerParams& params) {
    FilamentOriginMarkerPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentOriginMarkerCreateStep::
            kCreateVertexBuffer,
        FilamentOriginMarkerCreateStep::
            kCreateIndexBuffer,
        FilamentOriginMarkerCreateStep::kCreateInstance,
        FilamentOriginMarkerCreateStep::
            kCreateEntityTransform,
        FilamentOriginMarkerCreateStep::kCreateRenderable,
        FilamentOriginMarkerCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentOriginMarkerTeardownStep::
            kRemoveFromScene,
        FilamentOriginMarkerTeardownStep::
            kDestroyRenderable,
        FilamentOriginMarkerTeardownStep::
            kDestroyTransformEntity,
        FilamentOriginMarkerTeardownStep::
            kDestroyInstance,
        FilamentOriginMarkerTeardownStep::
            kDestroyIndexBuffer,
        FilamentOriginMarkerTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the origin marker shares "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.shaft_half_width_m) ||
        !finite_positive(params.head_half_width_m)) {
        plan.blockers.push_back(
            "origin marker shaft/head half widths must "
            "be finite and positive");
        return plan;
    }
    if (params.head_half_width_m <=
        params.shaft_half_width_m) {
        plan.blockers.push_back(
            "origin marker head must be wider than the "
            "shaft or the arrow reads as a bar");
        return plan;
    }
    if (!std::isfinite(params.shaft_tail_z_m) ||
        !std::isfinite(params.head_base_z_m) ||
        !std::isfinite(params.tip_z_m) ||
        params.shaft_tail_z_m <= params.head_base_z_m ||
        params.tip_z_m >= params.head_base_z_m) {
        plan.blockers.push_back(
            "origin marker must run tail -> head base "
            "-> tip towards -z (north); the given z "
            "order does not");
        return plan;
    }
    if (!std::isfinite(params.height_m) ||
        params.height_m < 0.0) {
        plan.blockers.push_back(
            "origin marker height must be finite and "
            "not below the ground plane");
        return plan;
    }
    // Shaft quad, CCW from above (+y normal):
    // (-hw, tail) -> (+hw, tail) -> (+hw, base) ->
    // (-hw, base).
    const double shaft = params.shaft_half_width_m;
    append_vertex(plan, -shaft, params.shaft_tail_z_m,
                  kFilamentOriginMarkerShaftColor);
    append_vertex(plan, shaft, params.shaft_tail_z_m,
                  kFilamentOriginMarkerShaftColor);
    append_vertex(plan, shaft, params.head_base_z_m,
                  kFilamentOriginMarkerShaftColor);
    append_vertex(plan, -shaft, params.head_base_z_m,
                  kFilamentOriginMarkerShaftColor);
    // Head triangle, CCW from above: tip ->
    // (-hw, base) -> (+hw, base).
    const double head = params.head_half_width_m;
    append_vertex(plan, 0.0, params.tip_z_m,
                  kFilamentOriginMarkerHeadColor);
    append_vertex(plan, -head, params.head_base_z_m,
                  kFilamentOriginMarkerHeadColor);
    append_vertex(plan, head, params.head_base_z_m,
                  kFilamentOriginMarkerHeadColor);
    plan.indices = {0, 1, 2, 0, 2, 3, 4, 5, 6};
    plan.bounding_center[1] = params.height_m;
    plan.bounding_center[2] =
        (params.shaft_tail_z_m + params.tip_z_m) / 2.0;
    plan.bounding_half_extent[0] =
        params.head_half_width_m;
    plan.bounding_half_extent[1] = 0.01;
    plan.bounding_half_extent[2] =
        (params.shaft_tail_z_m - params.tip_z_m) / 2.0;
    return plan;
}

std::string filament_origin_marker_plan_summary(
    const FilamentOriginMarkerPlan& plan) {
    if (!plan.ready()) {
        return "Filament origin-marker plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament origin-marker plan ready: north "
           "arrow at origin, tip z " +
           format_fixed2(plan.params.tip_z_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
