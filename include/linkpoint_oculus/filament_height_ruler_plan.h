// filament_height_ruler_plan.h — M19.53:
// eye-height ruler pole, planned without Filament
// headers. The scene names horizontal scale (grid,
// distance rings and numerals, teleport range ring)
// but nothing vertical: on the first hardware run
// eye height and world scale could only be guessed
// against the 1.6 m cardinal pillars 8 m away.
// This banded pole stands near spawn so a glance
// east reads height directly.
//
// Space decisions, stated once and harness-pinned:
//   * Centre x = +1.2, z = -2.0 — east of the cube,
//     mirroring the panel at x = -1.2 on the same
//     z plane, so the spawn view holds panel west,
//     cube centre, ruler east. Square cross-section
//     0.08 x 0.08 m: slim enough not to block the
//     view, wide enough to read at 2.3 m.
//   * Total height 2.0 m in stacked box bands of
//     0.25 m (8 bands from the ground), alternating
//     pale warm white and muted slate-blue, so
//     counting bands reads height in quarter
//     metres. The band spanning 1.5-1.75 m — the
//     panel centre height, a typical eye line — is
//     orange (the north pillar's colour) instead of
//     its alternating colour, so the 1.5 m boundary
//     is found at a glance, not counted to.
//   * Each band is a box with all six faces emitted
//     with outward winding (the material's back-face
//     culling keeps the interior invisible); corners
//     are shared within a band because its colour is
//     uniform and the vertex layout carries no
//     normals. Bands are separate boxes, not one
//     pole with painted stripes, so each band's
//     colour is its own vertices.
//   * World-fixed and static, like the grid, the
//     rings, and the pillars: the locomotion offset
//     moves the camera past the pole, never the pole
//     with the camera, or it would stop measuring
//     world height. In the scene from creation, no
//     toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; the band colours
//     ride the vertices. Own buffers/entity; created
//     after the distance labels and before the
//     controller grips (the teleport marker stays
//     last-created / first-torn-down), torn down
//     after the grips, before the distance labels.
//
// Refusals are named: an empty material package, or
// pole parameters that cannot make an honest ruler
// (non-finite centre; non-finite / non-positive
// footprint, band height, or total height; total
// height not an integer multiple of the band
// height; band count outside 2..64; sunk base;
// accent height non-finite, not on a band boundary,
// or with no band above it; pole footprint crossing
// the +/-8 m grid edge; pole inside the panel
// footprint or the spinning cube's swept footprint).
// Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; pole creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cardinal_pillars_plan.h"
#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_ground_grid_plan.h"
#include "linkpoint_oculus/filament_panel_plan.h"

namespace lpoculus {

// Centre (+1.2, -2.0) mirroring the panel, footprint
// 0.08 m, bands of 0.25 m to a 2.0 m total (8
// bands) from base y = 0; the accent band starts at
// the 1.5 m boundary.
constexpr double kFilamentHeightRulerCenterXM = 1.2;
constexpr double kFilamentHeightRulerCenterZM = -2.0;
constexpr double kFilamentHeightRulerFootprintM =
    0.08;
constexpr double kFilamentHeightRulerBandHeightM =
    0.25;
constexpr double kFilamentHeightRulerTotalHeightM =
    2.0;
constexpr double kFilamentHeightRulerBaseYM = 0.0;
constexpr double kFilamentHeightRulerAccentBaseM =
    1.5;
constexpr size_t kFilamentHeightRulerBandCount = 8;
constexpr size_t kFilamentHeightRulerMinBandCount =
    2;
constexpr size_t kFilamentHeightRulerMaxBandCount =
    64;
// Band vertex colours (alpha 1), bottom band first:
// even bands pale warm white, odd bands muted
// slate-blue, the accent band the north pillar's
// orange.
constexpr double kFilamentHeightRulerEvenColor[4] = {
    0.92, 0.88, 0.78, 1.0};
constexpr double kFilamentHeightRulerOddColor[4] = {
    0.35, 0.45, 0.60, 1.0};
constexpr double kFilamentHeightRulerAccentColor[4] =
    {kFilamentCardinalPillarNorthColor[0],
     kFilamentCardinalPillarNorthColor[1],
     kFilamentCardinalPillarNorthColor[2],
     kFilamentCardinalPillarNorthColor[3]};
// Panel footprint allowance in z for the overlap
// refusal: the panel quad itself is a plane at its
// centre z; half a decimetre either side keeps the
// pole honestly clear of it.
constexpr double kFilamentHeightRulerPanelHalfDepthM =
    0.05;

// Per band: 8 shared corners, 12 triangles
// (6 faces) = 36 indices.
constexpr size_t kFilamentHeightRulerVertexCount =
    kFilamentHeightRulerBandCount * 8;
constexpr size_t kFilamentHeightRulerIndexCount =
    kFilamentHeightRulerBandCount * 36;

// Pole shape inputs; defaults are the shipped pole.
// A parameter set that cannot make an honest ruler
// is refused by name (header), never clamped.
struct FilamentHeightRulerParams {
    double center_x_m = kFilamentHeightRulerCenterXM;
    double center_z_m = kFilamentHeightRulerCenterZM;
    double footprint_m =
        kFilamentHeightRulerFootprintM;
    double band_height_m =
        kFilamentHeightRulerBandHeightM;
    double total_height_m =
        kFilamentHeightRulerTotalHeightM;
    double base_y_m = kFilamentHeightRulerBaseYM;
    double accent_base_m =
        kFilamentHeightRulerAccentBaseM;
};

enum class FilamentHeightRulerCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentHeightRulerTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: stacked band boxes (same
// interleaved pos3+colour4 layout as the cube), the
// white instance colour, local bounding box (the
// pole already sits at its world position; the
// entity transform is identity), the band count and
// accent band index the geometry was built with,
// and the creation / teardown orders the scene
// executes. The material itself is the cube's
// (shared); the plan still blocks by name on an
// empty material package, because without it there
// is no material to instance.
struct FilamentHeightRulerPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    size_t band_count = 0;
    size_t accent_band_index = 0;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentHeightRulerParams params;
    std::vector<FilamentHeightRulerCreateStep>
        creation_order;
    std::vector<FilamentHeightRulerTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentHeightRulerPlan
build_filament_height_ruler_plan(
    size_t material_package_size,
    const FilamentHeightRulerParams& params =
        FilamentHeightRulerParams());

std::string filament_height_ruler_plan_summary(
    const FilamentHeightRulerPlan& plan);

}  // namespace lpoculus
