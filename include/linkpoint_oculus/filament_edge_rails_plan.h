// filament_edge_rails_plan.h — M19.48:
// boundary edge rails, planned without Filament
// headers. Four horizontal box rails connect the
// M19.47 corner posts along the grid perimeter
// edges, so the boundary / teleport limit reads
// as a continuous perimeter, not just corner and
// cardinal points: the posts mark where the
// boundary turns, the rails mark the lines
// between them.
//
// Space decisions, stated once and harness-pinned:
//   * One rail centred on each perimeter edge,
//     creation order north (z = -8), east
//     (x = +8), south (z = +8), west (x = -8) —
//     north is -z, matching the origin marker's
//     arrow, the cardinal pillars, and the corner
//     posts.
//   * Each rail spans corner to corner: length
//     2 * half-extent + the corner-post footprint
//     (16.14 m at the defaults), centred on its
//     edge, so its ends meet / overlap the posts
//     and sit flush with their outer faces.
//     Cross-section 0.10 m wide (horizontal,
//     perpendicular to the edge) x 0.10 m tall,
//     top at the corner-post top 1.1 m, so the
//     rail occupies y in [1.0, 1.1] and reads as
//     a cap joining the post tops. All six faces
//     are emitted with outward winding (the
//     material's back-face culling keeps the
//     interior invisible); corners are shared
//     because the colour is uniform and the vertex
//     layout carries no normals.
//   * World-fixed and static, like the grid, the
//     origin marker, the rings, the pillars, the
//     letters, and the posts: the locomotion
//     offset moves the camera past the rails,
//     never the rails with the camera, or they
//     would stop marking the boundary. In the
//     scene from creation, no toggle, no per-frame
//     update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; one uniform
//     pale slate vertex colour matching the corner
//     posts for all four rails — the perimeter is
//     one thing, and deliberately not a heading
//     colour, because an edge is not a heading.
//     Own buffers/entity; created after the corner
//     posts and before the controller grips (the
//     teleport marker stays last-created /
//     first-torn-down), torn down after the grips,
//     before the corner posts.
//
// Refusals are named: an empty material package,
// or rail parameters that cannot make honest
// rails (non-finite / non-positive half-extent,
// width, height, or top, width at least twice
// the half-extent so opposite rails would meet,
// height above the top so the rail would sink
// below y = 0). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; rail creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_corner_posts_plan.h"
#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// Half-extent 8 m (grid edge), cross-section
// 0.10 x 0.10 m, top at the corner-post top.
constexpr double kFilamentEdgeRailHalfExtentM = 8.0;
constexpr size_t kFilamentEdgeRailCount = 4;
constexpr double kFilamentEdgeRailWidthM = 0.10;
constexpr double kFilamentEdgeRailHeightM = 0.10;
constexpr double kFilamentEdgeRailTopYM =
    kFilamentCornerPostBaseYM +
    kFilamentCornerPostHeightM;
// Uniform vertex colour (alpha 1), all four
// rails: pale slate, matching the corner posts.
constexpr double kFilamentEdgeRailColor[4] = {
    0.75, 0.80, 0.85, 1.0};

// Per rail: 8 shared corners, 12 triangles
// (6 faces) = 36 indices.
constexpr size_t kFilamentEdgeRailVertexCount =
    kFilamentEdgeRailCount * 8;
constexpr size_t kFilamentEdgeRailIndexCount =
    kFilamentEdgeRailCount * 36;

// Rail shape inputs; defaults are the shipped
// rails. The span is derived (2 * half-extent +
// corner-post footprint), never a free input, so
// the ends always meet the posts. A parameter
// set that cannot make honest rails is refused
// by name (header), never clamped.
struct FilamentEdgeRailsParams {
    double half_extent_m =
        kFilamentEdgeRailHalfExtentM;
    double width_m = kFilamentEdgeRailWidthM;
    double height_m = kFilamentEdgeRailHeightM;
    double top_y_m = kFilamentEdgeRailTopYM;
};

enum class FilamentEdgeRailsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentEdgeRailsTeardownStep {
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
// (the rails already sit at world positions; the
// entity transform is identity), and the creation
// / teardown orders the scene executes. The
// material itself is the cube's (shared); the
// plan still blocks by name on an empty material
// package, because without it there is no
// material to instance.
struct FilamentEdgeRailsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentEdgeRailsParams params;
    std::vector<FilamentEdgeRailsCreateStep>
        creation_order;
    std::vector<FilamentEdgeRailsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentEdgeRailsPlan build_filament_edge_rails_plan(
    size_t material_package_size,
    const FilamentEdgeRailsParams& params =
        FilamentEdgeRailsParams());

std::string filament_edge_rails_plan_summary(
    const FilamentEdgeRailsPlan& plan);

}  // namespace lpoculus
