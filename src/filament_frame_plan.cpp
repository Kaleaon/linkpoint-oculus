// filament_frame_plan.cpp — see filament_frame_plan.h.
#include "linkpoint_oculus/filament_frame_plan.h"

#include <cmath>

namespace lpoculus {
namespace {

constexpr double kHalfPi = 1.5707963267948966;

bool valid_fov(const FovMirror& fov) {
    const float angles[4] = {fov.angle_left, fov.angle_right,
                             fov.angle_down, fov.angle_up};
    for (float angle : angles) {
        if (!std::isfinite(angle) || angle <= -kHalfPi ||
            angle >= kHalfPi)
            return false;
    }
    return fov.angle_left < fov.angle_right &&
           fov.angle_down < fov.angle_up;
}

}  // namespace

FilamentCameraPosePlan build_filament_camera_pose_plan(
    const PoseMirror& pose) {
    FilamentCameraPosePlan plan;
    const double position[3] = {pose.position.x,
                                pose.position.y,
                                pose.position.z};
    const double quat[4] = {pose.orientation.x,
                            pose.orientation.y,
                            pose.orientation.z,
                            pose.orientation.w};
    for (double value : position) {
        if (!std::isfinite(value)) {
            plan.blockers.push_back(
                "located view position is not finite");
            break;
        }
    }
    bool quat_finite = true;
    for (double value : quat) {
        if (!std::isfinite(value)) quat_finite = false;
    }
    if (!quat_finite) {
        plan.blockers.push_back(
            "located view orientation is not finite");
        return plan;
    }
    const double norm = std::sqrt(quat[0] * quat[0] +
                                  quat[1] * quat[1] +
                                  quat[2] * quat[2] +
                                  quat[3] * quat[3]);
    if (norm < 0.9 || norm > 1.1) {
        plan.blockers.push_back(
            "located view orientation norm " +
            std::to_string(norm) +
            " is not a unit quaternion");
        return plan;
    }
    const double x = quat[0] / norm;
    const double y = quat[1] / norm;
    const double z = quat[2] / norm;
    const double w = quat[3] / norm;
    // Rotation columns: right (local +x), up (+y),
    // backward (+z). Forward/gaze is -backward. OpenXR
    // and Filament camera axes agree (header), so these
    // columns are the model matrix verbatim.
    const double right[3] = {
        1.0 - 2.0 * (y * y + z * z),
        2.0 * (x * y + z * w),
        2.0 * (x * z - y * w)};
    const double up[3] = {
        2.0 * (x * y - z * w),
        1.0 - 2.0 * (x * x + z * z),
        2.0 * (y * z + x * w)};
    const double backward[3] = {
        2.0 * (x * z + y * w),
        2.0 * (y * z - x * w),
        1.0 - 2.0 * (x * x + y * y)};
    for (int axis = 0; axis < 3; ++axis) {
        plan.position[axis] = position[axis];
        plan.right[axis] = right[axis];
        plan.up[axis] = up[axis];
        plan.forward[axis] = -backward[axis];
        plan.model_matrix[axis] = right[axis];
        plan.model_matrix[4 + axis] = up[axis];
        plan.model_matrix[8 + axis] = backward[axis];
        plan.model_matrix[12 + axis] = position[axis];
    }
    plan.model_matrix[3] = 0.0;
    plan.model_matrix[7] = 0.0;
    plan.model_matrix[11] = 0.0;
    plan.model_matrix[15] = 1.0;
    return plan;
}

FilamentFramePlan build_filament_frame_plan(
    bool filament_linked, FilamentEngineState engine_state,
    FilamentSceneState scene_state, bool engine_broken,
    const FilamentScenePlan& scene_plan,
    const std::vector<ViewMirror>& views,
    const std::vector<uint32_t>& acquired_indices,
    const std::vector<uint32_t>& images_per_eye,
    bool should_render) {
    FilamentFramePlan plan;
    plan.steps = {
        FilamentFrameStep::kSetShellAcquiredLeft,
        FilamentFrameStep::kRenderLeftEye,
        FilamentFrameStep::kSetShellAcquiredRight,
        FilamentFrameStep::kRenderRightEye,
        FilamentFrameStep::kFlushAndWait,
        FilamentFrameStep::kConsumeFinishedSemaphores,
        FilamentFrameStep::kVerifyPresents,
    };
    if (!should_render) {
        plan.fallback_to_clear = false;
        plan.blockers.push_back(
            "runtime reported shouldRender false; no "
            "image write window this frame");
    }
    if (!filament_linked)
        plan.blockers.push_back(
            "Filament is not linked into this build yet "
            "(frame coordinator only, no Engine created)");
    if (engine_state != FilamentEngineState::kSwapchainsLive)
        plan.blockers.push_back(
            "Filament Engine is not swapchains-live; "
            "the scene has no eye swapchains to render "
            "into");
    if (scene_state != FilamentSceneState::kSceneLive)
        plan.blockers.push_back(
            scene_state == FilamentSceneState::kRenderingEye
                ? "Filament scene is mid-eye; a frame "
                  "cannot start inside another"
                : "Filament scene is not live");
    if (engine_broken)
        plan.blockers.push_back(
            "an earlier frame's Filament bookkeeping "
            "failed; registry/semaphore state untrusted, "
            "clear fallback sustains the loop");
    if (!scene_plan.ready())
        for (const std::string& blocker : scene_plan.blockers)
            plan.blockers.push_back(blocker);
    if (views.size() != 2)
        plan.blockers.push_back(
            "expected 2 located views for the frame, got " +
            std::to_string(views.size()));
    if (acquired_indices.size() != 2)
        plan.blockers.push_back(
            "expected acquired image indices for 2 eyes, "
            "got " +
            std::to_string(acquired_indices.size()));
    if (images_per_eye.size() != 2)
        plan.blockers.push_back(
            "expected image counts for 2 eyes, got " +
            std::to_string(images_per_eye.size()));

    for (size_t eye = 0; eye < 2; ++eye) {
        FilamentEyeFramePlan eye_plan;
        eye_plan.eye_index = eye;
        const std::string name =
            "eye " + std::to_string(eye) + " ";
        if (eye < acquired_indices.size()) {
            eye_plan.acquired_index = acquired_indices[eye];
            if (eye < images_per_eye.size() &&
                acquired_indices[eye] >= images_per_eye[eye])
                plan.blockers.push_back(
                    name + "acquired image index " +
                    std::to_string(acquired_indices[eye]) +
                    " is outside its " +
                    std::to_string(images_per_eye[eye]) +
                    " enumerated images");
        }
        if (eye < scene_plan.eyes.size()) {
            const FilamentEyeScenePlan& scene_eye =
                scene_plan.eyes[eye];
            eye_plan.viewport_width = scene_eye.viewport_width;
            eye_plan.viewport_height =
                scene_eye.viewport_height;
            eye_plan.clear = scene_eye.clear;
            eye_plan.near_plane = scene_eye.near_plane;
            eye_plan.far_plane = scene_eye.far_plane;
        }
        if (eye < views.size()) {
            eye_plan.camera =
                build_filament_camera_pose_plan(views[eye].pose);
            for (const std::string& blocker :
                 eye_plan.camera.blockers)
                plan.blockers.push_back(name + blocker);
            if (!valid_fov(views[eye].fov)) {
                plan.blockers.push_back(
                    name +
                    "located FOV is non-finite, unordered, "
                    "or at/beyond a hemisphere");
            } else if (std::isfinite(eye_plan.near_plane) &&
                       eye_plan.near_plane > 0.0) {
                const double near_plane = eye_plan.near_plane;
                eye_plan.frustum_left =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_left)) *
                    near_plane;
                eye_plan.frustum_right =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_right)) *
                    near_plane;
                eye_plan.frustum_bottom =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_down)) *
                    near_plane;
                eye_plan.frustum_top =
                    std::tan(static_cast<double>(
                        views[eye].fov.angle_up)) *
                    near_plane;
            }
        }
        plan.eyes.push_back(eye_plan);
    }
    if (plan.ready()) plan.fallback_to_clear = false;
    return plan;
}

