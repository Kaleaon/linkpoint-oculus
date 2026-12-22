// filament_corner_caps_plan.cpp — see
// filament_corner_caps_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_corner_caps_plan.h"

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

FilamentCornerCapsPlan
build_filament_corner_caps_plan(
    size_t material_package_size,
    const FilamentCornerCapsParams& params) {
    FilamentCornerCapsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentCornerCapsCreateStep::
            kCreateVertexBuffer,
        FilamentCornerCapsCreateStep::
            kCreateIndexBuffer,
        FilamentCornerCapsCreateStep::kCreateInstance,
        FilamentCornerCapsCreateStep::
            kCreateEntityTransform,
        FilamentCornerCapsCreateStep::kCreateRenderable,
        FilamentCornerCapsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentCornerCapsTeardownStep::
            kRemoveFromScene,
        FilamentCornerCapsTeardownStep::
            kDestroyRenderable,
        FilamentCornerCapsTeardownStep::
            kDestroyTransformEntity,
        FilamentCornerCapsTeardownStep::
            kDestroyInstance,
        FilamentCornerCapsTeardownStep::
            kDestroyIndexBuffer,
        FilamentCornerCapsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the corner caps share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.half_extent_m)) {
        plan.blockers.push_back(
            "corner cap half-extent must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.size_m)) {
        plan.blockers.push_back(
            "corner cap size must be finite and "
            "positive");
        return plan;
    }
    if (params.size_m >=
        2.0 * params.half_extent_m) {
        plan.blockers.push_back(
            "corner cap size must be smaller than "
            "twice the half-extent or opposite "
            "caps meet");
        return plan;
    }
    if (params.size_m <=
        kFilamentCornerPostFootprintM) {
        plan.blockers.push_back(
            "corner cap size must overhang the "
            "corner post footprint it caps");
        return plan;
    }
    if (!finite_positive(params.height_m)) {
        plan.blockers.push_back(
            "corner cap height must be finite and "
            "positive");
        return plan;
    }
    if (!finite_positive(params.base_y_m)) {
        plan.blockers.push_back(
            "corner cap base height must be finite "
            "and positive (the cap sits on the "
            "corner post top, not the ground)");
        return plan;
    }
    if (params.height_m >= params.base_y_m) {
        plan.blockers.push_back(
            "corner cap height must stay below "
            "its base height or the cap stands "
            "as tall as the post under it");
        return plan;
    }
    // Four boxes in NE / SE / SW / NW order,
    // centred atop the corner posts. Corners per
    // cap: 0..3 around the base (-x-z, +x-z,
    // +x+z, -x+z), 4..7 the same around the top;
    // the 12 triangles wind every face outwards
    // (CCW seen from outside).
    const double e = params.half_extent_m;
    const double centers[kFilamentCornerCapCount][2] = {
        {e, -e}, {e, e}, {-e, e}, {-e, -e}};
    const double half = params.size_m / 2.0;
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
    for (size_t cap = 0; cap < kFilamentCornerCapCount;
         ++cap) {
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (size_t corner = 0; corner < 8; ++corner) {
            FilamentCubeVertex vertex;
            vertex.position[0] = static_cast<float>(
                centers[cap][0] + corner_x[corner]);
            vertex.position[1] = static_cast<float>(
                params.base_y_m +
                (corner >= 4 ? params.height_m : 0.0));
            vertex.position[2] = static_cast<float>(
                centers[cap][1] + corner_z[corner]);
            for (int axis = 0; axis < 4; ++axis)
                vertex.color[axis] = static_cast<float>(
                    kFilamentCornerCapColor[axis]);
            plan.vertices.push_back(vertex);
        }
        for (uint32_t corner : faces)
            plan.indices.push_back(base + corner);
    }
    plan.bounding_center[1] =
        params.base_y_m + params.height_m / 2.0;
    plan.bounding_half_extent[0] =
        params.half_extent_m + half;
    plan.bounding_half_extent[1] =
        params.height_m / 2.0;
    plan.bounding_half_extent[2] =
        params.half_extent_m + half;
    return plan;
}

std::string filament_corner_caps_plan_summary(
    const FilamentCornerCapsPlan& plan) {
    if (!plan.ready()) {
        return "Filament corner-caps plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament corner-caps plan ready: " +
           std::to_string(kFilamentCornerCapCount) +
           " caps at +/-" +
           format_fixed2(plan.params.half_extent_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
