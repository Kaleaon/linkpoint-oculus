// filament_distance_rings_plan.cpp — see
// filament_distance_rings_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_distance_rings_plan.h"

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

FilamentDistanceRingsPlan
build_filament_distance_rings_plan(
    size_t material_package_size,
    const FilamentDistanceRingsParams& params) {
    FilamentDistanceRingsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentDistanceRingsCreateStep::
            kCreateVertexBuffer,
        FilamentDistanceRingsCreateStep::
            kCreateIndexBuffer,
        FilamentDistanceRingsCreateStep::kCreateInstance,
        FilamentDistanceRingsCreateStep::
            kCreateEntityTransform,
        FilamentDistanceRingsCreateStep::kCreateRenderable,
        FilamentDistanceRingsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentDistanceRingsTeardownStep::
            kRemoveFromScene,
        FilamentDistanceRingsTeardownStep::
            kDestroyRenderable,
        FilamentDistanceRingsTeardownStep::
            kDestroyTransformEntity,
        FilamentDistanceRingsTeardownStep::
            kDestroyInstance,
        FilamentDistanceRingsTeardownStep::
            kDestroyIndexBuffer,
        FilamentDistanceRingsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the distance rings share "
            "that material and cannot be created");
        return plan;
    }
    if (params.radii_m.empty()) {
        plan.blockers.push_back(
            "distance rings need at least one radius");
        return plan;
    }
    for (double radius : params.radii_m) {
        if (!finite_positive(radius)) {
            plan.blockers.push_back(
                "distance ring radii must be finite and "
                "positive");
            return plan;
        }
    }
    for (size_t ring = 1; ring < params.radii_m.size();
         ++ring) {
        if (params.radii_m[ring] <=
            params.radii_m[ring - 1]) {
            plan.blockers.push_back(
                "distance ring radii must strictly "
                "increase outwards");
            return plan;
        }
    }
    if (!finite_positive(params.width_m)) {
        plan.blockers.push_back(
            "distance ring width must be finite and "
            "positive");
        return plan;
    }
    if (params.width_m >= params.radii_m.front()) {
        plan.blockers.push_back(
            "distance ring width must be smaller than "
            "the smallest radius or the innermost ring "
            "swallows the origin");
        return plan;
    }
    for (size_t ring = 1; ring < params.radii_m.size();
         ++ring) {
        if (params.radii_m[ring] -
                params.radii_m[ring - 1] <=
            params.width_m) {
            plan.blockers.push_back(
                "adjacent distance rings must not "
                "overlap; their radii are closer than "
                "the strip width");
            return plan;
        }
    }
    if (params.segments <
        kFilamentDistanceRingMinSegments) {
        plan.blockers.push_back(
            "distance ring segment count is too low "
            "to read as a ring");
        return plan;
    }
    if (!std::isfinite(params.height_m) ||
        params.height_m < 0.0) {
        plan.blockers.push_back(
            "distance ring height must be finite and "
            "not below the ground plane");
        return plan;
    }
    // Annulus strips in the XZ plane, ring by ring:
    // per segment an inner then an outer vertex at
    // angle theta (x = cos, z = sin), the teleport
    // marker ring's layout. Indices wind each quad
    // so the top face normal is +y (CCW from above).
    const size_t ring_count = params.radii_m.size();
    for (size_t ring = 0; ring < ring_count; ++ring) {
        const double radius = params.radii_m[ring];
        const double inner_radius =
            radius - params.width_m / 2.0;
        const double outer_radius =
            radius + params.width_m / 2.0;
        // Muted blue-grey, brightening outwards; a
        // lone ring takes the inner colour.
        const double blend =
            ring_count > 1
                ? static_cast<double>(ring) /
                      static_cast<double>(ring_count - 1)
                : 0.0;
        double color[4];
        for (int axis = 0; axis < 4; ++axis)
            color[axis] =
                kFilamentDistanceRingInnerColor[axis] +
                blend *
                    (kFilamentDistanceRingOuterColor[axis] -
                     kFilamentDistanceRingInnerColor[axis]);
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (size_t segment = 0;
             segment < params.segments; ++segment) {
            const double theta =
                2.0 * kPi *
                static_cast<double>(segment) /
                static_cast<double>(params.segments);
            const double c = std::cos(theta);
            const double s = std::sin(theta);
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
                        static_cast<float>(color[axis]);
                plan.vertices.push_back(vertex);
            }
            const uint32_t inner_i =
                base + static_cast<uint32_t>(segment * 2);
            const uint32_t outer_i = inner_i + 1;
            const uint32_t inner_next =
                base +
                static_cast<uint32_t>(
                    ((segment + 1) % params.segments) * 2);
            const uint32_t outer_next = inner_next + 1;
            plan.indices.push_back(inner_i);
            plan.indices.push_back(inner_next);
            plan.indices.push_back(outer_next);
            plan.indices.push_back(inner_i);
            plan.indices.push_back(outer_next);
            plan.indices.push_back(outer_i);
        }
    }
    const double outer_edge =
        params.radii_m.back() + params.width_m / 2.0;
    plan.bounding_center[1] = params.height_m;
    plan.bounding_half_extent[0] = outer_edge;
    plan.bounding_half_extent[1] = 0.01;
    plan.bounding_half_extent[2] = outer_edge;
    return plan;
}

std::string filament_distance_rings_plan_summary(
    const FilamentDistanceRingsPlan& plan) {
    if (!plan.ready()) {
        return "Filament distance-rings plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    std::string radii;
    for (size_t ring = 0;
         ring < plan.params.radii_m.size(); ++ring) {
        if (ring > 0) radii += "/";
        radii += format_fixed2(plan.params.radii_m[ring]);
    }
    return "Filament distance-rings plan ready: " +
           std::to_string(plan.params.radii_m.size()) +
           " rings at " + radii +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
