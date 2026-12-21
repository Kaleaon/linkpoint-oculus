// filament_frame_plan.h — M19.25: the pure coordinator
// that sequences one submitted frame's Filament leg:
// located views (pose + FOV per eye) -> Engine/scene
// readiness -> shell-acquired index hand-off to the
// registry -> scene render_eye per eye with the located
// head pose on the camera -> flush/present bookkeeping
// -> release (the frame leg's) -> projection-layer
// submit decision. Every blocker is named; when Filament
// cannot write the frame, fallback_to_clear says the
// M19.17 clear leg may write it instead, so the submitted
// layer is never left holding unwritten images.
//
// Camera pose conversion, stated once and harness-pinned:
// OpenXR located views are right-handed, +x right, +y up,
// -z forward (the gaze direction is the pose's -z axis),
// metres, pose in the reference space. Filament's Camera
// (1.81 Camera.h, "Coordinate system") is the same:
// points towards -z, top +y, right +x, and setModelMatrix
// takes the rigid camera-to-world transform. The world
// axes therefore line up directly — no handedness flip,
// no axis swap — and the model matrix is exactly
// [right | up | backward | position] from the located
// quaternion (backward = -forward). What does NOT line
// up is Second Life's world (z-up, +x forward): when
// grid content joins the scene, the content transform
// rotates into this y-up space; the camera pose stays
// the located pose verbatim. That rotation belongs to
// the cube/content leg and is not guessed here.
//
// This module is pure and always compiled; the live leg
// (filament_frame_probe.h) drives it inside the begun
// frame. UNVERIFIED-ON-HEADSET /
// UNVERIFIED-AGAINST-REAL-DLL stand.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_scene_plan.h"

namespace lpoculus {

// One eye's camera transform for this frame, derived
// from the located view pose. model_matrix is
// column-major (Filament math::mat4 column order):
// columns right, up, backward, position, each xyzw.
// right/up/forward are the unit axes in reference-space
// coordinates (forward = -backward, the gaze direction).
// `blockers` empty = the pose may go on the camera.
struct FilamentCameraPosePlan {
    double model_matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                               0, 0, 1, 0, 0, 0, 0, 1};
    double position[3] = {0.0, 0.0, 0.0};
    double right[3] = {1.0, 0.0, 0.0};
    double up[3] = {0.0, 1.0, 0.0};
    double forward[3] = {0.0, 0.0, -1.0};
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Converts a located pose. Non-finite position or
// quaternion components block by name; a quaternion
// whose norm is outside [0.9, 1.1] blocks (the located
// validation already requires ~unit — a pose far from
// unit here means the caller handed over something that
// was never validated). Inside that band the quaternion
// is renormalised exactly, so float drift never shears
// the camera.
FilamentCameraPosePlan build_filament_camera_pose_plan(
    const PoseMirror& pose);

// One eye's render inputs for this frame: the scene
// plan's viewport/clear, the frustum rebuilt from THIS
// frame's located FOV (FOV is per-frame truth, not
// creation-time truth), the located camera pose, and
// the shell-acquired image index the registry must hand
// Filament.
struct FilamentEyeFramePlan {
    size_t eye_index = 0;
    uint32_t acquired_index = kFilamentInvalidImageIndex;
    uint32_t viewport_width = 0;
    uint32_t viewport_height = 0;
    ClearColor clear{};
    FilamentCameraPosePlan camera;
    double frustum_left = 0.0;
    double frustum_right = 0.0;
    double frustum_bottom = 0.0;
    double frustum_top = 0.0;
    double near_plane = kFilamentSceneNear;
    double far_plane = kFilamentSceneFar;
};

// The per-frame sequence the live leg executes, left
// eye then right (the scene lifecycle's order), then
// the completion proof: flushAndWait so the backend has
// actually presented, consume+wait the finished-drawing
// semaphores, and verify the registry recorded a present
// naming each acquired index. Release and xrEndFrame
// stay the frame leg's, after this sequence returns.
enum class FilamentFrameStep {
    kSetShellAcquiredLeft,
    kRenderLeftEye,
    kSetShellAcquiredRight,
    kRenderRightEye,
    kFlushAndWait,
    kConsumeFinishedSemaphores,
    kVerifyPresents,
};

// The pure per-frame plan. `blockers` empty = Filament
// writes this frame. `fallback_to_clear` is true when
// Filament must not write but the clear leg may (not
// linked, Engine/scene not live, a prior frame broke
// the bookkeeping, a bad pose/FOV) — the frame still
// submits cleared images rather than nothing. It is
// false when the plan is ready (Filament writes; the
// clear must not overwrite) and when shouldRender is
// false (no write window exists at all).
struct FilamentFramePlan {
    std::vector<FilamentEyeFramePlan> eyes;
    std::vector<FilamentFrameStep> steps;
    bool fallback_to_clear = true;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the plan from what the frame actually holds:
// Filament linked into the build, Engine swapchains-
// live, scene live (not mid-eye), no earlier frame's
// bookkeeping failure (`engine_broken` — after one, the
// registry/semaphore state is untrusted and the clear
// sustains the loop), a ready scene plan, exactly two
// located views, exactly two acquired indices inside
// their eyes' image counts, shouldRender, and per-eye
// valid pose + FOV. Each unmet condition blocks by
// name; fields are filled where they can be.
FilamentFramePlan build_filament_frame_plan(
    bool filament_linked, FilamentEngineState engine_state,
    FilamentSceneState scene_state, bool engine_broken,
    const FilamentScenePlan& scene_plan,
    const std::vector<ViewMirror>& views,
    const std::vector<uint32_t>& acquired_indices,
    const std::vector<uint32_t>& images_per_eye,
    bool should_render);

// What the submitted layer's images actually hold.
enum class FilamentFrameContent {
    kNone,
    kFilamentScene,
    kFallbackClear,
};

// The pure submit decision for the joined frame.
// `blockers` empty = submit the layer with `content`.
struct FilamentFrameSubmitDecision {
    FilamentFrameContent content =
        FilamentFrameContent::kNone;
    std::vector<std::string> blockers;

