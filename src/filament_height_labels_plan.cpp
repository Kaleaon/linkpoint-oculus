// filament_height_labels_plan.cpp — see
// filament_height_labels_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_height_labels_plan.h"

#include <algorithm>
#include <cmath>

#include "linkpoint_oculus/filament_ground_grid_plan.h"
#include "linkpoint_oculus/filament_panel_plan.h"

namespace lpoculus {
namespace {

bool finite_positive(double value) {
    return std::isfinite(value) && value > 0.0;
}

bool on_band_boundary(double height_m) {
    const double ratio =
        height_m / kFilamentHeightRulerBandHeightM;
    return std::fabs(ratio - std::round(ratio)) <=
           1e-9;
}

}  // namespace

FilamentHeightLabelsPlan
build_filament_height_labels_plan(
    size_t material_package_size,
    const FilamentHeightLabelsParams& params) {
    FilamentHeightLabelsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentHeightLabelsCreateStep::
            kCreateVertexBuffer,
        FilamentHeightLabelsCreateStep::
            kCreateIndexBuffer,
        FilamentHeightLabelsCreateStep::kCreateInstance,
        FilamentHeightLabelsCreateStep::
            kCreateEntityTransform,
        FilamentHeightLabelsCreateStep::
            kCreateRenderable,
        FilamentHeightLabelsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentHeightLabelsTeardownStep::
            kRemoveFromScene,
        FilamentHeightLabelsTeardownStep::
            kDestroyRenderable,
        FilamentHeightLabelsTeardownStep::
            kDestroyTransformEntity,
        FilamentHeightLabelsTeardownStep::
            kDestroyInstance,
        FilamentHeightLabelsTeardownStep::
            kDestroyIndexBuffer,
        FilamentHeightLabelsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the height labels share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.pixel_m)) {
        plan.blockers.push_back(
            "height label pixel size must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.gap_m)) {
        plan.blockers.push_back(
            "height label gap east of the pole must "
            "be finite and positive or the label "
            "crosses the pole footprint");
        return plan;
    }
    if (!std::isfinite(params.one_center_y_m) ||
        !std::isfinite(params.two_top_y_m)) {
        plan.blockers.push_back(
            "height label heights must be finite");
        return plan;
    }
    if (!on_band_boundary(params.one_center_y_m) ||
        !on_band_boundary(params.two_top_y_m)) {
        plan.blockers.push_back(
            "height label heights must sit on band "
            "boundaries or they name a height the "
            "bands do not mark");
        return plan;
    }
    const double half_height = 3.5 * params.pixel_m;
    const double one_bottom =
        params.one_center_y_m - half_height;
    const double one_top =
        params.one_center_y_m + half_height;
    const double two_bottom =
        params.two_top_y_m - 7.0 * params.pixel_m;
    const double two_top = params.two_top_y_m;
    if (one_bottom < 0.0 || two_bottom < 0.0) {
        plan.blockers.push_back(
            "height labels must not reach below the "
            "ground plane");
        return plan;
    }
    if (one_top > kFilamentHeightRulerTotalHeightM ||
        two_top > kFilamentHeightRulerTotalHeightM) {
        plan.blockers.push_back(
            "height labels must not reach above the "
            "pole top");
        return plan;
    }
    if (two_bottom <= one_top) {
        plan.blockers.push_back(
            "height labels must not overlap each "
            "other");
        return plan;
    }
    for (size_t label = 0;
         label < kFilamentHeightLabelCount; ++label) {
        for (const char* p =
                 kFilamentHeightLabelTexts[label];
             *p != '\0'; ++p) {
            if (!filament_panel_glyph_supported(*p)) {
                plan.blockers.push_back(
                    "height label digit has no "
                    "built-in glyph");
                return plan;
            }
        }
    }
    const double left_x =
        kFilamentHeightRulerCenterXM +
        kFilamentHeightRulerFootprintM / 2.0 +
        params.gap_m;
    const double width = 5.0 * params.pixel_m;
    const double right_x = left_x + width;
    const double plane_z = kFilamentHeightLabelPlaneZM;
    if (right_x > kFilamentGroundGridExtentM ||
        std::fabs(plane_z) > kFilamentGroundGridExtentM) {
        plan.blockers.push_back(
            "height labels must stay inside the "
            "+/-8 m grid");
        return plan;
    }
    // Panel footprint: its width about its centre x,
    // a small depth allowance about its centre z
    // (the height ruler's allowance). The label is
    // a segment in XZ; overlap refuses.
    const double panel_half_width =
        kFilamentPanelWidthM / 2.0;
    if (right_x >
            kFilamentPanelCenterXr[0] -
                panel_half_width &&
        left_x <
            kFilamentPanelCenterXr[0] +
                panel_half_width &&
        plane_z >
            kFilamentPanelCenterXr[2] -
                kFilamentHeightRulerPanelHalfDepthM &&
        plane_z <
            kFilamentPanelCenterXr[2] +
                kFilamentHeightRulerPanelHalfDepthM) {
        plan.blockers.push_back(
            "height labels must not stand inside the "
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
    const double closest_x =
        std::clamp(cube_x, left_x, right_x);
    const double dx = cube_x - closest_x;
    const double dz = cube_z - plane_z;
    if (dx * dx + dz * dz <
        swept_radius * swept_radius) {
        plan.blockers.push_back(
            "height labels must not stand inside the "
            "spinning cube's swept footprint");
        return plan;
    }
    // Flat vertical glyph quads east of the pole,
    // facing the origin: glyph top toward +y,
    // left-to-right toward +x (header). Row 0 is
    // the top row; each pixel quad's corners run
    // BL / BR / TR / TL and wind CCW from the
    // front (+z normal).
    const double label_tops[kFilamentHeightLabelCount] =
        {one_top, two_top};
    for (size_t label = 0;
         label < kFilamentHeightLabelCount; ++label) {
        const char* text =
            kFilamentHeightLabelTexts[label];
        size_t quads = 0;
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (!filament_panel_glyph_pixel(
                        text[0], col, row))
                    continue;
                const double x =
                    left_x + static_cast<double>(col) *
                                 params.pixel_m;
                const double y_top =
                    label_tops[label] -
                    static_cast<double>(row) *
                        params.pixel_m;
                const double y_bottom =
                    y_top - params.pixel_m;
                const double corners[4][2] = {
                    {x, y_bottom},
                    {x + params.pixel_m, y_bottom},
                    {x + params.pixel_m, y_top},
                    {x, y_top}};
                const uint32_t base =
                    static_cast<uint32_t>(
                        plan.vertices.size());
                for (const auto& corner : corners) {
                    FilamentCubeVertex vertex;
                    vertex.position[0] =
                        static_cast<float>(corner[0]);
                    vertex.position[1] =
                        static_cast<float>(corner[1]);
                    vertex.position[2] =
                        static_cast<float>(plane_z);
                    for (int axis = 0; axis < 4; ++axis)
                        vertex.color[axis] =
                            static_cast<float>(
                                kFilamentHeightLabelColor
                                    [axis]);
                    plan.vertices.push_back(vertex);
                }
                const uint32_t local[6] = {0, 1, 2,
                                           0, 2, 3};
                for (uint32_t index : local)
                    plan.indices.push_back(base + index);
                ++quads;
            }
        }
        plan.label_quad_counts[label] = quads;
    }
    plan.bounding_center[0] = left_x + width / 2.0;
    plan.bounding_center[1] =
        (one_bottom + two_top) / 2.0;
    plan.bounding_center[2] = plane_z;
    plan.bounding_half_extent[0] = width / 2.0;
    plan.bounding_half_extent[1] =
        (two_top - one_bottom) / 2.0;
    // Flat labels: a small z half-extent, like the
    // distance labels' y, so the bounds are not
    // degenerate.
    plan.bounding_half_extent[2] = 0.01;
    return plan;
}

std::string filament_height_labels_plan_summary(
    const FilamentHeightLabelsPlan& plan) {
    if (!plan.ready()) {
        return "Filament height-labels plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament height-labels plan ready: " +
           std::to_string(kFilamentHeightLabelCount) +
           " labels (1/2) east of the height ruler, " +
           std::to_string(plan.vertices.size() / 4) +
           " glyph quads, shared cube material, in "
           "scene";
}

}  // namespace lpoculus
