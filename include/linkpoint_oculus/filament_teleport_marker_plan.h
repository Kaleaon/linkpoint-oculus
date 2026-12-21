// filament_teleport_marker_plan.h — M19.39: the
// teleport landing marker, planned without Filament
// headers. While a teleport is squeeze-armed (not yet
// fired), a flat ring on the ground marks the exact
// spot the fired teleport would land, so the wearer
// sees the target before committing the trigger.
//
// Space decisions, stated once and harness-pinned:
//   * The target comes from the ONE shared resolution
//     (FilamentLocomotionState::preview_teleport_target,
//     filament_frame_plan.h): the armed hand's aim
//     (filament_teleport_preview_aim_from_input, left
//     wins ties — the firing rule) carried into offset
//     world space and intersected with y = 0, max
//     distance checked from the head's ground
//     projection. Preview == fired landing by
//     construction; previewing mutates no state.
//   * The marker is WORLD-FIXED: the resolution's
//     target already includes the locomotion carry,
//     so the world matrix is a plain translation to
//     (target.x, height, target.z) — never carried a
//     second time, unlike the aim rays (the hand rides
//     the rig; the landing spot is a place in the
//     world, like the cube/panel). The frame leg
//     therefore builds it against the PRE-frame offset
//     snapshot, the same state a teleport fired this
//     frame resolves against, before move/snap apply.
//   * Geometry is a flat annulus in the local XZ
//     plane (y = 0), inner radius 0.22 m, outer
//     0.30 m, 32 segments, top face CCW seen from
//     above (+y normal; the material's back-face
//     culling keeps the underside invisible). The
//     matrix lifts it 2 cm above the ground plane so
//     it never z-fights the y = 0 target plane.
//   * Shared cube material (materials/cube.mat,
//     embedded) with its own instance: green uColor,
//     distinct from the cyan/amber rays, the orange
//     cube, and the panel hues; vertex colours white.
//     Own buffers/entity, created out of the scene —
//     shown only on frames the preview resolves,
//     removed the frame it stops (not armed, fired,
//     invalid aim, non-converted frame), never stale.
//
// Refusals are named: not armed / already fired /
// armed hand unnamed or pose invalid (the preview aim
// builder), or the fired path's own blockers (ray
// does not point at the ground, meets it behind the
// controller, past the max distance, aim not finite /
// not unit). Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; marker creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_frame_plan.h"
#include "linkpoint_oculus/xr_input.h"

namespace lpoculus {

// Ring dimensions: 0.44 m hole, 0.60 m across — about
// a stance width, readable at the 10 m teleport cap —
// lifted 2 cm over the ground plane.
constexpr double kFilamentTeleportMarkerInnerRadiusM = 0.22;
constexpr double kFilamentTeleportMarkerOuterRadiusM = 0.30;
constexpr double kFilamentTeleportMarkerHeightM = 0.02;
constexpr size_t kFilamentTeleportMarkerSegments = 32;
// uColor (alpha 1): green — go/land, distinct from
// every other scene hue.
constexpr double kFilamentTeleportMarkerColor[4] = {
    0.2, 1.0, 0.45, 1.0};

constexpr size_t kFilamentTeleportMarkerVertexCount =
    kFilamentTeleportMarkerSegments * 2;
constexpr size_t kFilamentTeleportMarkerIndexCount =
    kFilamentTeleportMarkerSegments * 6;

enum class FilamentTeleportMarkerCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
};

enum class FilamentTeleportMarkerTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: annulus geometry (same
// interleaved pos3+colour4 layout as the cube), the
// green instance colour, local bounding box, and the
// creation/teardown orders the scene executes. The
// material itself is the cube's (shared); the plan
// still blocks by name on an empty material package,
// because without it there is no material to instance.
struct FilamentTeleportMarkerPlan {
    std::array<FilamentCubeVertex,
               kFilamentTeleportMarkerVertexCount>
        vertices{};
    std::array<uint32_t,
               kFilamentTeleportMarkerIndexCount>
        indices{};
    double u_color[4] = {0.2, 1.0, 0.45, 1.0};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {
        kFilamentTeleportMarkerOuterRadiusM, 0.01,
        kFilamentTeleportMarkerOuterRadiusM};
    std::vector<FilamentTeleportMarkerCreateStep>
        creation_order;
    std::vector<FilamentTeleportMarkerTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentTeleportMarkerPlan
build_filament_teleport_marker_plan(
    size_t material_package_size);

std::string filament_teleport_marker_plan_summary(
    const FilamentTeleportMarkerPlan& plan);

// One frame's marker. visible false = hidden,
// `blocker` names why (not armed / fired / invalid
// aim); target/matrix then hold no claim. When
// visible, `hand` is the armed hand previewed,
// `target` the offset-world ground point a fired
// teleport would land the head on (y = 0), and
// world_matrix the translation to (target.x, height,
// target.z) — world-fixed, no second carry (header).
struct FilamentTeleportMarkerFramePlan {
    bool visible = false;
    int hand = -1;
    double target[3] = {0.0, 0.0, 0.0};
    double world_matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                               0, 0, 1, 0, 0, 0, 0, 1};
    std::string blocker;
};

// Builds the frame's marker from the finished input
// frame + located views against the PRE-frame
// locomotion state (the state a teleport fired this
// frame resolves against — pass the snapshot from
// before apply_intent, never the post-move state, or
// the marker would drift by this frame's move/snap).
// Pure: the locomotion state is read, never mutated.
FilamentTeleportMarkerFramePlan
build_filament_teleport_marker_frame_plan(
    const InputSession& input,
    const std::vector<ViewMirror>& views,
    const FilamentLocomotionState& pre_frame_locomotion);

// One human line, e.g. "teleport marker shown (left
// hand) at (0.00, -1.60) m" or "teleport marker
// hidden: <blocker>".
std::string filament_teleport_marker_frame_summary(
    const FilamentTeleportMarkerFramePlan& plan);

}  // namespace lpoculus
