// filament_compass_letters_plan.cpp — see
// filament_compass_letters_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_compass_letters_plan.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "linkpoint_oculus/filament_panel_plan.h"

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

FilamentCompassLettersPlan
build_filament_compass_letters_plan(
    size_t material_package_size,
    const FilamentCompassLettersParams& params) {
    FilamentCompassLettersPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentCompassLettersCreateStep::
            kCreateVertexBuffer,
        FilamentCompassLettersCreateStep::
            kCreateIndexBuffer,
        FilamentCompassLettersCreateStep::
            kCreateInstance,
        FilamentCompassLettersCreateStep::
            kCreateEntityTransform,
        FilamentCompassLettersCreateStep::
            kCreateRenderable,
        FilamentCompassLettersCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentCompassLettersTeardownStep::
            kRemoveFromScene,
        FilamentCompassLettersTeardownStep::
            kDestroyRenderable,
        FilamentCompassLettersTeardownStep::
            kDestroyTransformEntity,
        FilamentCompassLettersTeardownStep::
            kDestroyInstance,
        FilamentCompassLettersTeardownStep::
            kDestroyIndexBuffer,
        FilamentCompassLettersTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the compass letters share "
            "that material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.distance_m)) {
        plan.blockers.push_back(
            "compass letter distance must be finite "
            "and positive");
        return plan;
    }
    if (!finite_positive(params.pixel_m)) {
        plan.blockers.push_back(
            "compass letter pixel must be finite and "
            "positive");
        return plan;
    }
    if (!std::isfinite(params.center_y_m) ||
        params.center_y_m <=
            kFilamentCardinalPillarHeightM) {
        plan.blockers.push_back(
            "compass letter centre must be finite and "
            "above the cardinal pillar top");
        return plan;
    }
    if (params.letters == nullptr ||
        std::strlen(params.letters) !=
            kFilamentCompassLetterCount) {
        plan.blockers.push_back(
            "compass letters must name exactly one "
            "letter per cardinal point");
        return plan;
    }
    for (size_t letter = 0;
         letter < kFilamentCompassLetterCount;
         ++letter) {
        if (!filament_panel_glyph_supported(
                params.letters[letter])) {
            plan.blockers.push_back(
                "compass letter has no built-in 5x7 "
                "glyph");
            return plan;
        }
    }
    // Four letters in north / east / south / west
    // order, centred over their pillars. right is
    // the letter's left-to-right direction seen
    // from the origin (column 0 sits at -2.5
    // pixels along it): north +x (facing +z), east
    // +z (facing -x), south -x (facing -z), west
    // -z (facing +x), so right cross up is the
    // inward normal and the quads below wind CCW
    // seen from the origin side.
    const double centers[kFilamentCompassLetterCount]
                        [2] = {
                            {0.0, -params.distance_m},
                            {params.distance_m, 0.0},
                            {0.0, params.distance_m},
                            {-params.distance_m, 0.0}};
    const double right[kFilamentCompassLetterCount][2] =
        {{1.0, 0.0}, {0.0, 1.0}, {-1.0, 0.0}, {0.0, -1.0}};
    const double* const colors
        [kFilamentCompassLetterCount] = {
            kFilamentCardinalPillarNorthColor,
            kFilamentCardinalPillarEastColor,
            kFilamentCardinalPillarSouthColor,
            kFilamentCardinalPillarWestColor};
    for (size_t letter = 0;
         letter < kFilamentCompassLetterCount;
         ++letter) {
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (!filament_panel_glyph_pixel(
                        params.letters[letter], col, row))
                    continue;
                // Quad corners bottom-left,
                // bottom-right, top-right, top-left
                // in letter space (along right, up).
                const double along[4] = {
                    (col - 2.5) * params.pixel_m,
                    (col - 1.5) * params.pixel_m,
                    (col - 1.5) * params.pixel_m,
                    (col - 2.5) * params.pixel_m};
                const double up[4] = {
                    (2.5 - row) * params.pixel_m,
                    (2.5 - row) * params.pixel_m,
                    (3.5 - row) * params.pixel_m,
                    (3.5 - row) * params.pixel_m};
                const uint32_t base =
                    static_cast<uint32_t>(
                        plan.vertices.size());
                for (size_t corner = 0; corner < 4;
                     ++corner) {
                    FilamentCubeVertex vertex;
                    vertex.position[0] =
                        static_cast<float>(
                            centers[letter][0] +
                            right[letter][0] *
                                along[corner]);
                    vertex.position[1] =
                        static_cast<float>(
                            params.center_y_m +
                            up[corner]);
                    vertex.position[2] =
                        static_cast<float>(
                            centers[letter][1] +
                            right[letter][1] *
                                along[corner]);
                    for (int axis = 0; axis < 4; ++axis)
                        vertex.color[axis] =
                            static_cast<float>(
                                colors[letter][axis]);
                    plan.vertices.push_back(vertex);
                }
                const uint32_t local[6] = {0, 1, 2,
                                           0, 2, 3};
                for (uint32_t corner : local)
                    plan.indices.push_back(base + corner);
                ++plan.letter_quad_counts[letter];
            }
        }
    }
    plan.bounding_center[1] = params.center_y_m;
    // The letter planes sit at the distance on one
    // axis and span 2.5 pixels on the other, so
    // whichever reaches farther bounds both.
    const double reach =
        std::max(params.distance_m, 2.5 * params.pixel_m);
    plan.bounding_half_extent[0] = reach;
    plan.bounding_half_extent[1] = 3.5 * params.pixel_m;
    plan.bounding_half_extent[2] = reach;
    return plan;
}

std::string filament_compass_letters_plan_summary(
    const FilamentCompassLettersPlan& plan) {
    if (!plan.ready()) {
        return "Filament compass-letters plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament compass-letters plan ready: " +
           std::to_string(kFilamentCompassLetterCount) +
           " letters at " +
           format_fixed2(plan.params.distance_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
