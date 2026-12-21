// filament_controller_plan.cpp — see
// filament_controller_plan.h. Pure logic: no
// Filament/OpenXR calls.
#include "linkpoint_oculus/filament_controller_plan.h"

#include <cmath>

namespace lpoculus {
namespace {

// Unit-box faces, outward CCW (the material's
// default back-face culling): 4 corners per face,
// x/y/z in [-0.5, 0.5] (centre at the grip centre,
// length along local z, front cap at z = -0.5
// toward the aim). Order: +x, -x, +y, -y, +z (back
// cap), -z (front cap).
constexpr double kGripCorners[24][3] = {
    {0.5, -0.5, 0.5},   {0.5, -0.5, -0.5},
    {0.5, 0.5, -0.5},   {0.5, 0.5, 0.5},
    {-0.5, -0.5, -0.5}, {-0.5, -0.5, 0.5},
    {-0.5, 0.5, 0.5},   {-0.5, 0.5, -0.5},
    {-0.5, 0.5, 0.5},   {0.5, 0.5, 0.5},
    {0.5, 0.5, -0.5},   {-0.5, 0.5, -0.5},
    {-0.5, -0.5, -0.5}, {0.5, -0.5, -0.5},
    {0.5, -0.5, 0.5},   {-0.5, -0.5, 0.5},
    {-0.5, -0.5, 0.5},  {0.5, -0.5, 0.5},
    {0.5, 0.5, 0.5},    {-0.5, 0.5, 0.5},
    {0.5, -0.5, -0.5},  {-0.5, -0.5, -0.5},
    {-0.5, 0.5, -0.5},  {0.5, 0.5, -0.5},
};

const char* hand_name(int hand) {
    return hand == kLeftHand ? "left" : "right";
}

}  // namespace

FilamentControllerPlan build_filament_controller_plan(
    size_t material_package_size) {
    FilamentControllerPlan plan;
    plan.creation_order = {
        FilamentControllerCreateStep::kCreateVertexBuffer,
        FilamentControllerCreateStep::kCreateIndexBuffer,
        FilamentControllerCreateStep::kCreateLeftInstance,
        FilamentControllerCreateStep::
            kCreateLeftEntityTransform,
        FilamentControllerCreateStep::kCreateLeftRenderable,
        FilamentControllerCreateStep::kCreateRightInstance,
        FilamentControllerCreateStep::
            kCreateRightEntityTransform,
        FilamentControllerCreateStep::
            kCreateRightRenderable};
    plan.teardown_order = {
        FilamentControllerTeardownStep::
            kRemoveRightFromScene,
        FilamentControllerTeardownStep::
            kDestroyRightRenderable,
        FilamentControllerTeardownStep::
            kDestroyRightTransformEntity,
        FilamentControllerTeardownStep::
            kDestroyRightInstance,
        FilamentControllerTeardownStep::
            kRemoveLeftFromScene,
        FilamentControllerTeardownStep::
            kDestroyLeftRenderable,
        FilamentControllerTeardownStep::
            kDestroyLeftTransformEntity,
        FilamentControllerTeardownStep::
            kDestroyLeftInstance,
        FilamentControllerTeardownStep::
            kDestroyIndexBuffer,
        FilamentControllerTeardownStep::
            kDestroyVertexBuffer};
    for (int axis = 0; axis < 4; ++axis) {
        plan.u_colors[kLeftHand][axis] =
            kFilamentControllerLeftColor[axis];
        plan.u_colors[kRightHand][axis] =
            kFilamentControllerRightColor[axis];
    }
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); controller grips share that "
            "material and cannot be created");
        return plan;
    }
    for (size_t vertex = 0;
         vertex < kFilamentControllerVertexCount;
         ++vertex) {
        for (int axis = 0; axis < 3; ++axis) {
            plan.vertices[vertex].position[axis] =
                static_cast<float>(
                    kGripCorners[vertex][axis]);
        }
        // White: uColor is the grip colour unshaded.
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

std::string filament_controller_plan_summary(
    const FilamentControllerPlan& plan) {
    if (!plan.ready()) {
        return "Filament controller-grip plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament controller-grip plan ready: two "
           "grip boxes, shared cube material, per-hand "
           "instance colours, created out of scene";
}

bool filament_controller_grip_world_matrix(
    const double origin[3], const double direction[3],
    const double ray_world_matrix[16],
    double out_column_major[16], std::string* error) {
    auto refuse = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    if (!origin || !direction || !ray_world_matrix ||
        !out_column_major)
        return refuse(
            "controller grip: null "
            "origin/direction/ray matrix/out");
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(origin[axis]) ||
            !std::isfinite(direction[axis]))
            return refuse("controller grip is not finite");
    }
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(ray_world_matrix[i]))
            return refuse(
                "controller grip ray matrix is not "
                "finite");
    }
    const double norm = std::sqrt(
        direction[0] * direction[0] +
        direction[1] * direction[1] +
        direction[2] * direction[2]);
    if (norm < 0.9 || norm > 1.1)
        return refuse(
            "controller grip direction is not unit");
    double unit[3];
    for (int axis = 0; axis < 3; ++axis)
        unit[axis] = direction[axis] / norm;
    // Basis reused from the ray matrix columns
    // (header): right/up/backward, normalised, then
    // scaled by the grip dims. The backward column
    // must agree with -direction, and right/up must
    // be unit after normalising (non-degenerate) and
    // perpendicular to backward — a twisted or
    // collapsed basis is refused, never drawn.
    const double dims[3] = {
        kFilamentControllerGripWidthM,
        kFilamentControllerGripHeightM,
        kFilamentControllerGripLengthM};
    double basis[3][3];
    for (int column = 0; column < 3; ++column) {
        const double* raw = &ray_world_matrix[column * 4];
        const double length = std::sqrt(
            raw[0] * raw[0] + raw[1] * raw[1] +
            raw[2] * raw[2]);
        if (length < 1e-9)
            return refuse(
                "controller grip ray basis is "
                "degenerate");
        for (int axis = 0; axis < 3; ++axis)
            basis[column][axis] = raw[axis] / length;
    }
    const double backward_dot =
        basis[2][0] * -unit[0] + basis[2][1] * -unit[1] +
        basis[2][2] * -unit[2];
    if (backward_dot < 0.999)
        return refuse(
            "controller grip ray basis does not match "
            "the aim direction");
    for (int column = 0; column < 2; ++column) {
        const double dot = basis[column][0] * basis[2][0] +
                           basis[column][1] * basis[2][1] +
                           basis[column][2] * basis[2][2];
        if (std::fabs(dot) > 0.001)
            return refuse(
                "controller grip ray basis is not "
                "perpendicular");
    }
    double matrix[16];
    for (int column = 0; column < 3; ++column) {
        for (int axis = 0; axis < 3; ++axis)
            matrix[column * 4 + axis] =
                basis[column][axis] * dims[column];
        matrix[column * 4 + 3] = 0.0;
    }
    for (int axis = 0; axis < 3; ++axis)
        matrix[12 + axis] =
            origin[axis] -
            unit[axis] *
                kFilamentControllerGripCentreBehindM;
    matrix[15] = 1.0;
    for (int i = 0; i < 16; ++i)
        out_column_major[i] = matrix[i];
    if (error) error->clear();
    return true;
}

