// filament_distance_rings_plan.h — M19.44: distance
// rings, planned without Filament headers. Flat
// annulus rings on the ground centred at the world
// origin, so teleport aim and locomotion have a
// distance scale: the M19.40 grid gives 1 m lines,
// but a ring reads as "this far from spawn" at a
// glance in any direction, including across a snap
// turn.
//
// Space decisions, stated once and harness-pinned:
//   * Radii 2 / 4 / 6 / 8 m — inside the grid's
//     +/-8 m span and short of the 10 m teleport
//     maximum, so a max-range landing still lands
//     beyond the outermost ring and reads as such.
//     Each ring is a thin annulus strip 0.04 m wide
//     centred on its radius (inner radius - 0.02,
//     outer radius + 0.02).
//   * Height y = 0.007: above the ground grid's
//     0.005 so the rings draw over the lines they
//     cross, below the origin marker's 0.01 so the
//     north arrow still draws over the rings it
//     crosses. Top face CCW seen from above (+y
//     normal; the material's back-face culling keeps
//     the underside invisible).
//   * 96 segments per ring: at 8 m the chord sagitta
//     is ~4 mm, under the strip width, so the ring
//     reads round rather than polygonal.
//   * World-fixed and static, like the grid and the
//     origin marker: the locomotion offset moves the
//     camera over the rings, never the rings with
//     the camera, or they would stop marking distance
//     from spawn. In the scene from creation, no
//     toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; the colours ride
//     the vertex colours — muted blue-grey, brightening
//     slightly ring by ring outwards, distinct from
//     the grid's slate/red/blue, the arrow's
//     yellow/orange, and the marker's green. Own
//     buffers/entity; created after the origin marker
//     and before the controller grips (the teleport
//     marker stays last-created / first-torn-down),
//     torn down after the grips, before the origin
//     marker.
//
// Refusals are named: an empty material package, or
// ring parameters that cannot make honest rings
// (no radii, non-finite / non-positive radii,
// non-increasing radii, non-finite / non-positive
// width, width at least the smallest radius,
// adjacent rings overlapping, segment count too
// low, sunk height). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; ring creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// Radii 2/4/6/8 m, strip width 0.04 m, height 7 mm
// (between grid 5 mm and origin marker 1 cm —
// header), 96 segments per ring.
constexpr double kFilamentDistanceRingRadiiM[4] = {
    2.0, 4.0, 6.0, 8.0};
constexpr size_t kFilamentDistanceRingCount = 4;
constexpr double kFilamentDistanceRingWidthM = 0.04;
constexpr double kFilamentDistanceRingHeightM = 0.007;
constexpr size_t kFilamentDistanceRingSegments = 96;
constexpr size_t kFilamentDistanceRingMinSegments = 12;
// Vertex colours (alpha 1): muted blue-grey,
// brightening from the innermost ring outwards.
constexpr double kFilamentDistanceRingInnerColor[4] = {
    0.35, 0.42, 0.52, 1.0};
constexpr double kFilamentDistanceRingOuterColor[4] = {
    0.55, 0.63, 0.72, 1.0};

// Per ring: segments * 2 vertices (inner + outer),
// segments * 6 indices.
constexpr size_t kFilamentDistanceRingVertexCount =
    kFilamentDistanceRingCount *
    kFilamentDistanceRingSegments * 2;
constexpr size_t kFilamentDistanceRingIndexCount =
    kFilamentDistanceRingCount *
    kFilamentDistanceRingSegments * 6;

// Ring shape inputs; defaults are the shipped rings.
// A parameter set that cannot make honest rings is
// refused by name (header), never clamped.
struct FilamentDistanceRingsParams {
    std::vector<double> radii_m = {
        kFilamentDistanceRingRadiiM[0],
        kFilamentDistanceRingRadiiM[1],
        kFilamentDistanceRingRadiiM[2],
        kFilamentDistanceRingRadiiM[3]};
    double width_m = kFilamentDistanceRingWidthM;
    double height_m = kFilamentDistanceRingHeightM;
    size_t segments = kFilamentDistanceRingSegments;
};

enum class FilamentDistanceRingsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentDistanceRingsTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: annulus strips (same
// interleaved pos3+colour4 layout as the cube), the
// white instance colour, local bounding box (the
// rings already sit at world height; the entity
// transform is identity), and the creation /
// teardown orders the scene executes. The material
// itself is the cube's (shared); the plan still
// blocks by name on an empty material package,
// because without it there is no material to
// instance.
struct FilamentDistanceRingsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentDistanceRingsParams params;
    std::vector<FilamentDistanceRingsCreateStep>
        creation_order;
    std::vector<FilamentDistanceRingsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentDistanceRingsPlan
build_filament_distance_rings_plan(
    size_t material_package_size,
    const FilamentDistanceRingsParams& params =
        FilamentDistanceRingsParams());

std::string filament_distance_rings_plan_summary(
    const FilamentDistanceRingsPlan& plan);

}  // namespace lpoculus
