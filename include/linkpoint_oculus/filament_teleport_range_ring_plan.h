// filament_teleport_range_ring_plan.h — M19.51:
// teleport max-range ring, planned without
// Filament headers. The M19.44 distance rings mark
// 2/4/6/8 m from spawn, but the teleport maximum
// is 10 m (filament_frame_plan.h
// max_teleport_distance_m), so the actual reach
// limit was invisible: a max-range landing reads
// only as "beyond the outermost ring". This ring
// sits exactly at that limit.
//
// Space decisions, stated once and harness-pinned:
//   * Radius 10 m centred at the world origin,
//     matching the teleport maximum, so aiming at
//     or past the ring is aiming at or past the
//     farthest a teleport can land. The strip is
//     0.08 m wide centred on the radius (inner
//     9.96, outer 10.04) — twice the distance
//     rings' width, because this is a limit, not
//     a scale mark.
//   * Dashed: 128 segments around the circle,
//     alternate segments present, so 64 dashes
//     with 64 gaps. Dashes read as a limit you may
//     not cross rather than another solid scale
//     ring, and stay distinct from the solid
//     distance rings at a glance. Each dash is its
//     own quad; top face CCW seen from above (+y
//     normal; the material's back-face culling
//     keeps the underside invisible).
//   * Height y = 0.0085: above the distance
//     rings' 0.007 (and the floor strips' 0.008)
//     so the limit draws over both where they
//     cross it, below the origin marker's 0.01 so
//     the north arrow still draws over it.
//   * World-fixed and static, like the grid, the
//     origin marker, and the distance rings: the
//     locomotion offset moves the camera over the
//     ring, never the ring with the camera, or it
//     would stop marking reach from spawn. In the
//     scene from creation, no toggle, no per-frame
//     update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     muted red vertex colour — deliberately not
//     the rings' blue-grey, the strips'/caps'
//     amber, or the marker's green, because the
//     reach limit is its own warning. Own
//     buffers/entity; created after the corner
//     caps and before the controller grips (the
//     teleport marker stays last-created /
//     first-torn-down), torn down after the grips,
//     before the corner caps.
//
// Refusals are named: an empty material package,
// or ring parameters that cannot make an honest
// dashed ring (non-finite / non-positive radius
// or strip width, strip width at least the
// radius, non-finite / non-positive height,
// height at or above the origin marker's 0.01 m,
// segment count too low to read as a ring, odd
// segment count so the dashes cannot alternate
// evenly around the circle). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; ring creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_origin_marker_plan.h"

namespace lpoculus {

// Radius 10 m (the teleport maximum), strip width
// 0.08 m, height 8.5 mm (between the distance
// rings' 7 mm / floor strips' 8 mm and the origin
// marker's 1 cm — header), 128 segments of which
// alternate ones are present (64 dashes).
constexpr double kFilamentTeleportRangeRingRadiusM =
    10.0;
constexpr double kFilamentTeleportRangeRingWidthM =
    0.08;
constexpr double kFilamentTeleportRangeRingHeightM =
    0.0085;
// Exclusive height ceiling: the origin marker's
// height, so the ring never draws over it.
constexpr double
    kFilamentTeleportRangeRingMaxHeightM =
        kFilamentOriginMarkerHeightM;
constexpr size_t kFilamentTeleportRangeRingSegments =
    128;
constexpr size_t
    kFilamentTeleportRangeRingMinSegments = 24;
constexpr size_t kFilamentTeleportRangeRingDashCount =
    kFilamentTeleportRangeRingSegments / 2;
// Uniform vertex colour (alpha 1): muted red.
constexpr double kFilamentTeleportRangeRingColor[4] = {
    0.72, 0.28, 0.24, 1.0};

// Per dash: 4 corners, 2 triangles = 6 indices.
constexpr size_t
    kFilamentTeleportRangeRingVertexCount =
        kFilamentTeleportRangeRingDashCount * 4;
constexpr size_t
    kFilamentTeleportRangeRingIndexCount =
        kFilamentTeleportRangeRingDashCount * 6;

// Ring shape inputs; defaults are the shipped
// ring. A parameter set that cannot make an
// honest dashed ring is refused by name (header),
// never clamped.
struct FilamentTeleportRangeRingParams {
    double radius_m =
        kFilamentTeleportRangeRingRadiusM;
    double width_m = kFilamentTeleportRangeRingWidthM;
    double height_m =
        kFilamentTeleportRangeRingHeightM;
    size_t segments =
        kFilamentTeleportRangeRingSegments;
};

enum class FilamentTeleportRangeRingCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentTeleportRangeRingTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: dashed annulus quads (same
// interleaved pos3+colour4 layout as the cube),
// the white instance colour, local bounding box
// (the ring already sits at world height; the
// entity transform is identity), and the creation
// / teardown orders the scene executes. The
// material itself is the cube's (shared); the plan
// still blocks by name on an empty material
// package, because without it there is no material
// to instance.
struct FilamentTeleportRangeRingPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentTeleportRangeRingParams params;
    std::vector<FilamentTeleportRangeRingCreateStep>
        creation_order;
    std::vector<FilamentTeleportRangeRingTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentTeleportRangeRingPlan
build_filament_teleport_range_ring_plan(
    size_t material_package_size,
    const FilamentTeleportRangeRingParams& params =
        FilamentTeleportRangeRingParams());

std::string filament_teleport_range_ring_plan_summary(
    const FilamentTeleportRangeRingPlan& plan);

}  // namespace lpoculus
