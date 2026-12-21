// filament_scene_plan.h — M19.24: the Filament scene
// skeleton (Renderer/Scene/Skybox/View/Camera per eye),
// planned and lifecycle-checked without Filament headers.
//
// M19.22/M19.23 landed the Engine wrapper and proved it
// compiles+links against real Filament in CI. This leg pins
// everything the first scene-content step will create on
// that Engine, verified against the pinned Filament 1.81
// headers (~/workspace/tools/filament/v1.81.0/tools-linux):
//
//   * Engine::createRenderer/createScene/createView are
//     noexcept non-null; createCamera(utils::Entity) needs
//     an entity from utils::EntityManager::get().create().
//     Destruction is Engine::destroy(ptr) per object and
//     destroyCameraComponent(entity) + EntityManager::
//     destroy(entity) for cameras — all before the eye
//     swapchains and the Engine itself (M19.22 order).
//   * One Scene shared by both eyes, one View + Camera per
//     eye (the seam is one Filament swapchain per eye, so
//     each eye renders through its own View into its own
//     swapchain). View::setViewport(0,0,w,h) at the
//     swapchain extent, setScene/setCamera wired at
//     creation, setPostProcessingEnabled(false) and
//     BlendMode::OPAQUE: the spike writes straight into
//     the OpenXR image — no tonemapping or translucency
//     surprises between the clear colour and the wearer.
//   * Background is a constant-colour Skybox
//     (Skybox::Builder().color(float4).build(engine),
//     Scene::setSkybox) recoloured per eye via
//     Skybox::setColor — the M2 spike's deliberately
//     different left/right clears (xr_scene.h) so an
//     eye-swap is visible — plus Renderer::ClearOptions
//     {clearColor, clear=true, discard=true} in the same
//     colour, so untouched pixels agree whichever path
//     fills them. Filament's own ClearOptions comment
//     recommends a Skybox for opaque backgrounds; both
//     carry the identical colour here.
//   * Camera projection comes from the located OpenXR
//     FOV, not a guessed symmetric frustum:
//     Camera::setProjection(PERSPECTIVE, left, right,
//     bottom, top, near, far) with left = tan(angleLeft)
//     * near etc. (XrFovf angles are signed, left/down
//     negative). Camera model matrix was identity in
//     this leg; M19.25 applies the located head pose
//     per frame (filament_frame_plan.h), so
//     camera_pose_identity is now false — creation sets
//     the frustum, each frame sets pose + frustum.
//   * Frame sequencing per eye is Renderer::beginFrame(
//     eyeSwapchain) -> render(view) -> endFrame(), left
//     then right. beginFrame may return false (frame
//     pacing); then endFrame must NOT be called and the
//     eye is skipped by name, not counted as drawn.
//
// FilamentScenePlan is the pure, always-compiled half;
// FilamentSceneLifecycle is the state machine the wrapper
// (filament_scene.h, LINKPOINT_OCULUS_HAVE_FILAMENT only)
// drives: double-create, destroy mid-frame or between
// eyes, out-of-order eyes, and end-without-begin all
// refuse by name and change nothing. No cube/material yet
// (compiled material package is its own leg); this is the
// coloured-background scene the cube will join.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; scene creation is not exercised without a
// runtime answering.
#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_engine_plan.h"
#include "linkpoint_oculus/xr_locate_views_probe.h"
#include "linkpoint_oculus/xr_scene.h"

