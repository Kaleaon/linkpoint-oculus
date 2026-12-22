// filament_edge_rails_plan.cpp — see
// filament_edge_rails_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_edge_rails_plan.h"

#include <algorithm>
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

}  // namespace

FilamentEdgeRailsPlan build_filament_edge_rails_plan(
    size_t material_package_size,
    const FilamentEdgeRailsParams& params) {
    FilamentEdgeRailsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentEdgeRailsCreateStep::
            kCreateVertexBuffer,
        FilamentEdgeRailsCreateStep::
            kCreateIndexBuffer,
        FilamentEdgeRailsCreateStep::kCreateInstance,
        FilamentEdgeRailsCreateStep::
            kCreateEntityTransform,
        FilamentEdgeRailsCreateStep::kCreateRenderable,
        FilamentEdgeRailsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentEdgeRailsTeardownStep::
            kRemoveFromScene,
        FilamentEdgeRailsTeardownStep::
            kDestroyRenderable,
        FilamentEdgeRailsTeardownStep::
            kDestroyTransformEntity,
        FilamentEdgeRailsTeardownStep::
            kDestroyInstance,
        FilamentEdgeRailsTeardownStep::
            kDestroyIndexBuffer,
        FilamentEdgeRailsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the edge rails share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.half_extent_m)) {
        plan.blockers.push_back(
            "edge rail half-extent must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.width_m)) {
        plan.blockers.push_back(
            "edge rail width must be finite and "
            "positive");
        return plan;
    }
    if (params.width_m >=
        2.0 * params.half_extent_m) {
        plan.blockers.push_back(
            "edge rail width must be smaller than "
            "twice the half-extent or opposite "
            "rails meet");
        return plan;
    }
    if (!finite_positive(params.height_m)) {
        plan.blockers.push_back(
            "edge rail height must be finite and "
            "positive");
        return plan;
    }
    if (!finite_positive(params.top_y_m)) {
        plan.blockers.push_back(
            "edge rail top must be finite and "
            "positive");
        return plan;
    }
    if (params.height_m > params.top_y_m) {
        plan.blockers.push_back(
            "edge rail height must not exceed its "
            "top or the rail sinks below the "
            "ground plane");
        return plan;
    }
    // Four boxes in north / east / south / west
    // order. Each spans corner to corner (2 *
    // half-extent + corner-post footprint) centred
    // on its edge, so the ends meet / overlap the
    // posts. Corners per rail: 0..3 around the
    // bottom (-x-z, +x-z, +x+z, -x+z), 4..7 the
    // same around the top; the 12 triangles wind
    // every face outwards (CCW seen from outside).
    const double e = params.half_extent_m;
    const double half_span =
        e + kFilamentCornerPostFootprintM / 2.0;
    const double half_width = params.width_m / 2.0;
    const double half_height = params.height_m / 2.0;
    const double center_y =
        params.top_y_m - half_height;
    // Centre and half-extents per rail; north and
    // south run along x, east and west along z.
    const double centers[kFilamentEdgeRailCount][3] = {
        {0.0, center_y, -e},
        {e, center_y, 0.0},
        {0.0, center_y, e},
        {-e, center_y, 0.0}};
    const double halves[kFilamentEdgeRailCount][3] = {
        {half_span, half_height, half_width},
        {half_width, half_height, half_span},
        {half_span, half_height, half_width},
        {half_width, half_height, half_span}};
    const double corner_sign[8][3] = {
        {-1.0, -1.0, -1.0}, {1.0, -1.0, -1.0},
        {1.0, -1.0, 1.0},   {-1.0, -1.0, 1.0},
        {-1.0, 1.0, -1.0},  {1.0, 1.0, -1.0},
        {1.0, 1.0, 1.0},    {-1.0, 1.0, 1.0}};
    const uint32_t faces[36] = {
        0, 1, 2, 0, 2, 3,  // bottom (-y)
        4, 6, 5, 4, 7, 6,  // top (+y)
        0, 4, 5, 0, 5, 1,  // north face (-z)
        3, 2, 6, 3, 6, 7,  // south face (+z)
        0, 3, 7, 0, 7, 4,  // west face (-x)
        1, 5, 6, 1, 6, 2,  // east face (+x)
    };
    for (size_t rail = 0; rail < kFilamentEdgeRailCount;
         ++rail) {
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (size_t corner = 0; corner < 8; ++corner) {
            FilamentCubeVertex vertex;
            for (int axis = 0; axis < 3; ++axis)
                vertex.position[axis] =
                    static_cast<float>(
                        centers[rail][axis] +
                        corner_sign[corner][axis] *
                            halves[rail][axis]);
            for (int axis = 0; axis < 4; ++axis)
                vertex.color[axis] = static_cast<float>(
                    kFilamentEdgeRailColor[axis]);
            plan.vertices.push_back(vertex);
        }
        for (uint32_t corner : faces)
            plan.indices.push_back(base + corner);
    }
    plan.bounding_center[1] = center_y;
    plan.bounding_half_extent[0] =
        std::max(half_span, e + half_width);
    plan.bounding_half_extent[1] = half_height;
    plan.bounding_half_extent[2] =
        std::max(half_span, e + half_width);
    return plan;
}

std::string filament_edge_rails_plan_summary(
    const FilamentEdgeRailsPlan& plan) {
    if (!plan.ready()) {
        return "Filament edge-rails plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament edge-rails plan ready: " +
           std::to_string(kFilamentEdgeRailCount) +
           " rails at +/-" +
           format_fixed2(plan.params.half_extent_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
