// filament_ground_grid_plan.h — M19.40: the ground
// grid, planned without Filament headers. A
// world-fixed grid of thin flat quads on the y = 0
// plane so locomotion, teleport, and snap turns are
// perceptible on the first hardware run: until now
// the cube/panel/rays/marker floated with no floor
// reference, so moving the rig had nothing to move
// against.
//
// Space decisions, stated once and harness-pinned:
//   * Lines run along both axes at 1 m spacing over
//     a bounded +/-8 m extent (17 lines per
//     direction, 34 quads): past the 10 m teleport
//     cap's readable range the grid simply ends —
//     a bounded reference, not a fake infinite floor.
//   * Each line is a flat quad (2 cm wide; the two
//     axis lines 4 cm) in the XZ plane, top face CCW
//     seen from above (+y normal; the material's
//     back-face culling keeps the underside
//     invisible), lifted 5 mm over y = 0 — above the
//     ground plane so it never z-fights it, below
//     the teleport marker ring's 2 cm so the ring
//     always draws over the grid it lands on.
//   * World-fixed and static, like the cube/panel:
//     the locomotion offset moves the camera over
//     the grid, never the grid with the camera, or
//     motion would be invisible again. In the scene
//     from creation, no toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; the line colours
//     ride the vertex colours — slate for ordinary
//     lines, red for the x axis (the z = 0 line
//     running along +x), blue for the z axis (the
//     x = 0 line running along +z) — so heading and
//     origin are readable at a glance. Own
//     buffers/entity; created before the teleport
//     marker (the marker stays last-created /
//     first-torn-down), torn down after it.
//
// Refusals are named: an empty material package, or
// grid parameters that cannot make an honest grid
// (non-finite / non-positive extent or spacing,
// extent not a whole number of spacings, line width
// swallowing the spacing, negative height). Nothing
// is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; grid creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// 1 m spacing over +/-8 m: 17 lines per direction.
constexpr double kFilamentGroundGridExtentM = 8.0;
constexpr double kFilamentGroundGridSpacingM = 1.0;
// 2 cm lines, 4 cm axis lines, 5 mm over y = 0
// (below the marker ring's 2 cm — header).
constexpr double kFilamentGroundGridLineHalfWidthM =
    0.01;
constexpr double kFilamentGroundGridAxisHalfWidthM =
    0.02;
constexpr double kFilamentGroundGridHeightM = 0.005;
// Vertex colours (alpha 1): slate ordinary lines,
// red x axis, blue z axis.
constexpr double kFilamentGroundGridLineColor[4] = {
    0.35, 0.45, 0.55, 1.0};
constexpr double kFilamentGroundGridXAxisColor[4] = {
    0.9, 0.3, 0.25, 1.0};
constexpr double kFilamentGroundGridZAxisColor[4] = {
    0.3, 0.5, 1.0, 1.0};

constexpr size_t kFilamentGroundGridLinesPerDirection =
    17;
constexpr size_t kFilamentGroundGridLineCount =
    kFilamentGroundGridLinesPerDirection * 2;
constexpr size_t kFilamentGroundGridVertexCount =
    kFilamentGroundGridLineCount * 4;
constexpr size_t kFilamentGroundGridIndexCount =
    kFilamentGroundGridLineCount * 6;

// Grid shape inputs; defaults are the shipped grid.
// A parameter set that cannot make an honest grid is
// refused by name (header), never clamped.
struct FilamentGroundGridParams {
    double extent_m = kFilamentGroundGridExtentM;
    double spacing_m = kFilamentGroundGridSpacingM;
    double line_half_width_m =
        kFilamentGroundGridLineHalfWidthM;
    double axis_half_width_m =
        kFilamentGroundGridAxisHalfWidthM;
    double height_m = kFilamentGroundGridHeightM;
};

enum class FilamentGroundGridCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentGroundGridTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: merged line quads (same
// interleaved pos3+colour4 layout as the cube), the
// white instance colour, local bounding box (the
// quads already sit at world height; the entity
// transform is identity), and the creation/teardown
// orders the scene executes. The material itself is
// the cube's (shared); the plan still blocks by name
// on an empty material package, because without it
// there is no material to instance.
struct FilamentGroundGridPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    size_t lines_per_direction = 0;
    FilamentGroundGridParams params;
    std::vector<FilamentGroundGridCreateStep>
        creation_order;
    std::vector<FilamentGroundGridTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
    size_t line_count() const {
        return lines_per_direction * 2;
    }
};

FilamentGroundGridPlan build_filament_ground_grid_plan(
    size_t material_package_size,
    const FilamentGroundGridParams& params =
        FilamentGroundGridParams());

std::string filament_ground_grid_plan_summary(
    const FilamentGroundGridPlan& plan);

}  // namespace lpoculus
