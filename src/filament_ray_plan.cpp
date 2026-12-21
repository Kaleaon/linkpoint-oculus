// filament_ray_plan.cpp — see filament_ray_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_ray_plan.h"

#include <cmath>

namespace lpoculus {
namespace {

// Unit-box faces, outward CCW (the material's default
// back-face culling): 4 corners per face, x/y in
// [-0.5, 0.5], z in [-1, 0] (origin at the hand,
// length along -z). Order: +x, -x, +y, -y, +z (near
// cap), -z (far cap).
constexpr double kRayCorners[24][3] = {
    {0.5, -0.5, 0.0},   {0.5, -0.5, -1.0},
    {0.5, 0.5, -1.0},   {0.5, 0.5, 0.0},
    {-0.5, -0.5, -1.0}, {-0.5, -0.5, 0.0},
    {-0.5, 0.5, 0.0},   {-0.5, 0.5, -1.0},
    {-0.5, 0.5, 0.0},   {0.5, 0.5, 0.0},
    {0.5, 0.5, -1.0},   {-0.5, 0.5, -1.0},
    {-0.5, -0.5, -1.0}, {0.5, -0.5, -1.0},
    {0.5, -0.5, 0.0},   {-0.5, -0.5, 0.0},
    {-0.5, -0.5, 0.0},  {0.5, -0.5, 0.0},
    {0.5, 0.5, 0.0},    {-0.5, 0.5, 0.0},
    {0.5, -0.5, -1.0},  {-0.5, -0.5, -1.0},
    {-0.5, 0.5, -1.0},  {0.5, 0.5, -1.0},
};

const char* hand_name(int hand) {
    return hand == kLeftHand ? "left" : "right";
}

}  // namespace

FilamentRayPlan build_filament_ray_plan(
    size_t material_package_size) {
    FilamentRayPlan plan;
    plan.creation_order = {
        FilamentRayCreateStep::kCreateVertexBuffer,
        FilamentRayCreateStep::kCreateIndexBuffer,
        FilamentRayCreateStep::kCreateLeftInstance,
        FilamentRayCreateStep::kCreateLeftEntityTransform,
        FilamentRayCreateStep::kCreateLeftRenderable,
        FilamentRayCreateStep::kCreateRightInstance,
        FilamentRayCreateStep::kCreateRightEntityTransform,
        FilamentRayCreateStep::kCreateRightRenderable};
    plan.teardown_order = {
        FilamentRayTeardownStep::kRemoveRightFromScene,
        FilamentRayTeardownStep::kDestroyRightRenderable,
        FilamentRayTeardownStep::kDestroyRightTransformEntity,
        FilamentRayTeardownStep::kDestroyRightInstance,
        FilamentRayTeardownStep::kRemoveLeftFromScene,
        FilamentRayTeardownStep::kDestroyLeftRenderable,
        FilamentRayTeardownStep::kDestroyLeftTransformEntity,
        FilamentRayTeardownStep::kDestroyLeftInstance,
        FilamentRayTeardownStep::kDestroyIndexBuffer,
        FilamentRayTeardownStep::kDestroyVertexBuffer};
    for (int axis = 0; axis < 4; ++axis) {
        plan.u_colors[kLeftHand][axis] =
            kFilamentRayLeftColor[axis];
        plan.u_colors[kRightHand][axis] =
            kFilamentRayRightColor[axis];
    }
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); aim rays share that material "
            "and cannot be created");
        return plan;
    }
    for (size_t vertex = 0; vertex < kFilamentRayVertexCount;
         ++vertex) {
        for (int axis = 0; axis < 3; ++axis) {
            plan.vertices[vertex].position[axis] =
                static_cast<float>(kRayCorners[vertex][axis]);
        }
        // White: uColor is the ray colour unshaded.
        plan.vertices[vertex].color[0] = 1.0f;
        plan.vertices[vertex].color[1] = 1.0f;
        plan.vertices[vertex].color[2] = 1.0f;
        plan.vertices[vertex].color[3] = 1.0f;
    }
    for (size_t face = 0; face < 6; ++face) {
        const uint32_t base =
            static_cast<uint32_t>(face * 4);
        const uint32_t local[6] = {0, 1, 2, 0, 2, 3};
        for (size_t k = 0; k < 6; ++k)
            plan.indices[face * 6 + k] = base + local[k];
    }
    return plan;
}

