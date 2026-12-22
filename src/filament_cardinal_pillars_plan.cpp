// filament_cardinal_pillars_plan.cpp — see
// filament_cardinal_pillars_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_cardinal_pillars_plan.h"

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

FilamentCardinalPillarsPlan
build_filament_cardinal_pillars_plan(
    size_t material_package_size,
    const FilamentCardinalPillarsParams& params) {
    FilamentCardinalPillarsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentCardinalPillarsCreateStep::
            kCreateVertexBuffer,
        FilamentCardinalPillarsCreateStep::
            kCreateIndexBuffer,
        FilamentCardinalPillarsCreateStep::
            kCreateInstance,
        FilamentCardinalPillarsCreateStep::
            kCreateEntityTransform,
        FilamentCardinalPillarsCreateStep::
            kCreateRenderable,
        FilamentCardinalPillarsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentCardinalPillarsTeardownStep::
            kRemoveFromScene,
        FilamentCardinalPillarsTeardownStep::
            kDestroyRenderable,
        FilamentCardinalPillarsTeardownStep::
            kDestroyTransformEntity,
        FilamentCardinalPillarsTeardownStep::
            kDestroyInstance,
        FilamentCardinalPillarsTeardownStep::
            kDestroyIndexBuffer,
        FilamentCardinalPillarsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the cardinal pillars share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.distance_m)) {
        plan.blockers.push_back(
            "cardinal pillar distance must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.footprint_m)) {
        plan.blockers.push_back(
            "cardinal pillar footprint must be finite "
            "and positive");
        return plan;
    }
    if (params.footprint_m >= params.distance_m) {
        plan.blockers.push_back(
            "cardinal pillar footprint must be smaller "
            "than the distance or a pillar swallows "
            "the origin");
        return plan;
    }
    if (!finite_positive(params.height_m)) {
        plan.blockers.push_back(
            "cardinal pillar height must be finite and "
            "positive");
        return plan;
    }
    if (!std::isfinite(params.base_y_m) ||
        params.base_y_m < 0.0) {
        plan.blockers.push_back(
            "cardinal pillar base must be finite and "
            "not below the ground plane");
        return plan;
    }
    // Four boxes in north / east / south / west
    // order. Corners per pillar: 0..3 around the
    // base (-x-z, +x-z, +x+z, -x+z), 4..7 the same
    // around the top; the 12 triangles wind every
    // face outwards (CCW seen from outside).
    const double centers[kFilamentCardinalPillarCount]
                        [2] = {
                            {0.0, -params.distance_m},
                            {params.distance_m, 0.0},
                            {0.0, params.distance_m},
                            {-params.distance_m, 0.0}};
    const double* const colors
        [kFilamentCardinalPillarCount] = {
            kFilamentCardinalPillarNorthColor,
            kFilamentCardinalPillarEastColor,
            kFilamentCardinalPillarSouthColor,
            kFilamentCardinalPillarWestColor};
    const double half = params.footprint_m / 2.0;
    const double corner_x[8] = {-half, half, half, -half,
                                -half, half, half, -half};
    const double corner_z[8] = {-half, -half, half, half,
                                -half, -half, half, half};
    const uint32_t faces[36] = {
        0, 1, 2, 0, 2, 3,  // bottom (-y)
        4, 6, 5, 4, 7, 6,  // top (+y)
        0, 4, 5, 0, 5, 1,  // north face (-z)
        3, 2, 6, 3, 6, 7,  // south face (+z)
        0, 3, 7, 0, 7, 4,  // west face (-x)
        1, 5, 6, 1, 6, 2,  // east face (+x)
    };
    for (size_t pillar = 0;
         pillar < kFilamentCardinalPillarCount;
         ++pillar) {
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (size_t corner = 0; corner < 8; ++corner) {
            FilamentCubeVertex vertex;
            vertex.position[0] = static_cast<float>(
                centers[pillar][0] + corner_x[corner]);
            vertex.position[1] = static_cast<float>(
                params.base_y_m +
                (corner >= 4 ? params.height_m : 0.0));
            vertex.position[2] = static_cast<float>(
                centers[pillar][1] + corner_z[corner]);
            for (int axis = 0; axis < 4; ++axis)
                vertex.color[axis] = static_cast<float>(
                    colors[pillar][axis]);
            plan.vertices.push_back(vertex);
        }
        for (uint32_t corner : faces)
            plan.indices.push_back(base + corner);
    }
    plan.bounding_center[1] =
        params.base_y_m + params.height_m / 2.0;
    plan.bounding_half_extent[0] =
        params.distance_m + half;
    plan.bounding_half_extent[1] =
        params.height_m / 2.0;
    plan.bounding_half_extent[2] =
        params.distance_m + half;
    return plan;
}

std::string filament_cardinal_pillars_plan_summary(
    const FilamentCardinalPillarsPlan& plan) {
    if (!plan.ready()) {
        return "Filament cardinal-pillars plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament cardinal-pillars plan ready: " +
           std::to_string(kFilamentCardinalPillarCount) +
           " pillars at " +
           format_fixed2(plan.params.distance_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
