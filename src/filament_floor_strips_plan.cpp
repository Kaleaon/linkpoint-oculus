// filament_floor_strips_plan.cpp — see
// filament_floor_strips_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_floor_strips_plan.h"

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

FilamentFloorStripsPlan
build_filament_floor_strips_plan(
    size_t material_package_size,
    const FilamentFloorStripsParams& params) {
    FilamentFloorStripsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentFloorStripsCreateStep::
            kCreateVertexBuffer,
        FilamentFloorStripsCreateStep::
            kCreateIndexBuffer,
        FilamentFloorStripsCreateStep::kCreateInstance,
        FilamentFloorStripsCreateStep::
            kCreateEntityTransform,
        FilamentFloorStripsCreateStep::kCreateRenderable,
        FilamentFloorStripsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentFloorStripsTeardownStep::
            kRemoveFromScene,
        FilamentFloorStripsTeardownStep::
            kDestroyRenderable,
        FilamentFloorStripsTeardownStep::
            kDestroyTransformEntity,
        FilamentFloorStripsTeardownStep::
            kDestroyInstance,
        FilamentFloorStripsTeardownStep::
            kDestroyIndexBuffer,
        FilamentFloorStripsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the floor strips share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.half_extent_m)) {
        plan.blockers.push_back(
            "floor strip half-extent must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.width_m)) {
        plan.blockers.push_back(
            "floor strip width must be finite and "
            "positive");
        return plan;
    }
    if (params.width_m >=
        2.0 * params.half_extent_m) {
        plan.blockers.push_back(
            "floor strip width must be smaller than "
            "twice the half-extent or opposite "
            "strips meet");
        return plan;
    }
    if (!finite_positive(params.height_m)) {
        plan.blockers.push_back(
            "floor strip height must be finite and "
            "positive");
        return plan;
    }
    if (params.height_m >=
        kFilamentFloorStripMaxHeightM) {
        plan.blockers.push_back(
            "floor strip height must stay below the "
            "origin marker height or the strip "
            "draws over the marker");
        return plan;
    }
    // Four flat quads in north / east / south /
    // west order. Each spans corner to corner
    // (2 * half-extent + strip width) centred on
    // its edge, so the ends meet / overlap at the
    // corners. Corners per strip in the XZ plane:
    // 0..3 as (-x-z, +x-z, +x+z, -x+z) around the
    // strip centre; indices (0, 2, 1) and (0, 3, 2)
    // wind both triangles CCW seen from above
    // (+y normal).
    const double e = params.half_extent_m;
    const double half_length =
        e + params.width_m / 2.0;
    const double half_width = params.width_m / 2.0;
    // Centre and half-extents per strip; north and
    // south run along x, east and west along z.
    const double centers[kFilamentFloorStripCount][2] = {
        {0.0, -e}, {e, 0.0}, {0.0, e}, {-e, 0.0}};
    const double halves[kFilamentFloorStripCount][2] = {
        {half_length, half_width},
        {half_width, half_length},
        {half_length, half_width},
        {half_width, half_length}};
    const double corner_sign[4][2] = {
        {-1.0, -1.0}, {1.0, -1.0},
        {1.0, 1.0},   {-1.0, 1.0}};
    const uint32_t faces[6] = {0, 2, 1, 0, 3, 2};
    for (size_t strip = 0;
         strip < kFilamentFloorStripCount; ++strip) {
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (size_t corner = 0; corner < 4; ++corner) {
            FilamentCubeVertex vertex;
            vertex.position[0] = static_cast<float>(
                centers[strip][0] +
                corner_sign[corner][0] *
                    halves[strip][0]);
            vertex.position[1] =
                static_cast<float>(params.height_m);
            vertex.position[2] = static_cast<float>(
                centers[strip][1] +
                corner_sign[corner][1] *
                    halves[strip][1]);
            for (int axis = 0; axis < 4; ++axis)
                vertex.color[axis] = static_cast<float>(
                    kFilamentFloorStripColor[axis]);
            plan.vertices.push_back(vertex);
        }
        for (uint32_t corner : faces)
            plan.indices.push_back(base + corner);
    }
    plan.bounding_center[1] = params.height_m;
    plan.bounding_half_extent[0] =
        std::max(half_length, e + half_width);
    // Flat quad: a small y half-extent, like the
    // origin marker and distance rings, so the
    // bounds are not degenerate.
    plan.bounding_half_extent[1] = 0.01;
    plan.bounding_half_extent[2] =
        std::max(half_length, e + half_width);
    return plan;
}

std::string filament_floor_strips_plan_summary(
    const FilamentFloorStripsPlan& plan) {
    if (!plan.ready()) {
        return "Filament floor-strips plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament floor-strips plan ready: " +
           std::to_string(kFilamentFloorStripCount) +
           " strips at +/-" +
           format_fixed2(plan.params.half_extent_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