std::string filament_ray_plan_summary(
    const FilamentRayPlan& plan) {
    if (!plan.ready()) {
        return "Filament aim-ray plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament aim-ray plan ready: two stretched-"
           "box rays, shared cube material, per-hand "
           "instance colours, created out of scene";
}

bool filament_ray_world_matrix(
    const double origin_xr[3],
    const double direction_xr[3],
    const FilamentLocomotionState& locomotion,
    double out_column_major[16], std::string* error) {
    auto refuse = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    if (!origin_xr || !direction_xr || !out_column_major)
        return refuse("aim ray: null origin/direction/out");
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(origin_xr[axis]) ||
            !std::isfinite(direction_xr[axis]))
            return refuse("aim ray is not finite");
    }
    const double norm = std::sqrt(
        direction_xr[0] * direction_xr[0] +
        direction_xr[1] * direction_xr[1] +
        direction_xr[2] * direction_xr[2]);
    if (norm < 0.9 || norm > 1.1)
        return refuse("aim ray direction is not unit");
    double direction_local[3];
    for (int axis = 0; axis < 3; ++axis)
        direction_local[axis] = direction_xr[axis] / norm;
    // Carry into offset world space (header): the hand
    // rides the same offset as the camera.
    double origin[3], direction[3];
    locomotion.carry_reference_point(origin_xr, origin);
    locomotion.carry_reference_direction(direction_local,
                                         direction);
    // Basis: backward = -direction; right/up from a
    // fixed hint (roll is invisible, header). The hint
    // switches near vertical so the cross product
    // never degenerates.
    const double backward[3] = {-direction[0],
                                -direction[1],
                                -direction[2]};
    const double hint[3] = {0.0, 1.0, 0.0};
    const double hint_x[3] = {1.0, 0.0, 0.0};
    const double* up_hint =
        std::fabs(direction[1]) < 0.9 ? hint : hint_x;
    double right[3] = {
        up_hint[1] * backward[2] - up_hint[2] * backward[1],
        up_hint[2] * backward[0] - up_hint[0] * backward[2],
        up_hint[0] * backward[1] - up_hint[1] * backward[0]};
    const double right_norm = std::sqrt(
        right[0] * right[0] + right[1] * right[1] +
        right[2] * right[2]);
    // |direction| is 1 and the hint is never within
    // ~25 degrees of it, so right_norm is safely > 0.
    for (int axis = 0; axis < 3; ++axis)
        right[axis] /= right_norm;
    const double up[3] = {
        backward[1] * right[2] - backward[2] * right[1],
        backward[2] * right[0] - backward[0] * right[2],
        backward[0] * right[1] - backward[1] * right[0]};
    double matrix[16];
    for (int axis = 0; axis < 3; ++axis) {
        matrix[axis] = right[axis] * kFilamentRayThicknessM;
        matrix[4 + axis] = up[axis] * kFilamentRayThicknessM;
        matrix[8 + axis] = backward[axis] * kFilamentRayLengthM;
        matrix[12 + axis] = origin[axis];
    }
    matrix[3] = 0.0;
    matrix[7] = 0.0;
    matrix[11] = 0.0;
    matrix[15] = 1.0;
    for (int i = 0; i < 16; ++i)
        out_column_major[i] = matrix[i];
    if (error) error->clear();
    return true;
}

FilamentRayFramePlan build_filament_ray_frame_plan(
    const InputSession& input,
    const FilamentLocomotionState& locomotion) {
    FilamentRayFramePlan plan;
    for (int hand = 0; hand < 2; ++hand) {
        FilamentRayHandPlan& hand_plan = plan.hands[hand];
        const ControllerPose& pose =
            input.controller(hand).raw.pose;
        if (!pose.position_valid ||
            !pose.orientation_valid) {
            hand_plan.blocker =
                std::string(hand_name(hand)) +
                " controller pose is not valid (aim "
                "absent)";
            continue;
        }
        double sl_origin[3], sl_direction[3];
        if (!aim_ray(pose, sl_origin, sl_direction)) {
            hand_plan.blocker =
                std::string(hand_name(hand)) +
                " controller aim ray is invalid "
                "(non-finite or non-unit pose)";
            continue;
        }
        // SL (x,y,z) -> XR (-y,z,-x): the cube/Touch/
        // teleport conversion (filament_cube_plan.h).
        double origin_xr[3], direction_xr[3];
        sl_point_to_xr(sl_origin, origin_xr);
        sl_point_to_xr(sl_direction, direction_xr);
        std::string error;
        if (!filament_ray_world_matrix(
                origin_xr, direction_xr, locomotion,
                hand_plan.world_matrix, &error)) {
            hand_plan.blocker =
                std::string(hand_name(hand)) + " " + error;
            continue;
        }
        locomotion.carry_reference_point(origin_xr,
                                         hand_plan.origin);
        const double norm = std::sqrt(
            direction_xr[0] * direction_xr[0] +
            direction_xr[1] * direction_xr[1] +
            direction_xr[2] * direction_xr[2]);
        double unit[3];
        for (int axis = 0; axis < 3; ++axis)
            unit[axis] = direction_xr[axis] / norm;
        locomotion.carry_reference_direction(
            unit, hand_plan.direction);
        hand_plan.visible = true;
    }
    return plan;
}

std::string filament_ray_frame_summary(
    const FilamentRayFramePlan& plan) {
    const FilamentRayHandPlan& left = plan.hands[kLeftHand];
    const FilamentRayHandPlan& right =
        plan.hands[kRightHand];
    if (left.visible && right.visible)
        return "aim rays shown left+right";
    if (left.visible)
        return "aim ray shown left, right hidden: " +
               right.blocker;
    if (right.visible)
        return "aim ray shown right, left hidden: " +
               left.blocker;
    return "aim rays hidden: left " + left.blocker +
           ", right " + right.blocker;
}

}  // namespace lpoculus