    bool submit() const { return blockers.empty(); }
};

// Gates submission on what the frame did, never intent:
// layer built, reference space alive, shouldRender, both
// images released — and the images provably written,
// either by Filament (both eyes rendered, both presents
// recorded naming the acquired indices, finished-drawing
// waited) or by the fallback clear (both cleared, fence
// signalled — the clear overwrites any partial Filament
// write, so a half-rendered frame that fell back still
// submits honestly as clear content). Anything less
// ends the frame with zero layers, blockers named.
FilamentFrameSubmitDecision
build_filament_frame_submit_decision(
    bool layer_built, bool reference_space_alive,
    bool should_render, uint32_t eyes_rendered,
    uint32_t presents_recorded, bool finished_waited,
    uint32_t fallback_images_cleared,
    bool fallback_fence_signalled,
    uint32_t images_released);

// How the Engine/scene may die at session teardown,
// decided after a bounded flushAndWait attempt. A
// still-pending acquired image means present never
// recorded: destroying the Engine would be refused by
// its lifecycle and destroying it anyway under a live
// VkDevice/session teardown would be worse, so the
// honest action is a deliberate, named leak.
enum class FilamentFrameTeardownAction {
    kNothingLive,
    kDestroySceneThenEngine,
    kDestroyEngineOnly,
    kLeakByName,
};

struct FilamentFrameTeardownDecision {
    FilamentFrameTeardownAction action =
        FilamentFrameTeardownAction::kNothingLive;
    std::vector<std::string> blockers;
};

FilamentFrameTeardownDecision
build_filament_frame_teardown_decision(bool engine_live,
                                       bool scene_live,
                                       bool image_pending,
                                       bool flush_succeeded);

// One human line, e.g. "Filament frame plan ready:
// head-pose cameras, indices 1/0, render left-then-
// right, flush + present verify" or "Filament frame
// plan blocked: <first blocker> (+N more); clear
// fallback".
std::string filament_frame_plan_summary(
    const FilamentFramePlan& plan);

}  // namespace lpoculus