FilamentFrameSubmitDecision
build_filament_frame_submit_decision(
    bool layer_built, bool reference_space_alive,
    bool should_render, uint32_t eyes_rendered,
    uint32_t presents_recorded, bool finished_waited,
    uint32_t fallback_images_cleared,
    bool fallback_fence_signalled,
    uint32_t images_released) {
    FilamentFrameSubmitDecision decision;
    if (!layer_built)
        decision.blockers.push_back(
            "projection layer not built");
    if (!reference_space_alive)
        decision.blockers.push_back(
            "reference space not kept alive for "
            "submission");
    if (!should_render)
        decision.blockers.push_back(
            "runtime reported shouldRender false");
    if (images_released != 2)
        decision.blockers.push_back(
            "expected 2 released swapchain images, got " +
            std::to_string(images_released));

    const bool filament_written =
        eyes_rendered == 2 && presents_recorded == 2 &&
        finished_waited;
    const bool fallback_written =
        fallback_images_cleared == 2 &&
        fallback_fence_signalled;
    if (filament_written) {
        decision.content = FilamentFrameContent::kFilamentScene;
    } else if (fallback_written) {
        decision.content = FilamentFrameContent::kFallbackClear;
    } else {
        if (eyes_rendered != 2)
            decision.blockers.push_back(
                "expected 2 Filament-rendered eyes, got " +
                std::to_string(eyes_rendered));
        if (presents_recorded != 2)
            decision.blockers.push_back(
                "expected 2 recorded Filament presents, "
                "got " +
                std::to_string(presents_recorded));
        if (!finished_waited)
            decision.blockers.push_back(
                "Filament finished-drawing not waited");
        if (fallback_images_cleared != 2)
            decision.blockers.push_back(
                "expected 2 fallback-cleared swapchain "
                "images, got " +
                std::to_string(fallback_images_cleared));
        if (!fallback_fence_signalled)
            decision.blockers.push_back(
                "fallback clear fence not signalled");
    }
    if (!decision.blockers.empty())
        decision.content = FilamentFrameContent::kNone;
    return decision;
}