namespace lpoculus {

// Near/far for the spike camera, metres. Near is close
// enough for hands/UI panels; far covers a full region
// diagonal without pretending at SL's 4096 m draw cap.
constexpr double kFilamentSceneNear = 0.05;
constexpr double kFilamentSceneFar = 512.0;

enum class FilamentSceneCreateStep {
    kCreateRenderer,
    kCreateScene,
    kCreateSkybox,
    kCreateLeftView,
    kCreateRightView,
    kCreateLeftCamera,
    kCreateRightCamera,
    kConfigureViews,
};

// Scene objects die before the eye swapchains/Engine
// (M19.22 teardown continues after this list).
enum class FilamentSceneTeardownStep {
    kDestroyViews,
    kDestroyCameras,
    kDestroySkybox,
    kDestroyScene,
    kDestroyRenderer,
};

// One eye's scene inputs: viewport at the swapchain
// extent, spike clear/skybox colour, and the FOV frustum
// Camera::setProjection will take.
struct FilamentEyeScenePlan {
    uint32_t viewport_width = 0;
    uint32_t viewport_height = 0;
    ClearColor clear{};
    double frustum_left = 0.0;
    double frustum_right = 0.0;
    double frustum_bottom = 0.0;
    double frustum_top = 0.0;
    double near_plane = kFilamentSceneNear;
    double far_plane = kFilamentSceneFar;
};

// The pure scene plan. `blockers` is every reason the
// scene must not be created; empty = ready. Fields are
// filled even when blocked where they can be.
struct FilamentScenePlan {
    std::vector<FilamentEyeScenePlan> eyes;
    bool post_processing_enabled = false;
    bool blend_opaque = true;
    bool renderer_clear = true;
    bool renderer_discard = true;
    bool camera_pose_identity = false;  // M19.25 head pose
    std::vector<FilamentSceneCreateStep> creation_order;
    std::vector<FilamentSceneTeardownStep> teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the plan. The Engine must be swapchains-live
// (scene objects render into those swapchains; creating
// them on a bare Engine would strand them at teardown),
// the seam plan must be ready (its blockers carry
// through, incl. not-linked), the spike SceneConfig must
// validate, exactly two located views with finite,
// ordered, sub-hemisphere FOV angles, and 0 < near < far
// finite — each unmet condition blocks by name.
FilamentScenePlan build_filament_scene_plan(
    FilamentEngineState engine_state,
    const FilamentSeamPlan& seam, const SceneConfig& scene,
    const std::vector<ViewMirror>& views,
    double near_plane = kFilamentSceneNear,
    double far_plane = kFilamentSceneFar);

enum class FilamentSceneState {
    kIdle,
    kSceneLive,
    kRenderingEye,
};

struct FilamentSceneDecision {
    FilamentSceneState state = FilamentSceneState::kIdle;
    uint64_t generation = 0;
    uint64_t frames_completed = 0;
    uint64_t eyes_skipped = 0;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

// State machine for the scene objects + per-frame eye
// sequencing. Eyes render left (0) then right (1); a
// frame completes when the right eye ends. Destroy is
// refused while an eye is rendering or a frame is half
// done (abort_frame() between eyes is the named way
// out). A failed creation rolls back to Idle for retry.
class FilamentSceneLifecycle {
public:
    FilamentSceneLifecycle() = default;
    FilamentSceneLifecycle(const FilamentSceneLifecycle&) =
        delete;
    FilamentSceneLifecycle& operator=(
        const FilamentSceneLifecycle&) = delete;

    FilamentSceneDecision create(
        const FilamentScenePlan& plan);
    FilamentSceneDecision note_create_failed();
    FilamentSceneDecision begin_eye(size_t eye_index);
    // endFrame() was called for this eye.
    FilamentSceneDecision end_eye(size_t eye_index);
    // beginFrame() returned false: no endFrame, eye not
    // drawn, sequencing moves on.
    FilamentSceneDecision note_eye_skipped(size_t eye_index);
    // Between eyes only: abandon the half-done frame.
    FilamentSceneDecision abort_frame();
    FilamentSceneDecision destroy();

    FilamentSceneState state() const;
    uint64_t generation() const;
    uint64_t frames_completed() const;
    // Eye expected next (0/1), or 2 when no frame is open.
    size_t next_eye() const;

private:
    FilamentSceneDecision decision_locked(
        std::vector<std::string> blockers) const;
    FilamentSceneDecision finish_eye_locked(
        size_t eye_index, bool drawn, const char* verb);

    mutable std::mutex mutex_;
    FilamentSceneState state_ = FilamentSceneState::kIdle;
    uint64_t generation_ = 0;
    uint64_t frames_completed_ = 0;
    uint64_t eyes_skipped_ = 0;
    size_t next_eye_ = 2;
    size_t rendering_eye_ = 2;
};

// One human line, e.g. "Filament scene plan ready:
// Renderer+Scene+Skybox, 2 eye Views 2064x2208, spike
// clears, FOV frustum near 0.05 far 512" or "Filament
// scene plan blocked: <first blocker> (+N more)".
std::string filament_scene_plan_summary(
    const FilamentScenePlan& plan);

}  // namespace lpoculus
