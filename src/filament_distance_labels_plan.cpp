// filament_distance_labels_plan.cpp — see
// filament_distance_labels_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_distance_labels_plan.h"

#include <cmath>
#include <cstring>

#include "linkpoint_oculus/filament_panel_plan.h"

namespace lpoculus {
namespace {

bool finite_positive(double value) {
    return std::isfinite(value) && value > 0.0;
}

// Glyph units across a label: 5 per digit plus 1
// spacing, no trailing space (panel text layout).
double label_width_units(const char* text) {
    return static_cast<double>(
        std::strlen(text) * 6 - 1);
}

}  // namespace

FilamentDistanceLabelsPlan
build_filament_distance_labels_plan(
    size_t material_package_size,
    const FilamentDistanceLabelsParams& params) {
    FilamentDistanceLabelsPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentDistanceLabelsCreateStep::
            kCreateVertexBuffer,
        FilamentDistanceLabelsCreateStep::
            kCreateIndexBuffer,
        FilamentDistanceLabelsCreateStep::
            kCreateInstance,
        FilamentDistanceLabelsCreateStep::
            kCreateEntityTransform,
        FilamentDistanceLabelsCreateStep::
            kCreateRenderable,
        FilamentDistanceLabelsCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentDistanceLabelsTeardownStep::
            kRemoveFromScene,
        FilamentDistanceLabelsTeardownStep::
            kDestroyRenderable,
        FilamentDistanceLabelsTeardownStep::
            kDestroyTransformEntity,
        FilamentDistanceLabelsTeardownStep::
            kDestroyInstance,
        FilamentDistanceLabelsTeardownStep::
            kDestroyIndexBuffer,
        FilamentDistanceLabelsTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the distance labels share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.pixel_m)) {
        plan.blockers.push_back(
            "distance label pixel size must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.height_m)) {
        plan.blockers.push_back(
            "distance label height must be finite and "
            "positive");
        return plan;
    }
    if (params.height_m <=
        kFilamentDistanceLabelMinHeightM) {
        plan.blockers.push_back(
            "distance label height must stay above the "
            "teleport range ring height or the range "
            "ring draws over the labels");
        return plan;
    }
    if (params.height_m >=
        kFilamentDistanceLabelMaxHeightM) {
        plan.blockers.push_back(
            "distance label height must stay below the "
            "origin marker height or the labels draw "
            "over the marker");
        return plan;
    }
    if (!finite_positive(params.clearance_m)) {
        plan.blockers.push_back(
            "distance label clearance must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.offset_x_m)) {
        plan.blockers.push_back(
            "distance label offset must be finite and "
            "positive (east of the north axis)");
        return plan;
    }
    for (size_t label = 0;
         label < kFilamentDistanceLabelCount; ++label) {
        for (const char* p =
                 kFilamentDistanceLabelTexts[label];
             *p != '\0'; ++p) {
            if (!filament_panel_glyph_supported(*p)) {
                plan.blockers.push_back(
                    "distance label digit has no "
                    "built-in glyph");
                return plan;
            }
        }
    }
    // Half the glyph depth: centre to top/bottom
    // edge. The top edge must stay inside its ring,
    // the bottom edge short of the next ring in
    // (the innermost label's bottom short of the
    // origin), the widest label clear of the north
    // axis, and every label's top corners inside
    // its ring's circle (header).
    const double half_depth = 3.5 * params.pixel_m;
    if (params.clearance_m <= half_depth) {
        plan.blockers.push_back(
            "distance label clearance is too small: "
            "the glyph top would cross its ring");
        return plan;
    }
    const double ring_spacing =
        kFilamentDistanceLabelRadiiM[1] -
        kFilamentDistanceLabelRadiiM[0];
    if (params.clearance_m + half_depth >=
        ring_spacing) {
        plan.blockers.push_back(
            "distance labels are too deep: the glyph "
            "bottom would reach the next ring in");
        return plan;
    }
    double widest_half_width = 0.0;
    for (size_t label = 0;
         label < kFilamentDistanceLabelCount; ++label) {
        const double half_width =
            label_width_units(
                kFilamentDistanceLabelTexts[label]) *
            params.pixel_m / 2.0;
        if (half_width > widest_half_width)
            widest_half_width = half_width;
    }
    if (params.offset_x_m <= widest_half_width) {
        plan.blockers.push_back(
            "distance label offset is too small: the "
            "widest label would cross the north axis");
        return plan;
    }
    for (size_t label = 0;
         label < kFilamentDistanceLabelCount; ++label) {
        const double radius =
            kFilamentDistanceLabelRadiiM[label];
        const double half_width =
            label_width_units(
                kFilamentDistanceLabelTexts[label]) *
            params.pixel_m / 2.0;
        const double corner_x =
            params.offset_x_m + half_width;
        const double top_z = radius -
                             params.clearance_m +
                             half_depth;
        if (corner_x * corner_x + top_z * top_z >
            radius * radius) {
            plan.blockers.push_back(
                "distance label is too wide or too far "
                "east: a glyph top corner would cross "
                "its ring");
            return plan;
        }
    }
    // Flat glyph quads on the ground, north of the
    // origin: glyph top toward -z, left-to-right
    // toward +x (header). Row 0 is the top row
    // (most negative z); each pixel quad's corners
    // run NW / NE / SE / SW and wind CCW from
    // above (+y normal).
    for (size_t label = 0;
         label < kFilamentDistanceLabelCount; ++label) {
        const char* text =
            kFilamentDistanceLabelTexts[label];
        const double radius =
            kFilamentDistanceLabelRadiiM[label];
        const double center_z =
            -(radius - params.clearance_m);
        const double x0 = params.offset_x_m -
                          label_width_units(text) *
                              params.pixel_m / 2.0;
        const double z_top = center_z - half_depth;
        size_t quads = 0;
        for (size_t digit = 0; text[digit] != '\0';
             ++digit) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (!filament_panel_glyph_pixel(
                            text[digit], col, row))
                        continue;
                    const double x =
                        x0 + static_cast<double>(
                                 digit * 6 + col) *
                                 params.pixel_m;
                    const double z =
                        z_top + static_cast<double>(row) *
                                    params.pixel_m;
                    const double corners[4][2] = {
                        {x, z},
                        {x + params.pixel_m, z},
                        {x + params.pixel_m,
                         z + params.pixel_m},
                        {x, z + params.pixel_m}};
                    const uint32_t base =
                        static_cast<uint32_t>(
                            plan.vertices.size());
                    for (const auto& corner : corners) {
                        FilamentCubeVertex vertex;
                        vertex.position[0] =
                            static_cast<float>(corner[0]);
                        vertex.position[1] =
                            static_cast<float>(
                                params.height_m);
                        vertex.position[2] =
                            static_cast<float>(corner[1]);
                        for (int axis = 0; axis < 4;
                             ++axis)
                            vertex.color[axis] =
                                static_cast<float>(
                                    kFilamentDistanceLabelColor
                                        [axis]);
                        plan.vertices.push_back(vertex);
                    }
                    const uint32_t local[6] = {0, 2, 1,
                                               0, 3, 2};
                    for (uint32_t index : local)
                        plan.indices.push_back(base +
                                               index);
                    ++quads;
                }
            }
        }
        plan.label_quad_counts[label] = quads;
    }
    const double z_min =
        -(kFilamentDistanceLabelRadiiM
              [kFilamentDistanceLabelCount - 1] -
          params.clearance_m + half_depth);
    const double z_max =
        -(kFilamentDistanceLabelRadiiM[0] -
          params.clearance_m - half_depth);
    plan.bounding_center[0] = params.offset_x_m;
    plan.bounding_center[1] = params.height_m;
    plan.bounding_center[2] = (z_min + z_max) / 2.0;
    plan.bounding_half_extent[0] = widest_half_width;
    // Flat labels: a small y half-extent, like the
    // rings, so the bounds are not degenerate.
    plan.bounding_half_extent[1] = 0.01;
    plan.bounding_half_extent[2] = (z_max - z_min) / 2.0;
    return plan;
}

std::string filament_distance_labels_plan_summary(
    const FilamentDistanceLabelsPlan& plan) {
    if (!plan.ready()) {
        return "Filament distance-labels plan "
               "blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament distance-labels plan ready: " +
           std::to_string(kFilamentDistanceLabelCount) +
           " labels (2/4/6/8/10) north of origin, " +
           std::to_string(plan.vertices.size() / 4) +
           " glyph quads, shared cube material, in "
           "scene";
}

}  // namespace lpoculus
