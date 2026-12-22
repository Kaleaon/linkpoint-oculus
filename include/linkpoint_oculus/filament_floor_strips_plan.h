// filament_floor_strips_plan.h — M19.49:
// boundary floor strips, planned without
// Filament headers. Four flat amber strips lie
// on the ground along the grid perimeter edges,
// under the M19.48 edge rails, so the boundary /
// teleport limit also reads looking down at your
// feet, not only at the top rails: the rails mark
// the line at hand height, the strips mark it
// where a teleport would land.
//
// Space decisions, stated once and harness-pinned:
//   * One strip centred on each perimeter edge,
//     creation order north (z = -8), east
//     (x = +8), south (z = +8), west (x = -8) —
//     north is -z, matching the origin marker's
//     arrow, the cardinal pillars, the corner
//     posts, and the edge rails.
//   * Each strip is a flat quad 0.18 m wide
//     (horizontal, perpendicular to its edge),
//     length corner to corner: 2 * half-extent +
//     strip width (16.18 m at the defaults),
//     centred on its edge, so the ends meet /
//     overlap at the corners and cover the
//     corner-post footprint area. Height
//     y = 0.008 m: above the ground grid's 0.005
//     and the distance rings' 0.007 so the strips
//     draw over the lines they cross, below the
//     origin marker's 0.01 so the marker still
//     draws over everything flat. Triangles wind
//     CCW seen from above (+y normal; the
//     material's back-face culling keeps the
//     underside invisible).
//   * World-fixed and static, like the grid, the
//     origin marker, the rings, the pillars, the
//     letters, the posts, and the rails: the
//     locomotion offset moves the camera past the
//     strips, never the strips with the camera,
//     or they would stop marking the boundary.
//     In the scene from creation, no toggle, no
//     per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     amber warning vertex colour for all four
//     strips — deliberately not the rails' pale
//     slate, because at floor level the strip is
//     a warning line, and deliberately not a
//     heading colour, because an edge is not a
//     heading. Own buffers/entity; created after
//     the edge rails and before the controller
//     grips (the teleport marker stays
//     last-created / first-torn-down), torn down
//     after the grips, before the edge rails.
//
// Refusals are named: an empty material package,
// or strip parameters that cannot make honest
// strips (non-finite / non-positive half-extent,
// width, or height, width at least twice the
// half-extent so opposite strips would meet,
// height at or above the origin marker's 0.01 m
// so a flat strip would draw over the marker it
// must stay under). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; strip creation/rendering is not
// exercised without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_origin_marker_plan.h"

namespace lpoculus {

// Half-extent 8 m (grid edge), width 0.18 m,
// flat at y = 0.008 m (grid 0.005, rings 0.007,
// origin marker 0.01).
constexpr double kFilamentFloorStripHalfExtentM = 8.0;
constexpr size_t kFilamentFloorStripCount = 4;
constexpr double kFilamentFloorStripWidthM = 0.18;
constexpr double kFilamentFloorStripHeightM = 0.008;
// Exclusive height ceiling: the origin marker's
// height, so a strip never draws over it.
constexpr double kFilamentFloorStripMaxHeightM =
    kFilamentOriginMarkerHeightM;
// Uniform vertex colour (alpha 1), all four
// strips: amber warning.
constexpr double kFilamentFloorStripColor[4] = {
    0.95, 0.65, 0.15, 1.0};

// Per strip: 4 corners, 2 triangles = 6 indices.
constexpr size_t kFilamentFloorStripVertexCount =
    kFilamentFloorStripCount * 4;
constexpr size_t kFilamentFloorStripIndexCount =
    kFilamentFloorStripCount * 6;

// Strip shape inputs; defaults are the shipped
// strips. The length is derived (2 * half-extent
// + strip width), never a free input, so the ends
// always meet at the corners. A parameter set
// that cannot make honest strips is refused by
// name (header), never clamped.
struct FilamentFloorStripsParams {
    double half_extent_m =
        kFilamentFloorStripHalfExtentM;
    double width_m = kFilamentFloorStripWidthM;
    double height_m = kFilamentFloorStripHeightM;
};

enum class FilamentFloorStripsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentFloorStripsTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: four flat quads (same
// interleaved pos3+colour4 layout as the cube),
// the white instance colour, local bounding box
// (the strips already sit at world positions; the
// entity transform is identity), and the creation
// / teardown orders the scene executes. The
// material itself is the cube's (shared); the
// plan still blocks by name on an empty material
// package, because without it there is no
// material to instance.
struct FilamentFloorStripsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentFloorStripsParams params;
    std::vector<FilamentFloorStripsCreateStep>
        creation_order;
    std::vector<FilamentFloorStripsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentFloorStripsPlan
build_filament_floor_strips_plan(
    size_t material_package_size,
    const FilamentFloorStripsParams& params =
        FilamentFloorStripsParams());

std::string filament_floor_strips_plan_summary(
    const FilamentFloorStripsPlan& plan);

}  // namespace lpoculus
