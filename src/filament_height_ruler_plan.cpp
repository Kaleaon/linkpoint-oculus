// filament_height_ruler_plan.cpp — see
// filament_height_ruler_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_height_ruler_plan.h"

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

FilamentHeightRulerPlan
build_filament_height_ruler_plan(
    size_t material_package_size,
    const FilamentHeightRulerParams& params) {
    FilamentHeightRulerPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentHeightRulerCreateStep::
            kCreateVertexBuffer,
        FilamentHeightRulerCreateStep::
            kCreateIndexBuffer,
        FilamentHeightRulerCreateStep::kCreateInstance,
        FilamentHeightRulerCreateStep::
            kCreateEntityTransform,
        FilamentHeightRulerCreateStep::
            kCreateRenderable,
        FilamentHeightRulerCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentHeightRulerTeardownStep::
            kRemoveFromScene,
        FilamentHeightRulerTeardownStep::
            kDestroyRenderable,
        FilamentHeightRulerTeardownStep::
            kDestroyTransformEntity,
        FilamentHeightRulerTeardownStep::
            kDestroyInstance,
        FilamentHeightRulerTeardownStep::
            kDestroyIndexBuffer,
        FilamentHeightRulerTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the height ruler shares "
            "that material and cannot be created");
        return plan;
    }
    if (!std::isfinite(params.center_x_m) ||
        !std::isfinite(params.center_z_m)) {
        plan.blockers.push_back(
            "height ruler centre must be finite");
        return plan;
    }
    if (!finite_positive(params.footprint_m)) {
        plan.blockers.push_back(
            "height ruler footprint must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.band_height_m)) {
        plan.blockers.push_back(
            "height ruler band height must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.total_height_m)) {
        plan.blockers.push_back(
            "height ruler total height must be finite "
            "and positive");
        return plan;
    }
    const double ratio =
        params.total_height_m / params.band_height_m;
    const double rounded = std::round(ratio);
    if (std::fabs(ratio - rounded) > 1e-9) {
        plan.blockers.push_back(
            "height ruler total height must be an "
            "integer multiple of the band height or "
            "the top band is a lie");
        return plan;
    }
    if (rounded <
            static_cast<double>(
                kFilamentHeightRulerMinBandCount) ||
        rounded >
            static_cast<double>(
                kFilamentHeightRulerMaxBandCount)) {
        plan.blockers.push_back(
            "height ruler band count must be between " +
            std::to_string(
                kFilamentHeightRulerMinBandCount) +
            " and " +
            std::to_string(
                kFilamentHeightRulerMaxBandCount));
        return plan;
    }
    const size_t band_count =
        static_cast<size_t>(rounded);
    if (!std::isfinite(params.base_y_m) ||
        params.base_y_m < 0.0) {
        plan.blockers.push_back(
            "height ruler base must be finite and "
            "not below the ground plane");
        return plan;
    }
    if (!std::isfinite(params.accent_base_m)) {
        plan.blockers.push_back(
            "height ruler accent height must be "
            "finite");
        return plan;
    }
    const double accent_ratio =
        params.accent_base_m / params.band_height_m;
    const double accent_rounded =
        std::round(accent_ratio);
    if (std::fabs(accent_ratio - accent_rounded) >
        1e-9) {
        plan.blockers.push_back(
            "height ruler accent height must sit on "
            "a band boundary");
        return plan;
    }
    if (accent_rounded < 0.0 ||
        accent_rounded >= rounded) {
        plan.blockers.push_back(
            "height ruler accent height must have a "
            "band above it below the total height");
        return plan;
    }
    const size_t accent_band =
        static_cast<size_t>(accent_rounded);
    const double half = params.footprint_m / 2.0;
    if (std::fabs(params.center_x_m) + half >
            kFilamentGroundGridExtentM ||
        std::fabs(params.center_z_m) + half >
            kFilamentGroundGridExtentM) {
        plan.blockers.push_back(
            "height ruler footprint must stay inside "
            "the +/-8 m grid");
        return plan;
    }
    // Panel footprint: its width about its centre x,
    // a small depth allowance about its centre z
    // (header). Box overlap in XZ refuses.
    const double panel_half_width =
        kFilamentPanelWidthM / 2.0;
    if (params.center_x_m + half >
            kFilamentPanelCenterXr[0] -
                panel_half_width &&
        params.center_x_m - half <
            kFilamentPanelCenterXr[0] +
                panel_half_width &&
        params.center_z_m + half >
            kFilamentPanelCenterXr[2] -
                kFilamentHeightRulerPanelHalfDepthM &&
        params.center_z_m - half <
            kFilamentPanelCenterXr[2] +
                kFilamentHeightRulerPanelHalfDepthM) {
        plan.blockers.push_back(
            "height ruler must not stand inside the "
            "panel footprint");
        return plan;
    }
    // Cube swept footprint: the spike cube spins
    // about the vertical through its centre, so its
    // corners sweep a circle of half-diagonal radius
    // about the XR centre derived from the default
    // SceneConfig (xr = (-sl_y, sl_z, -sl_x)).
    const SceneConfig scene;
    const double cube_x = -scene.cube_centre[1];
    const double cube_z = -scene.cube_centre[0];
    const double swept_radius =
        scene.cube_size / std::sqrt(2.0);
    const double closest_x = std::clamp(
        cube_x, params.center_x_m - half,
        params.center_x_m + half);
    const double closest_z = std::clamp(
        cube_z, params.center_z_m - half,
        params.center_z_m + half);
    const double dx = cube_x - closest_x;
    const double dz = cube_z - closest_z;
    if (dx * dx + dz * dz <
        swept_radius * swept_radius) {
        plan.blockers.push_back(
            "height ruler must not stand inside the "
            "spinning cube's swept footprint");
        return plan;
    }
    // Stacked bands, bottom first. Corners per band:
    // 0..3 around the band base (-x-z, +x-z, +x+z,
    // -x+z), 4..7 the same around the band top; the
    // 12 triangles wind every face outwards (CCW
    // seen from outside).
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
    for (size_t band = 0; band < band_count; ++band) {
        const double* color =
            band == accent_band
                ? kFilamentHeightRulerAccentColor
                : (band % 2 == 0
                       ? kFilamentHeightRulerEvenColor
                       : kFilamentHeightRulerOddColor);
        const double band_base =
            params.base_y_m +
            static_cast<double>(band) *
                params.band_height_m;
        const uint32_t base = static_cast<uint32_t>(
            plan.vertices.size());
        for (size_t corner = 0; corner < 8; ++corner) {
            FilamentCubeVertex vertex;
            vertex.position[0] = static_cast<float>(
                params.center_x_m + corner_x[corner]);
            vertex.position[1] = static_cast<float>(
                band_base +
                (corner >= 4 ? params.band_height_m
                             : 0.0));
            vertex.position[2] = static_cast<float>(
                params.center_z_m + corner_z[corner]);
            for (int axis = 0; axis < 4; ++axis)
                vertex.color[axis] =
                    static_cast<float>(color[axis]);
            plan.vertices.push_back(vertex);
        }
        for (uint32_t corner : faces)
            plan.indices.push_back(base + corner);
    }
    plan.band_count = band_count;
    plan.accent_band_index = accent_band;
    plan.bounding_center[0] = params.center_x_m;
    plan.bounding_center[1] =
        params.base_y_m + params.total_height_m / 2.0;
    plan.bounding_center[2] = params.center_z_m;
    plan.bounding_half_extent[0] = half;
    plan.bounding_half_extent[1] =
        params.total_height_m / 2.0;
    plan.bounding_half_extent[2] = half;
    return plan;
}

std::string filament_height_ruler_plan_summary(
    const FilamentHeightRulerPlan& plan) {
    if (!plan.ready()) {
        return "Filament height-ruler plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament height-ruler plan ready: " +
           std::to_string(plan.band_count) +
           " bands of " +
           format_fixed2(plan.params.band_height_m) +
           " m to " +
           format_fixed2(plan.params.total_height_m) +
           " m at (" +
           format_fixed2(plan.params.center_x_m) +
           ", " +
           format_fixed2(plan.params.center_z_m) +
           "), shared cube material, in scene";
}

}  // namespace lpoculus
