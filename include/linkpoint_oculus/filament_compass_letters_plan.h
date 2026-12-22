// filament_compass_letters_plan.h — M19.46:
// compass letters, planned without Filament
// headers. One 5x7 bitmap letter (N / E / S / W)
// floats above each cardinal pillar, so heading
// has a name as well as a colour: a pillar's hue
// alone asks the wearer to memorise the mapping,
// but the letter says it outright, readable from
// anywhere inside the grid after a snap turn or
// teleport.
//
// Space decisions, stated once and harness-pinned:
//   * Each letter is centred over its pillar at
//     the pillar distance (8 m: north (0, -8),
//     east (8, 0), south (0, 8), west (-8, 0) in
//     XZ; north is -z, matching the pillars), at
//     centre height 1.95 m — above the 1.6 m
//     pillar top, with the letter's bottom edge
//     clear of it.
//   * Glyph pixels are 0.06 m, so a letter spans
//     0.30 x 0.42 m: legible across the grid
//     without dwarfing its pillar. Lit pixels are
//     quads from the panel's built-in 5x7 glyphs
//     (filament_panel_plan.h), one quad per lit
//     pixel, no merged runs — the same glyphs the
//     panel labels use, so the alphabet is one
//     table, not two.
//   * Each letter plane faces the world origin
//     (inward): the north letter faces +z, east
//     -x, south -z, west +x, wound CCW seen from
//     the origin side, columns ordered so the
//     letter reads correctly (not mirrored) from
//     the origin. A wearer who teleports outside
//     the grid sees the backs culled — the letters
//     address the play space, like the pillars
//     mark its edge.
//   * World-fixed and static, like the grid, the
//     origin marker, the rings, and the pillars:
//     the locomotion offset moves the camera past
//     the letters, never the letters with the
//     camera, or they would stop naming heading.
//     In the scene from creation, no toggle, no
//     per-frame update.
//   * Shared cube material (materials/cube.mat,
//     embedded) with white uColor; each letter's
//     colour rides the vertex colours and is its
//     pillar's colour (north orange, east teal,
//     south muted purple, west amber), so letter
//     and pillar agree. Own buffers/entity;
//     created after the cardinal pillars and
//     before the controller grips (the teleport
//     marker stays last-created /
//     first-torn-down), torn down after the
//     grips, before the cardinal pillars.
//
// Refusals are named: an empty material package,
// or letter parameters that cannot make honest
// letters (non-finite / non-positive distance or
// pixel, centre height not above the pillar top
// or non-finite, a letter with no built-in glyph,
// not exactly one letter per cardinal point).
// Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; letter creation/rendering is not
// exercised without a runtime answering.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cardinal_pillars_plan.h"
#include "linkpoint_oculus/filament_cube_plan.h"

namespace lpoculus {

// One letter per cardinal point, in creation
// order north / east / south / west.
constexpr const char* kFilamentCompassLetters = "NESW";
constexpr size_t kFilamentCompassLetterCount =
    kFilamentCardinalPillarCount;
// Distance matches the pillars (grid edge), pixel
// 0.06 m (letter 0.30 x 0.42 m), centre 1.95 m
// (above the 1.6 m pillar top).
constexpr double kFilamentCompassLetterDistanceM =
    kFilamentCardinalPillarDistanceM;
constexpr double kFilamentCompassLetterPixelM = 0.06;
constexpr double kFilamentCompassLetterCenterYM = 1.95;

// Letter shape inputs; defaults are the shipped
// letters. A parameter set that cannot make
// honest letters is refused by name (header),
// never clamped. letters names one glyph per
// cardinal point, north / east / south / west.
struct FilamentCompassLettersParams {
    double distance_m =
        kFilamentCompassLetterDistanceM;
    double pixel_m = kFilamentCompassLetterPixelM;
    double center_y_m =
        kFilamentCompassLetterCenterYM;
    const char* letters = kFilamentCompassLetters;
};

enum class FilamentCompassLettersCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentCompassLettersTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: four glyph-quad letters
// (same interleaved pos3+colour4 layout as the
// cube, four vertices and six indices per lit
// pixel), the white instance colour, local
// bounding box (the letters already sit at world
// positions; the entity transform is identity),
// per-letter quad counts in creation order, and
// the creation / teardown orders the scene
// executes. The material itself is the cube's
// (shared); the plan still blocks by name on an
// empty material package, because without it
// there is no material to instance.
struct FilamentCompassLettersPlan {
    std::vector<FilamentCubeVertex> vertices;
    std::vector<uint32_t> indices;
    size_t letter_quad_counts
        [kFilamentCompassLetterCount] = {0, 0, 0, 0};
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.0, 0.0, 0.0};
    FilamentCompassLettersParams params;
    std::vector<FilamentCompassLettersCreateStep>
        creation_order;
    std::vector<FilamentCompassLettersTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentCompassLettersPlan
build_filament_compass_letters_plan(
    size_t material_package_size,
    const FilamentCompassLettersParams& params =
        FilamentCompassLettersParams());

std::string filament_compass_letters_plan_summary(
    const FilamentCompassLettersPlan& plan);

}  // namespace lpoculus
