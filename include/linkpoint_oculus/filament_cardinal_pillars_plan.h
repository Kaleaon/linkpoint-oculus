// filament_cardinal_pillars_plan.h — M19.45:
// cardinal pillars, planned without Filament
// headers. Four vertical box pillars at the grid
// edge cardinal points, so heading has a reference
// that stays visible above the ground plane after
// a snap turn or teleport: the origin arrow and
// distance rings lie flat and leave the view when
// the gaze lifts or the camera moves off spawn,
// but a 1.6 m pillar at each cardinal point reads
// over the grid from anywhere inside it.
//
// Space decisions, stated once and harness-pinned:
//   * Centres at distance 8 m: north (0, -8), east
//     (8, 0), south (0, 8), west (-8, 0) in XZ —
//     the grid's +/-8 m edge, on the outermost
//     distance ring, short of the 10 m teleport
//     maximum. North is -z, matching the origin
//     marker's arrow.
//   * Each pillar is a box 0.18 x 0.18 m footprint,
//     1.6 m tall from a base at y = 0 (top at
//     y = 1.6, roughly eye height standing), so it
//     stands on the ground plane rather than
//     floating or sinking. All six faces are
//     emitted with outward winding (the material's
//     back-face culling keeps the interior
//     invisible); corners are shared because the
//     colour is uniform per pillar and the vertex
//     layout carries no normals.
//   * World-fixed and static, like the grid, the
//     origin marker, and the rings: the locomotion
//     offset moves the camera past the pillars,
//     never the pillars with the camera, or they
//     would stop marking heading. In the scene
//     from creation, no toggle, no per-frame
//     update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; the colours ride
//     the vertex colours — north orange (the origin
//     marker head's orange, so flat arrow and tall
//     pillar agree), east teal, south muted purple,
//     west amber: four hues no other scene element
//     uses, so a pillar's colour alone names its
//     heading. Own buffers/entity; created after
//     the distance rings and before the controller
//     grips (the teleport marker stays
//     last-created / first-torn-down), torn down
//     after the grips, before the distance rings.
//
// Refusals are named: an empty material package, or
// pillar parameters that cannot make honest
// pillars (non-finite / non-positive distance,
// footprint, or height, footprint at least the
// distance, sunk base). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; pillar creation/rendering is not
// exercised without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// Distance 8 m (grid edge), footprint 0.18 m,
// height 1.6 m from base y = 0.
constexpr double kFilamentCardinalPillarDistanceM =
    8.0;
constexpr size_t kFilamentCardinalPillarCount = 4;
constexpr double kFilamentCardinalPillarFootprintM =
    0.18;
constexpr double kFilamentCardinalPillarHeightM = 1.6;
constexpr double kFilamentCardinalPillarBaseYM = 0.0;
// Vertex colours (alpha 1), in creation order
// north / east / south / west: orange (the origin
// marker head's), teal, muted purple, amber.
constexpr double kFilamentCardinalPillarNorthColor[4] =
    {1.0, 0.45, 0.05, 1.0};
constexpr double kFilamentCardinalPillarEastColor[4] =
    {0.05, 0.75, 0.70, 1.0};
constexpr double kFilamentCardinalPillarSouthColor[4] =
    {0.55, 0.40, 0.75, 1.0};
constexpr double kFilamentCardinalPillarWestColor[4] =
    {0.90, 0.62, 0.08, 1.0};

// Per pillar: 8 shared corners, 12 triangles
// (6 faces) = 36 indices.
constexpr size_t kFilamentCardinalPillarVertexCount =
    kFilamentCardinalPillarCount * 8;
constexpr size_t kFilamentCardinalPillarIndexCount =
    kFilamentCardinalPillarCount * 36;

// Pillar shape inputs; defaults are the shipped
// pillars. A parameter set that cannot make honest
// pillars is refused by name (header), never
// clamped.
struct FilamentCardinalPillarsParams {
    double distance_m =
        kFilamentCardinalPillarDistanceM;
    double footprint_m =
        kFilamentCardinalPillarFootprintM;
    double height_m = kFilamentCardinalPillarHeightM;
    double base_y_m = kFilamentCardinalPillarBaseYM;
};

enum class FilamentCardinalPillarsCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentCardinalPillarsTeardownStep {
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
// pillars already sit at world positions; the
// entity transform is identity), and the creation
// / teardown orders the scene executes. The
// material itself is the cube's (shared); the plan
// still blocks by name on an empty material
// package, because without it there is no material
// to instance.
struct FilamentCardinalPillarsPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentCardinalPillarsParams params;
    std::vector<FilamentCardinalPillarsCreateStep>
        creation_order;
    std::vector<FilamentCardinalPillarsTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentCardinalPillarsPlan
build_filament_cardinal_pillars_plan(
    size_t material_package_size,
    const FilamentCardinalPillarsParams& params =
        FilamentCardinalPillarsParams());

std::string filament_cardinal_pillars_plan_summary(
    const FilamentCardinalPillarsPlan& plan);

}  // namespace lpoculus
