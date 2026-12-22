// filament_corner_posts_plan.h — M19.47:
// boundary corner posts, planned without Filament
// headers. Four short vertical box posts at the
// grid corners, so the +/-8 m boundary extent
// reads diagonally as well as at the cardinal
// points: the cardinal pillars and compass letters
// mark N/E/S/W, but looking toward a corner the
// grid edge, the outermost distance ring, and the
// teleport/locomotion limit had no upright marker.
//
// Space decisions, stated once and harness-pinned:
//   * Centres at the grid corners (+/-8, +/-8) in
//     XZ, creation order NE (8, -8), SE (8, 8),
//     SW (-8, 8), NW (-8, -8) — north is -z,
//     matching the origin marker's arrow and the
//     cardinal pillars.
//   * Each post is a box 0.14 x 0.14 m footprint,
//     1.1 m tall from a base at y = 0 — shorter
//     and slimmer than the 1.6 m cardinal pillars,
//     so the hierarchy reads: tall coloured pillars
//     name the headings, short pale posts only mark
//     where the boundary turns. All six faces are
//     emitted with outward winding (the material's
//     back-face culling keeps the interior
//     invisible); corners are shared because the
//     colour is uniform and the vertex layout
//     carries no normals.
//   * World-fixed and static, like the grid, the
//     origin marker, the rings, the pillars, and
//     the letters: the locomotion offset moves the
//     camera past the posts, never the posts with
//     the camera, or they would stop marking the
//     boundary. In the scene from creation, no
//     toggle, no per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     pale slate vertex colour for all four posts
//     — a hue no other scene element uses, and
//     deliberately not a heading colour, because
//     a corner is not a heading. Own
//     buffers/entity; created after the compass
//     letters and before the controller grips (the
//     teleport marker stays last-created /
//     first-torn-down), torn down after the grips,
//     before the compass letters.
//
// Refusals are named: an empty material package, or
// post parameters that cannot make honest posts
// (non-finite / non-positive half-extent,
// footprint, or height, footprint at least twice
// the half-extent so opposite posts would meet,
// sunk base). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; post creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// Half-extent 8 m (grid edge), footprint 0.14 m,
// height 1.1 m from base y = 0.
constexpr double kFilamentCornerPostHalfExtentM = 8.0;
constexpr size_t kFilamentCornerPostCount = 4;
constexpr double kFilamentCornerPostFootprintM = 0.14;
constexpr double kFilamentCornerPostHeightM = 1.1;
constexpr double kFilamentCornerPostBaseYM = 0.0;
// Uniform vertex colour (alpha 1), all four posts:
// pale slate.
constexpr double kFilamentCornerPostColor[4] = {
    0.75, 0.80, 0.85, 1.0};

// Per post: 8 shared corners, 12 triangles
// (6 faces) = 36 indices.
constexpr size_t kFilamentCornerPostVertexCount =
    kFilamentCornerPostCount * 8;
constexpr size_t kFilamentCornerPostIndexCount =
    kFilamentCornerPostCount * 36;

// Post shape inputs; defaults are the shipped
// posts. A parameter set that cannot make honest
// posts is refused by name (header), never
// clamped.
struct FilamentCornerPostsParams {
    double half_extent_m =
        kFilamentCornerPostHalfExtentM;
    double footprint_m =
        kFilamentCornerPostFootprintM;
    double height_m = kFilamentCornerPostHeightM;
    double base_y_m = kFilamentCornerPostBaseYM;
};

enum class FilamentCornerPostsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentCornerPostsTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: four boxes (same
// interleaved pos3+colour4 layout as the cube), the
// white instance colour, local bounding box (the
// posts already sit at world positions; the entity
// transform is identity), and the creation /
// teardown orders the scene executes. The material
// itself is the cube's (shared); the plan still
// blocks by name on an empty material package,
// because without it there is no material to
// instance.
struct FilamentCornerPostsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentCornerPostsParams params;
    std::vector<FilamentCornerPostsCreateStep>
        creation_order;
    std::vector<FilamentCornerPostsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentCornerPostsPlan
build_filament_corner_posts_plan(
    size_t material_package_size,
    const FilamentCornerPostsParams& params =
        FilamentCornerPostsParams());

std::string filament_corner_posts_plan_summary(
    const FilamentCornerPostsPlan& plan);

}  // namespace lpoculus