FilamentControllerFramePlan
build_filament_controller_frame_plan(
    const FilamentRayFramePlan& rays) {
    FilamentControllerFramePlan plan;
    for (int hand = 0; hand < 2; ++hand) {
        FilamentControllerHandPlan& grip = plan.hands[hand];
        const FilamentRayHandPlan& ray = rays.hands[hand];
        if (!ray.visible) {
            // Hidden copies the ray blocker by name.
            grip.blocker =
                ray.blocker.empty()
                    ? std::string(hand_name(hand)) +
                          " aim ray hidden (no blocker "
                          "named)"
                    : ray.blocker;
            continue;
        }
        std::string error;
        if (!filament_controller_grip_world_matrix(
                ray.origin, ray.direction,
                ray.world_matrix, grip.world_matrix,
                &error)) {
            grip.blocker =
                std::string(hand_name(hand)) + " " + error;
            continue;
        }
        const double norm = std::sqrt(
            ray.direction[0] * ray.direction[0] +
            ray.direction[1] * ray.direction[1] +
            ray.direction[2] * ray.direction[2]);
        for (int axis = 0; axis < 3; ++axis) {
            grip.direction[axis] =
                ray.direction[axis] / norm;
            grip.centre[axis] =
                ray.origin[axis] -
                grip.direction[axis] *
                    kFilamentControllerGripCentreBehindM;
            grip.tip[axis] =
                grip.centre[axis] +
                grip.direction[axis] *
                    (kFilamentControllerGripLengthM / 2.0);
            grip.back[axis] =
                grip.centre[axis] -
                grip.direction[axis] *
                    (kFilamentControllerGripLengthM / 2.0);
        }
        grip.visible = true;
    }
    return plan;
}

std::string filament_controller_frame_summary(
    const FilamentControllerFramePlan& plan) {
    const FilamentControllerHandPlan& left =
        plan.hands[kLeftHand];
    const FilamentControllerHandPlan& right =
        plan.hands[kRightHand];
    if (left.visible && right.visible)
        return "controller grips shown left+right";
    if (left.visible)
        return "controller grip shown left, right "
               "hidden: " +
               right.blocker;
    if (right.visible)
        return "controller grip shown right, left "
               "hidden: " +
               left.blocker;
    return "controller grips hidden: left " +
           left.blocker + ", right " + right.blocker;
}

}  // namespace lpoculus
