// filament_ray_plan.h — M19.35: controller aim rays
// for the Filament scene, planned without Filament
// headers. The M3 laser pointer becomes visible: one
// thin stretched box per hand from the Touch aim pose
// along its forward direction, so the wearer sees
// where each controller points (the teleport aim of
// M19.32, drawn).
//
// Space decisions, stated once and harness-pinned:
//   * Aim input is the finished InputSession's SL-seam
//     ray (aim_ray, xr_input.h), converted SL->XR with
//     the same (x,y,z) -> (-y,z,-x) map the cube leg
//     and the M19.32 teleport aim use. After conversion
//     the ray lives in OpenXR reference space, exactly
//     as located — pre-offset.
//   * The ray is then carried by the locomotion offset
//     (FilamentLocomotionState::carry_reference_*),
//     the same offset * located composition the camera
//     gets (M19.31) and the same carry the teleport
//     target resolution applies (M19.32). Content (the
//     cube) is world-fixed and does not move; the hand
//     is part of the user's rig, so its ray must ride
//     the offset or it would detach from the hand the
//     moment smooth move / snap / teleport shifts the
//     view. Origin is therefore post-offset in the
//     world matrix; direction is yaw-carried only.
//   * Local geometry is a unit box: x/y in [-0.5, 0.5],
//     z in [-1, 0] — origin at the hand, length along
//     local -z (the forward convention). The world
//     matrix scales x/y by the thickness and z by the
//     length, so the far cap lands at
//     origin + length * direction. Roll about the ray
//     is arbitrary (square cross-section, uniform
//     vertex colour, so it is invisible); the basis is
//     built deterministically from the carried
//     direction with a fixed up hint.
//   * Both hands share the cube's unlit material
//     (materials/cube.mat, embedded) with their own
//     material instance each for the hand colour;
//     vertex colours are white so uColor is the ray
//     colour unshaded. Geometry/buffers are the rays'
//     own (the cube's are SceneConfig-sized).
//   * Entities are created out of the scene: a hand
//     with no valid aim shows nothing. The scene adds
//     a hand's entity on the first frame its ray is
//     shown and removes it when the aim goes absent/
//     invalid — visibility is per-frame truth, never
//     a stale ray.
//
// Refusals are named per hand: absent aim (pose flags
// invalid), invalid pose (aim_ray refuses), non-finite
// or non-unit direction. Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; ray creation/rendering is not exercised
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

// Ray dimensions: 3 m long (past the 1.5 m spike
// cube, short of the 10 m teleport cap), 1 cm thick.
constexpr double kFilamentRayLengthM = 3.0;
constexpr double kFilamentRayThicknessM = 0.01;
// Per-hand uColor (alpha 1): left cyan, right amber —
// distinct from the orange cube and from each other.
constexpr double kFilamentRayLeftColor[4] = {0.2, 0.8,
                                             1.0, 1.0};
constexpr double kFilamentRayRightColor[4] = {1.0, 0.6,
                                              0.2, 1.0};

constexpr size_t kFilamentRayVertexCount = 24;
constexpr size_t kFilamentRayIndexCount = 36;

enum class FilamentRayCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateLeftInstance,
    kCreateLeftEntityTransform,
    kCreateLeftRenderable,
    kCreateRightInstance,
    kCreateRightEntityTransform,
    kCreateRightRenderable,
};

enum class FilamentRayTeardownStep {
    kRemoveRightFromScene,
    kDestroyRightRenderable,
    kDestroyRightTransformEntity,
    kDestroyRightInstance,
    kRemoveLeftFromScene,
    kDestroyLeftRenderable,
    kDestroyLeftTransformEntity,
    kDestroyLeftInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: unit-box geometry (same
// interleaved pos3+colour4 layout as the cube),
// per-hand colours, bounding box in local space, and
// the creation/teardown orders the scene executes.
// The material itself is the cube's (shared); the
// plan still blocks by name on an empty material
// package, because without it there is no material
// to instance.
struct FilamentRayPlan {
    std::array<FilamentCubeVertex, kFilamentRayVertexCount>
        vertices{};
    std::array<uint32_t, kFilamentRayIndexCount> indices{};
    double u_colors[2][4] = {{0.2, 0.8, 1.0, 1.0},
                             {1.0, 0.6, 0.2, 1.0}};
    double bounding_center[3] = {0.0, 0.0, -0.5};
    double bounding_half_extent[3] = {0.5, 0.5, 0.5};
    std::vector<FilamentRayCreateStep> creation_order;
    std::vector<FilamentRayTeardownStep> teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentRayPlan build_filament_ray_plan(
    size_t material_package_size);

std::string filament_ray_plan_summary(
    const FilamentRayPlan& plan);

// One hand's ray this frame. visible false = hidden,
// `blocker` names why (absent/invalid aim); the
// matrix/origin/direction then hold no claim.
// origin/direction are the post-offset world ray the
// matrix encodes (direction unit).
struct FilamentRayHandPlan {
    bool visible = false;
    double world_matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                               0, 0, 1, 0, 0, 0, 0, 1};
    double origin[3] = {0.0, 0.0, 0.0};
    double direction[3] = {0.0, 0.0, -1.0};
    std::string blocker;
};

struct FilamentRayFramePlan {
    std::array<FilamentRayHandPlan, 2> hands;

    int shown_count() const {
        return (hands[0].visible ? 1 : 0) +
               (hands[1].visible ? 1 : 0);
    }
};

// Column-major world matrix for one ray whose origin/
// direction are in OpenXR reference space (pre-offset,
// as located): carried by the locomotion offset, then
// basis * scale(thickness, thickness, length) with
// the origin as translation. Refuses by name (false,
// *out untouched) a null out, a non-finite origin or
// direction, or a direction whose norm is outside
// [0.9, 1.1] (inside the band it is renormalised
// exactly, the camera/teleport convention).
bool filament_ray_world_matrix(
    const double origin_xr[3],
    const double direction_xr[3],
    const FilamentLocomotionState& locomotion,
    double out_column_major[16],
    std::string* error = nullptr);

// Both hands' rays from the finished input frame:
// aim_ray per hand, SL->XR conversion, offset carry.
// A hand whose pose flags are invalid is absent; a
// pose aim_ray refuses (non-finite / non-unit) is
// invalid — named distinctly, hidden either way.
FilamentRayFramePlan build_filament_ray_frame_plan(
    const InputSession& input,
    const FilamentLocomotionState& locomotion);

// One human line, e.g. "aim rays shown left+right",
// "aim ray shown left, right hidden: <blocker>", or
// "aim rays hidden: left <blocker>, right <blocker>".
std::string filament_ray_frame_summary(
    const FilamentRayFramePlan& plan);

}  // namespace lpoculus
