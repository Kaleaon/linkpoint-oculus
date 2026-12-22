// filament_teleport_range_ring_plan.cpp — see
// filament_teleport_range_ring_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_teleport_range_ring_plan.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {
namespace {

constexpr double kPi = 3.14159265358979323846;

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

FilamentTeleportRangeRingPlan
build_filament_teleport_range_ring_plan(
    size_t material_package_size,
    const FilamentTeleportRangeRingParams& params) {
    FilamentTeleportRangeRingPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentTeleportRangeRingCreateStep::
            kCreateVertexBuffer,
        FilamentTeleportRangeRingCreateStep::
            kCreateIndexBuffer,
        FilamentTeleportRangeRingCreateStep::
            kCreateInstance,
        FilamentTeleportRangeRingCreateStep::
            kCreateEntityTransform,
        FilamentTeleportRangeRingCreateStep::
            kCreateRenderable,
        FilamentTeleportRangeRingCreateStep::
            kAddToScene};
    plan.teardown_order = {
        FilamentTeleportRangeRingTeardownStep::
            kRemoveFromScene,
        FilamentTeleportRangeRingTeardownStep::
            kDestroyRenderable,
        FilamentTeleportRangeRingTeardownStep::
            kDestroyTransformEntity,
        FilamentTeleportRangeRingTeardownStep::
            kDestroyInstance,
        FilamentTeleportRangeRingTeardownStep::
            kDestroyIndexBuffer,
        FilamentTeleportRangeRingTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the teleport range ring "
            "shares that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.radius_m)) {
        plan.blockers.push_back(
            "teleport range ring radius must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.width_m)) {
        plan.blockers.push_back(
            "teleport range ring strip width must be "
            "finite and positive");
        return plan;
    }
    if (params.width_m >= params.radius_m) {
        plan.blockers.push_back(
            "teleport range ring strip width must be "
            "smaller than the radius or the ring "
            "swallows the origin");
        return plan;
    }
    if (!finite_positive(params.height_m)) {
        plan.blockers.push_back(
            "teleport range ring height must be finite "
            "and positive");
        return plan;
    }
    if (params.height_m >=
        kFilamentTeleportRangeRingMaxHeightM) {
        plan.blockers.push_back(
            "teleport range ring height must stay below "
            "the origin marker height or the ring "
            "draws over the marker");
        return plan;
    }
    if (params.segments <
        kFilamentTeleportRangeRingMinSegments) {
        plan.blockers.push_back(
            "teleport range ring segment count is too "
            "low to read as a ring");
        return plan;
    }
    if (params.segments % 2 != 0) {
        plan.blockers.push_back(
            "teleport range ring segment count must be "
            "even or the dashes cannot alternate "
            "evenly around the circle");
        return plan;
    }
    // Dashed annulus in the XZ plane: alternate
    // segments present, each present segment its own
    // quad (inner/outer at theta, inner/outer at
    // theta_next; x = cos, z = sin, the distance
    // rings' layout). Indices wind each quad so the
    // top face normal is +y (CCW from above).
    const double inner_radius =
        params.radius_m - params.width_m / 2.0;
    const double outer_radius =
        params.radius_m + params.width_m / 2.0;
    for (size_t segment = 0; segment < params.segments;
         segment += 2) {
        const double theta =
            2.0 * kPi * static_cast<double>(segment) /
            static_cast<double>(params.segments);
        const double theta_next =
            2.0 * kPi *
            static_cast<double>(segment + 1) /
            static_cast<double>(params.segments);
        const double angles[2] = {theta, theta_next};
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (double angle : angles) {
            const double c = std::cos(angle);
            const double s = std::sin(angle);
            for (double edge :
                 {inner_radius, outer_radius}) {
                FilamentCubeVertex vertex;
                vertex.position[0] =
                    static_cast<float>(c * edge);
                vertex.position[1] =
                    static_cast<float>(params.height_m);
                vertex.position[2] =
                    static_cast<float>(s * edge);
                for (int axis = 0; axis < 4; ++axis)
                    vertex.color[axis] =
                        static_cast<float>(
                            kFilamentTeleportRangeRingColor
                                [axis]);
                plan.vertices.push_back(vertex);
            }
        }
        // Corners: 0 inner, 1 outer, 2 inner_next,
        // 3 outer_next.
        plan.indices.push_back(base + 0);
        plan.indices.push_back(base + 2);
        plan.indices.push_back(base + 3);
        plan.indices.push_back(base + 0);
        plan.indices.push_back(base + 3);
        plan.indices.push_back(base + 1);
    }
    plan.bounding_center[1] = params.height_m;
    plan.bounding_half_extent[0] = outer_radius;
    // Flat ring: a small y half-extent, like the
    // origin marker and distance rings, so the
    // bounds are not degenerate.
    plan.bounding_half_extent[1] = 0.01;
    plan.bounding_half_extent[2] = outer_radius;
    return plan;
}

std::string filament_teleport_range_ring_plan_summary(
    const FilamentTeleportRangeRingPlan& plan) {
    if (!plan.ready()) {
        return "Filament teleport-range-ring plan "
               "blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament teleport-range-ring plan ready: " +
           std::to_string(plan.params.segments / 2) +
           " dashes at " +
           format_fixed2(plan.params.radius_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