FilamentFrameTeardownDecision
build_filament_frame_teardown_decision(bool engine_live,
                                       bool scene_live,
                                       bool image_pending,
                                       bool flush_succeeded) {
    FilamentFrameTeardownDecision decision;
    if (!engine_live && !scene_live) {
        decision.action =
            FilamentFrameTeardownAction::kNothingLive;
        return decision;
    }
    if (image_pending) {
        decision.action =
            FilamentFrameTeardownAction::kLeakByName;
        decision.blockers.push_back(
            std::string(
                "an OpenXR image is still pending after "
                "the teardown flush") +
            (flush_succeeded
                 ? " (flush succeeded but present never "
                   "recorded)"
                 : " (flush did not complete)") +
            "; Engine/scene deliberately leaked rather "
            "than destroyed under session teardown");
        return decision;
    }
    decision.action =
        scene_live
            ? FilamentFrameTeardownAction::
                  kDestroySceneThenEngine
            : FilamentFrameTeardownAction::kDestroyEngineOnly;
    return decision;
}

std::string filament_frame_plan_summary(
    const FilamentFramePlan& plan) {
    if (plan.ready()) {
        std::string out =
            "Filament frame plan ready: head-pose "
            "cameras, indices ";
        if (plan.eyes.size() == 2)
            out +=
                std::to_string(plan.eyes[0].acquired_index) +
                "/" +
                std::to_string(plan.eyes[1].acquired_index);
        out +=
            ", render left-then-right, flush + present "
            "verify";
        return out;
    }
    std::string out = "Filament frame plan blocked: ";
    out += plan.blockers.empty() ? std::string("not ready")
                                 : plan.blockers[0];
    if (plan.blockers.size() > 1)
        out += " (+" +
               std::to_string(plan.blockers.size() - 1) +
               " more)";
    if (plan.fallback_to_clear) out += "; clear fallback";
    return out;
}

}  // namespace lpoculus
