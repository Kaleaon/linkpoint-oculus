// filament_corner_caps_plan.h — M19.50:
// boundary corner caps, planned without Filament
// headers. Four flat amber box caps sit centred
// atop the M19.47 corner posts, so each corner
// where the M19.48 edge rails and M19.49 floor
// strips meet carries a visible cap at post-top
// height: the rails and strips mark the edges,
// the caps mark where the boundary turns.
//
// Space decisions, stated once and harness-pinned:
//   * Centres atop the corner posts at the grid
//     corners (+/-8, +/-8) in XZ, creation order
//     NE (8, -8), SE (8, 8), SW (-8, 8),
//     NW (-8, -8) — matching the posts, north
//     is -z.
//   * Each cap is a box 0.22 x 0.22 m footprint
//     (overhanging the 0.14 m post on every side),
//     0.06 m tall sitting on the post top: base
//     y = 1.1 m (post base + post height), top
//     y = 1.16 m. All six faces are emitted with
//     outward winding (the material's back-face
//     culling keeps the interior invisible);
//     corners are shared because the colour is
//     uniform and the vertex layout carries no
//     normals.
//   * World-fixed and static, like the grid, the
//     origin marker, the rings, the pillars, the
//     letters, the posts, the rails, and the
//     strips: the locomotion offset moves the
//     camera past the caps, never the caps with
//     the camera, or they would stop marking the
//     boundary. In the scene from creation, no
//     toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     amber vertex colour for all four caps —
//     matching the floor strips' amber warning,
//     deliberately not the posts'/rails' pale
//     slate, because the cap is the warning
//     accent where the edges meet, and
//     deliberately not a heading colour, because
//     a corner is not a heading. Own
//     buffers/entity; created after the floor
//     strips and before the controller grips
//     (the teleport marker stays last-created /
//     first-torn-down), torn down after the
//     grips, before the floor strips.
//
// Refusals are named: an empty material package,
// or cap parameters that cannot make honest caps
// (non-finite / non-positive half-extent, size,
// height, or base height, size at least twice
// the half-extent so opposite caps would meet,
// size no wider than the post footprint so the
// cap would not overhang the post it caps,
// height at least the base height so the cap
// would stand as tall as the post under it).
// Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; cap creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_corner_posts_plan.h"
#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// Half-extent 8 m (grid edge / post centres),
// footprint 0.22 m, height 0.06 m on the post
// top (base y = post base + post height = 1.1).
constexpr double kFilamentCornerCapHalfExtentM =
    kFilamentCornerPostHalfExtentM;
constexpr size_t kFilamentCornerCapCount = 4;
constexpr double kFilamentCornerCapSizeM = 0.22;
constexpr double kFilamentCornerCapHeightM = 0.06;
constexpr double kFilamentCornerCapBaseYM =
    kFilamentCornerPostBaseYM +
    kFilamentCornerPostHeightM;
// Uniform vertex colour (alpha 1), all four caps:
// amber warning, matching the floor strips.
constexpr double kFilamentCornerCapColor[4] = {
    0.95, 0.65, 0.15, 1.0};

// Per cap: 8 shared corners, 12 triangles
// (6 faces) = 36 indices.
constexpr size_t kFilamentCornerCapVertexCount =
    kFilamentCornerCapCount * 8;
constexpr size_t kFilamentCornerCapIndexCount =
    kFilamentCornerCapCount * 36;

// Cap shape inputs; defaults are the shipped
// caps. A parameter set that cannot make honest
// caps is refused by name (header), never
// clamped.
struct FilamentCornerCapsParams {
    double half_extent_m =
        kFilamentCornerCapHalfExtentM;
    double size_m = kFilamentCornerCapSizeM;
    double height_m = kFilamentCornerCapHeightM;
    double base_y_m = kFilamentCornerCapBaseYM;
};

enum class FilamentCornerCapsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentCornerCapsTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: four boxes (same
// interleaved pos3+colour4 layout as the cube),
// the white instance colour, local bounding box
// (the caps already sit at world positions; the
// entity transform is identity), and the creation
// / teardown orders the scene executes. The
// material itself is the cube's (shared); the
// plan still blocks by name on an empty material
// package, because without it there is no
// material to instance.
struct FilamentCornerCapsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentCornerCapsParams params;
    std::vector<FilamentCornerCapsCreateStep>
        creation_order;
    std::vector<FilamentCornerCapsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentCornerCapsPlan
build_filament_corner_caps_plan(
    size_t material_package_size,
    const FilamentCornerCapsParams& params =
        FilamentCornerCapsParams());

std::string filament_corner_caps_plan_summary(
    const FilamentCornerCapsPlan& plan);

}  // namespace lpoculus
