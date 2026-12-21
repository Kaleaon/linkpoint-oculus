// filament_origin_marker_plan.h — M19.43: the origin
// / north marker, planned without Filament headers.
// A flat ground arrow at the world origin pointing
// north (-z, the initial forward), so snap turns,
// teleports, and the M19.42 recenter have a heading
// reference: the M19.40 grid's axis lines show where
// the axes are, but not which way along them is
// forward once the wearer has turned.
//
// Space decisions, stated once and harness-pinned:
//   * Shaft quad x in [-0.06, 0.06], z from +0.5
//     (behind the origin) to -0.7; triangular head
//     with tip (0, -1.2) and base x = +/-0.25 at
//     z = -0.7. The whole arrow sits inside the
//     grid's first metre ring, readable from the
//     spawn point without walking to it.
//   * Height y = 0.01: above the ground grid's
//     0.005 so the arrow draws over the lines it
//     crosses, below the teleport marker ring's
//     0.02 so a landing ring at the origin still
//     draws over the arrow. Top face CCW seen from
//     above (+y normal; the material's back-face
//     culling keeps the underside invisible).
//   * World-fixed and static, like the grid: the
//     locomotion offset moves the camera over the
//     arrow, never the arrow with the camera, or it
//     would stop marking north. In the scene from
//     creation, no toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; the colours ride
//     the vertex colours — yellow shaft, orange
//     head, distinct from the grid's slate/red/blue
//     and the marker's green. Own buffers/entity;
//     created after the ground grid and before the
//     controller grips (the teleport marker stays
//     last-created / first-torn-down), torn down
//     after the grips, before the grid.
//
// Refusals are named: an empty material package, or
// arrow parameters that cannot make an honest arrow
// (non-finite / non-positive half widths, head not
// wider than the shaft, shaft or head running the
// wrong way along z, sunk height). Nothing is
// guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; marker creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// Shaft x in [-0.06, 0.06], z +0.5 -> -0.7; head
// base x = +/-0.25 at z = -0.7, tip (0, -1.2);
// height 1 cm (between grid 5 mm and ring 2 cm —
// header).
constexpr double kFilamentOriginMarkerShaftHalfWidthM =
    0.06;
constexpr double kFilamentOriginMarkerShaftTailZM = 0.5;
constexpr double kFilamentOriginMarkerHeadBaseZM = -0.7;
constexpr double kFilamentOriginMarkerHeadHalfWidthM =
    0.25;
constexpr double kFilamentOriginMarkerTipZM = -1.2;
constexpr double kFilamentOriginMarkerHeightM = 0.01;
// Vertex colours (alpha 1): yellow shaft, orange
// head.
constexpr double kFilamentOriginMarkerShaftColor[4] = {
    1.0, 0.85, 0.1, 1.0};
constexpr double kFilamentOriginMarkerHeadColor[4] = {
    1.0, 0.45, 0.05, 1.0};

// Shaft quad (4) + head triangle (3).
constexpr size_t kFilamentOriginMarkerVertexCount = 7;
constexpr size_t kFilamentOriginMarkerIndexCount = 9;

// Arrow shape inputs; defaults are the shipped
// arrow. A parameter set that cannot make an honest
// north arrow is refused by name (header), never
// clamped.
struct FilamentOriginMarkerParams {
    double shaft_half_width_m =
        kFilamentOriginMarkerShaftHalfWidthM;
    double shaft_tail_z_m =
        kFilamentOriginMarkerShaftTailZM;
    double head_base_z_m =
        kFilamentOriginMarkerHeadBaseZM;
    double head_half_width_m =
        kFilamentOriginMarkerHeadHalfWidthM;
    double tip_z_m = kFilamentOriginMarkerTipZM;
    double height_m = kFilamentOriginMarkerHeightM;
};

enum class FilamentOriginMarkerCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentOriginMarkerTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: shaft quad + head triangle
// (same interleaved pos3+colour4 layout as the
// cube), the white instance colour, local bounding
// box (the arrow already sits at world height; the
// entity transform is identity), and the creation /
// teardown orders the scene executes. The material
// itself is the cube's (shared); the plan still
// blocks by name on an empty material package,
// because without it there is no material to
// instance.
struct FilamentOriginMarkerPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentOriginMarkerParams params;
    std::vector<FilamentOriginMarkerCreateStep>
        creation_order;
    std::vector<FilamentOriginMarkerTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentOriginMarkerPlan
build_filament_origin_marker_plan(
    size_t material_package_size,
    const FilamentOriginMarkerParams& params =
        FilamentOriginMarkerParams());

std::string filament_origin_marker_plan_summary(
    const FilamentOriginMarkerPlan& plan);

}  // namespace lpoculus
