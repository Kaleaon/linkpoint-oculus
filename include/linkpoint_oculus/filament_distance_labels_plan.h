// filament_distance_labels_plan.h — M19.52:
// distance numerals, planned without Filament
// headers. The M19.44 distance rings (2/4/6/8 m)
// and the M19.51 teleport range ring (10 m) mark
// radii, but nothing says which ring is which:
// the wearer must count rings from spawn. These
// flat ground labels name each ring's radius in
// metres, just inside the ring they name.
//
// Space decisions, stated once and harness-pinned:
//   * Five labels, "2" / "4" / "6" / "8" just
//     inside their distance rings and "10" just
//     inside the teleport range ring, all on the
//     north side (-z), so one glance north reads
//     the whole scale in order. Glyphs are the
//     panel's built-in 5x7 table
//     (filament_panel_plan.h, digits added for
//     this), one quad per lit pixel, no merged
//     runs — one glyph table, not two.
//   * Readable from the origin looking north:
//     glyph top toward -z (away from the reader,
//     so the numeral stands upright on the
//     ground), left-to-right toward +x (the
//     reader's right when facing -z). Each pixel
//     quad winds CCW seen from above (+y normal;
//     the material's back-face culling keeps the
//     underside invisible).
//   * Label centres sit at x = +0.45 m, east of
//     the north axis line, so no label sits on
//     the axis / origin arrow; centre
//     z = -(radius - 0.30 m clearance). Pixel
//     0.05 m: a digit spans 0.25 x 0.35 m, "10"
//     0.55 x 0.35 m. The clearance puts the glyph
//     top edge 0.125 m inside its ring (and the
//     top corners inside the ring's circle), the
//     bottom edge well short of the next ring in.
//   * Height y = 0.009: above the teleport range
//     ring's 0.0085 (and the distance rings'
//     0.007) so the numerals draw over the rings
//     they name, below the origin marker's 0.01
//     so the north arrow still draws over them.
//   * World-fixed and static, like the rings
//     themselves: the locomotion offset moves the
//     camera over the labels, never the labels
//     with the camera, or they would stop naming
//     distance from spawn. In the scene from
//     creation, no toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     pale blue-grey vertex colour — brighter
//     than the distance rings' blue-grey so the
//     numerals read over them, and not the range
//     ring's muted red, because the labels name
//     every ring, not only the limit. Own
//     buffers/entity; created after the teleport
//     range ring and before the controller grips
//     (the teleport marker stays last-created /
//     first-torn-down), torn down after the
//     grips, before the range ring.
//
// Refusals are named: an empty material package,
// or label parameters that cannot make honest
// labels (non-finite / non-positive pixel,
// height, clearance, or offset; height at or
// below the range ring or at or above the origin
// marker; clearance too small for the glyph top
// to stay inside its ring; label depth reaching
// the next ring in; offset so small the widest
// label crosses the north axis; a label corner
// crossing its ring's circle; a digit with no
// built-in glyph). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; label creation/rendering is not
// exercised without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_distance_rings_plan.h"
#include "linkpoint_oculus/filament_origin_marker_plan.h"
#include "linkpoint_oculus/filament_teleport_range_ring_plan.h"

namespace lpoculus {

// One label per ring, innermost first: the four
// distance rings, then the teleport range ring.
// Radii derive from the ring plans, never re-typed.
constexpr size_t kFilamentDistanceLabelCount =
    kFilamentDistanceRingCount + 1;
constexpr const char* kFilamentDistanceLabelTexts
    [kFilamentDistanceLabelCount] = {"2", "4", "6",
                                     "8", "10"};
constexpr double kFilamentDistanceLabelRadiiM
    [kFilamentDistanceLabelCount] = {
        kFilamentDistanceRingRadiiM[0],
        kFilamentDistanceRingRadiiM[1],
        kFilamentDistanceRingRadiiM[2],
        kFilamentDistanceRingRadiiM[3],
        kFilamentTeleportRangeRingRadiusM};
// Pixel 0.05 m (digit 0.25 x 0.35 m, "10" 0.55 m
// wide), height 9 mm (between the range ring's
// 8.5 mm and the origin marker's 1 cm — header),
// clearance 0.30 m (centre inside its ring by
// that much), centre offset +0.45 m east of the
// north axis.
constexpr double kFilamentDistanceLabelPixelM = 0.05;
constexpr double kFilamentDistanceLabelHeightM = 0.009;
constexpr double kFilamentDistanceLabelClearanceM =
    0.30;
constexpr double kFilamentDistanceLabelOffsetXM = 0.45;
// Exclusive height bounds: above the range ring,
// below the origin marker (header).
constexpr double kFilamentDistanceLabelMinHeightM =
    kFilamentTeleportRangeRingHeightM;
constexpr double kFilamentDistanceLabelMaxHeightM =
    kFilamentOriginMarkerHeightM;
// Uniform vertex colour (alpha 1): pale blue-grey,
// brighter than the rings it names.
constexpr double kFilamentDistanceLabelColor[4] = {
    0.72, 0.80, 0.90, 1.0};

// Label shape inputs; defaults are the shipped
// labels. A parameter set that cannot make
// honest labels is refused by name (header),
// never clamped.
struct FilamentDistanceLabelsParams {
    double pixel_m = kFilamentDistanceLabelPixelM;
    double height_m = kFilamentDistanceLabelHeightM;
    double clearance_m =
        kFilamentDistanceLabelClearanceM;
    double offset_x_m = kFilamentDistanceLabelOffsetXM;
};

enum class FilamentDistanceLabelsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentDistanceLabelsTeardownStep {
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
// counts innermost first, and the creation /
// teardown orders the scene executes. The
// material itself is the cube's (shared); the
// plan still blocks by name on an empty material
// package, because without it there is no
// material to instance.
struct FilamentDistanceLabelsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    size_t label_quad_counts
        [kFilamentDistanceLabelCount] = {0, 0, 0, 0, 0};
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentDistanceLabelsParams params;
    std::vector<FilamentDistanceLabelsCreateStep>
        creation_order;
    std::vector<FilamentDistanceLabelsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentDistanceLabelsPlan
build_filament_distance_labels_plan(
    size_t material_package_size,
    const FilamentDistanceLabelsParams& params =
        FilamentDistanceLabelsParams());

std::string filament_distance_labels_plan_summary(
    const FilamentDistanceLabelsPlan& plan);

}  // namespace lpoculus
