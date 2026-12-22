// filament_height_labels_plan.h — M19.54:
// height numerals beside the ruler pole, planned
// without Filament headers. The M19.53 pole has
// bands but no numbers, so eye height still has
// to be counted band by band. These flat vertical
// glyph labels name the metre marks directly.
//
// Space decisions, stated once and harness-pinned:
//   * Two labels, "1" and "2", from the panel's
//     built-in 5x7 glyph table
//     (filament_panel_plan.h, digits added in
//     M19.52; existing glyphs unchanged), one quad
//     per lit pixel, no merged runs — one glyph
//     table, not two. "1" is centred on the 1.0 m
//     band boundary. "2" cannot centre on 2.0 m:
//     half its glyph height would overhang the
//     pole top and claim height the pole does not
//     have, so its top edge aligns with the 2.0 m
//     pole top instead and it hangs just below
//     the mark it names.
//   * Pixel 0.03 m: a digit spans 0.15 x 0.21 m.
//     The pole stands 2.33 m from the origin, so
//     a digit subtends about 5 degrees of height
//     there — legible at spawn without dwarfing
//     the 0.25 m bands it annotates.
//   * Just east of the pole: the label's left
//     edge sits 0.04 m east of the pole's east
//     face (x = 1.28 to 1.43), on the plane of
//     the pole's south face (z = -1.96), facing
//     the origin (+z normal). Glyph top toward
//     +y, left-to-right toward +x (the reader's
//     right when facing -z from the origin), so
//     the numerals read unmirrored; each pixel
//     quad winds CCW seen from the front (+z;
//     the material's back-face culling keeps the
//     back invisible).
//   * World-fixed and static, like the pole
//     itself: the locomotion offset moves the
//     camera past the labels, never the labels
//     with the camera, or they would stop naming
//     world height. In the scene from creation,
//     no toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     pale blue-grey vertex colour, the distance
//     numerals' colour, so numerals read the same
//     everywhere in the scene. Own buffers/entity;
//     created after the height ruler and before
//     the controller grips (the teleport marker
//     stays last-created / first-torn-down), torn
//     down after the grips, before the height
//     ruler.
//
// Refusals are named: an empty material package,
// or label parameters that cannot make honest
// labels (non-finite / non-positive pixel or gap
// east of the pole, so the label would cross the
// pole footprint; label heights non-finite, off
// a band boundary, reaching below the ground or
// above the pole top, or overlapping each other;
// the label crossing the +/-8 m grid edge or
// standing inside the panel footprint or the
// spinning cube's swept footprint; a digit with
// no built-in glyph). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; label creation/rendering is not
// exercised without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_distance_labels_plan.h"
#include "linkpoint_oculus/filament_height_ruler_plan.h"

namespace lpoculus {

// One label per metre mark, bottom first.
constexpr size_t kFilamentHeightLabelCount = 2;
constexpr const char* kFilamentHeightLabelTexts
    [kFilamentHeightLabelCount] = {"1", "2"};
// Pixel 0.03 m (digit 0.15 x 0.21 m — header),
// left edge 0.04 m east of the pole's east face,
// "1" centred on the 1.0 m boundary, "2" top
// edge on the 2.0 m pole top.
constexpr double kFilamentHeightLabelPixelM = 0.03;
constexpr double kFilamentHeightLabelGapM = 0.04;
constexpr double kFilamentHeightLabelOneCenterYM =
    1.0;
constexpr double kFilamentHeightLabelTwoTopYM =
    kFilamentHeightRulerTotalHeightM;
// Derived placement: left edge east of the pole
// face, plane on the pole's south face.
constexpr double kFilamentHeightLabelLeftXM =
    kFilamentHeightRulerCenterXM +
    kFilamentHeightRulerFootprintM / 2.0 +
    kFilamentHeightLabelGapM;
constexpr double kFilamentHeightLabelPlaneZM =
    kFilamentHeightRulerCenterZM +
    kFilamentHeightRulerFootprintM / 2.0;
// Uniform vertex colour (alpha 1): the distance
// numerals' pale blue-grey.
constexpr double kFilamentHeightLabelColor[4] = {
    kFilamentDistanceLabelColor[0],
    kFilamentDistanceLabelColor[1],
    kFilamentDistanceLabelColor[2],
    kFilamentDistanceLabelColor[3]};

// Label shape inputs; defaults are the shipped
// labels. A parameter set that cannot make
// honest labels is refused by name (header),
// never clamped.
struct FilamentHeightLabelsParams {
    double pixel_m = kFilamentHeightLabelPixelM;
    double gap_m = kFilamentHeightLabelGapM;
    double one_center_y_m =
        kFilamentHeightLabelOneCenterYM;
    double two_top_y_m = kFilamentHeightLabelTwoTopYM;
};

enum class FilamentHeightLabelsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentHeightLabelsTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: glyph-pixel quads (same
// interleaved pos3+colour4 layout as the cube,
// four vertices and six indices per lit pixel),
// the white instance colour, local bounding box
// (the labels already sit at world positions; the
// entity transform is identity), per-label quad
// counts bottom first, and the creation /
// teardown orders the scene executes. The
// material itself is the cube's (shared); the
// plan still blocks by name on an empty material
// package, because without it there is no
// material to instance.
struct FilamentHeightLabelsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    size_t label_quad_counts
        [kFilamentHeightLabelCount] = {0, 0};
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentHeightLabelsParams params;
    std::vector<FilamentHeightLabelsCreateStep>
        creation_order;
    std::vector<FilamentHeightLabelsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentHeightLabelsPlan
build_filament_height_labels_plan(
    size_t material_package_size,
    const FilamentHeightLabelsParams& params =
        FilamentHeightLabelsParams());

std::string filament_height_labels_plan_summary(
    const FilamentHeightLabelsPlan& plan);

}  // namespace lpoculus
