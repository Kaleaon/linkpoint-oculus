// filament_controller_plan.h — M19.41: controller
// grip proxies for the Filament scene, planned
// without Filament headers. A visible grip box per
// hand so the M19.35 aim rays do not emanate from
// nowhere on the first hardware run.
//
// Space decisions, stated once and harness-pinned:
//   * The frame plan is built FROM the finished
//     FilamentRayFramePlan (filament_ray_plan.h):
//     its per-hand origin/direction are already
//     post-locomotion-offset world truth, so the
//     grip rides the same offset as the ray and the
//     camera with no second carry. A hand's grip is
//     visible exactly when its ray is visible; a
//     hidden hand copies the ray's blocker by name.
//     The frame leg builds grips from the ORIGINAL
//     ray plan, not the rays-toggle-hidden scene
//     copy: toggling rays off hides the lasers, not
//     the hands — hands are hands.
//   * Grip dimensions 0.05 x 0.05 x 0.16 m (square
//     cross-section, length along the aim). Local
//     geometry is a unit box, x/y/z in [-0.5, 0.5];
//     the world matrix scales the columns by the
//     grip dims. The grip centre sits behind the aim
//     origin: centre = origin - direction * 0.04 m,
//     so with the 0.16 m length the front tip lands
//     0.04 m ahead of the origin (the ray visibly
//     leaves the front of the grip) and the back
//     0.12 m behind it (where the hand is).
//   * Basis: the ray matrix's columns are reused —
//     right/up/backward scaled by ray thickness /
//     thickness / length — normalised back to unit
//     basis vectors, then scaled by the grip dims.
//     Grip and ray therefore share one basis by
//     construction (roll arbitrary, square
//     cross-section, as the ray plan states); the
//     backward column must agree with -direction or
//     the hand is refused by name rather than drawn
//     twisted against its own ray.
//   * Both hands share the cube's unlit material
//     (materials/cube.mat, embedded) with their own
//     material instance each; vertex colours are
//     white so uColor is the grip colour unshaded.
//     Per-hand uColors are darker shades of the ray
//     colours (left dark cyan, right dark amber) so
//     grip and ray read as one hand, distinct from
//     each other. Own buffers (shared between the
//     hands), own instance/entity per hand, created
//     out of the scene: no valid aim, no grip.
//   * Scene order: created after the ground grid
//     and before the teleport marker, so the marker
//     stays last-created / first-torn-down; grips
//     tear down / roll back right after the marker
//     and before the grid (exact reverse of
//     creation).
//
// Refusals are named per hand: hidden ray (blocker
// copied), non-finite origin/direction, direction
// outside the [0.9, 1.1] unit band (inside it is
// renormalised exactly, the ray convention), a ray
// basis that does not match the direction, null
// pointers on the matrix helper, empty material
// package on the static plan. Nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; grip creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_ray_plan.h"

namespace lpoculus {

// Grip dimensions (m) and centre placement: centre
// 0.04 m behind the aim origin, tip 0.04 m ahead,
// back 0.12 m behind (header).
constexpr double kFilamentControllerGripWidthM = 0.05;
constexpr double kFilamentControllerGripHeightM = 0.05;
constexpr double kFilamentControllerGripLengthM = 0.16;
constexpr double kFilamentControllerGripCentreBehindM =
    0.04;
// Per-hand uColor (alpha 1): darker shades of the
// ray colours — left dark cyan (ray 0.2/0.8/1.0),
// right dark amber (ray 1.0/0.6/0.2).
constexpr double kFilamentControllerLeftColor[4] = {
    0.05, 0.35, 0.5, 1.0};
constexpr double kFilamentControllerRightColor[4] = {
    0.5, 0.28, 0.05, 1.0};

constexpr size_t kFilamentControllerVertexCount = 24;
constexpr size_t kFilamentControllerIndexCount = 36;

enum class FilamentControllerCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateLeftInstance,
    kCreateLeftEntityTransform,
    kCreateLeftRenderable,
    kCreateRightInstance,
    kCreateRightEntityTransform,
    kCreateRightRenderable,
};

enum class FilamentControllerTeardownStep {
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
struct FilamentControllerPlan {
    std::array<FilamentCubeVertex,
               kFilamentControllerVertexCount>
        vertices{};
    std::array<uint32_t, kFilamentControllerIndexCount>
        indices{};
    double u_colors[2][4] = {{0.05, 0.35, 0.5, 1.0},
                             {0.5, 0.28, 0.05, 1.0}};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.5, 0.5, 0.5};
    std::vector<FilamentControllerCreateStep>
        creation_order;
    std::vector<FilamentControllerTeardownStep>
        teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentControllerPlan build_filament_controller_plan(
    size_t material_package_size);

std::string filament_controller_plan_summary(
    const FilamentControllerPlan& plan);

// One hand's grip this frame. visible false =
// hidden, `blocker` names why (the ray's blocker,
// copied); the matrix/centre/tip/back then hold no
// claim. centre/tip/back are post-offset world
// points along the (unit) direction: tip = origin +
// 0.04 * direction, back = origin - 0.12 * direction.
struct FilamentControllerHandPlan {
    bool visible = false;
    double world_matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                               0, 0, 1, 0, 0, 0, 0, 1};
    double centre[3] = {0.0, 0.0, 0.0};
    double tip[3] = {0.0, 0.0, 0.0};
    double back[3] = {0.0, 0.0, 0.0};
    double direction[3] = {0.0, 0.0, -1.0};
    std::string blocker;
};

struct FilamentControllerFramePlan {
    std::array<FilamentControllerHandPlan, 2> hands;

    int shown_count() const {
        return (hands[0].visible ? 1 : 0) +
               (hands[1].visible ? 1 : 0);
    }
};

// Column-major world matrix for one grip from its
// ray's post-offset origin/direction and the ray's
// world matrix (basis columns reused, header):
// basis * scale(width, height, length) with the
// grip centre as translation. Refuses by name
// (false, *out untouched) a null pointer, a
// non-finite origin/direction/ray matrix, a
// direction whose norm is outside [0.9, 1.1]
// (inside the band it is renormalised exactly), or
// a ray basis that does not match the direction.
bool filament_controller_grip_world_matrix(
    const double origin[3], const double direction[3],
    const double ray_world_matrix[16],
    double out_column_major[16],
    std::string* error = nullptr);

// Both hands' grips from the finished ray frame
// plan (header): visible exactly when the ray is,
// blocker copied when it is not.
FilamentControllerFramePlan
build_filament_controller_frame_plan(
    const FilamentRayFramePlan& rays);

// One human line, e.g. "controller grips shown
// left+right", "controller grip shown left, right
// hidden: <blocker>", or "controller grips hidden:
// left <blocker>, right <blocker>".
std::string filament_controller_frame_summary(
    const FilamentControllerFramePlan& plan);

}  // namespace lpoculus
