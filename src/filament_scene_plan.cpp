// filament_scene_plan.cpp — see filament_scene_plan.h.
#include "linkpoint_oculus/filament_scene_plan.h"

#include <cmath>

namespace lpoculus {
namespace {

constexpr double kHalfPi = 1.5707963267948966;

const char* engine_state_name(FilamentEngineState state) {
    switch (state) {
        case FilamentEngineState::kIdle:
            return "idle (no Engine)";
        case FilamentEngineState::kEngineLive:
            return "engine-live (no eye swapchains yet)";
        case FilamentEngineState::kSwapchainsLive:
            return "swapchains-live";
    }
    return "unknown";
}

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

FilamentScenePlan build_filament_scene_plan(
    FilamentEngineState engine_state,
    const FilamentSeamPlan& seam, const SceneConfig& scene,
    const std::vector<ViewMirror>& views, double near_plane,
    double far_plane) {
    FilamentScenePlan plan;
    plan.creation_order = {
        FilamentSceneCreateStep::kCreateRenderer,
        FilamentSceneCreateStep::kCreateScene,
        FilamentSceneCreateStep::kCreateSkybox,
        FilamentSceneCreateStep::kCreateLeftView,
        FilamentSceneCreateStep::kCreateRightView,
        FilamentSceneCreateStep::kCreateLeftCamera,
        FilamentSceneCreateStep::kCreateRightCamera,
        FilamentSceneCreateStep::kConfigureViews,
    };
    plan.teardown_order = {
        FilamentSceneTeardownStep::kDestroyViews,
        FilamentSceneTeardownStep::kDestroyCameras,
        FilamentSceneTeardownStep::kDestroySkybox,
        FilamentSceneTeardownStep::kDestroyScene,
        FilamentSceneTeardownStep::kDestroyRenderer,
    };

    if (engine_state !=
        FilamentEngineState::kSwapchainsLive)
        plan.blockers.push_back(
            std::string(
                "Filament Engine is not swapchains-live "
                "(state: ") +
            engine_state_name(engine_state) +
            "); scene objects render into the eye "
            "swapchains");
    for (const std::string& blocker : seam.blockers)
        plan.blockers.push_back(blocker);
    if (!valid_scene_config(scene))
        plan.blockers.push_back(
            "spike SceneConfig is invalid (clear colours / "
            "cube fields out of range)");
    if (!std::isfinite(near_plane) || near_plane <= 0.0)
        plan.blockers.push_back(
            "camera near plane must be finite and > 0");
    if (!std::isfinite(far_plane) ||
        far_plane <= near_plane)
        plan.blockers.push_back(
            "camera far plane must be finite and beyond "
            "the near plane");
    if (views.size() != 2)
        plan.blockers.push_back(
            "expected 2 located views for the eye "
            "cameras, got " +
            std::to_string(views.size()));
    if (seam.eyes.size() != 2)
        plan.blockers.push_back(
            "expected 2 swapchain extents for the eye "
            "viewports, got " +
            std::to_string(seam.eyes.size()));

    const size_t eye_count =
        views.size() < seam.eyes.size() ? views.size()
                                        : seam.eyes.size();
    for (size_t eye = 0; eye < eye_count && eye < 2; ++eye) {
        FilamentEyeScenePlan eye_plan;
        eye_plan.viewport_width = seam.eyes[eye].width;
        eye_plan.viewport_height = seam.eyes[eye].height;
        eye_plan.clear =
            eye == 0 ? scene.clear_left : scene.clear_right;
        eye_plan.near_plane = near_plane;
        eye_plan.far_plane = far_plane;
        const std::string name =
            "eye " + std::to_string(eye) + " ";
        if (eye_plan.viewport_width == 0 ||
            eye_plan.viewport_height == 0)
            plan.blockers.push_back(
                name + "viewport extent is zero");
        if (!valid_fov(views[eye].fov)) {
            plan.blockers.push_back(
                name +
                "located FOV is non-finite, unordered, or "
                "at/beyond a hemisphere");
        } else if (std::isfinite(near_plane) &&
                   near_plane > 0.0) {
            eye_plan.frustum_left =
                std::tan(static_cast<double>(views[eye].fov.angle_left)) *
                near_plane;
            eye_plan.frustum_right =
                std::tan(static_cast<double>(views[eye].fov.angle_right)) *
                near_plane;
            eye_plan.frustum_bottom =
                std::tan(static_cast<double>(views[eye].fov.angle_down)) *
                near_plane;
            eye_plan.frustum_top =
                std::tan(static_cast<double>(views[eye].fov.angle_up)) *
                near_plane;
        }
        plan.eyes.push_back(eye_plan);
    }
    return plan;
}

FilamentSceneDecision
FilamentSceneLifecycle::decision_locked(
    std::vector<std::string> blockers) const {
    FilamentSceneDecision decision;
    decision.state = state_;
    decision.generation = generation_;
    decision.frames_completed = frames_completed_;
    decision.eyes_skipped = eyes_skipped_;
    decision.blockers = std::move(blockers);
    return decision;
}

FilamentSceneDecision FilamentSceneLifecycle::create(
    const FilamentScenePlan& plan) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != FilamentSceneState::kIdle)
        return decision_locked(
            {"Filament scene already exists; destroy it "
             "before creating another"});
    if (!plan.ready())
        return decision_locked(plan.blockers);
    state_ = FilamentSceneState::kSceneLive;
    next_eye_ = 2;
    rendering_eye_ = 2;
    ++generation_;
    return decision_locked({});
}

FilamentSceneDecision
FilamentSceneLifecycle::note_create_failed() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentSceneState::kIdle)
        return decision_locked(
            {"no Filament scene creation to roll back"});
    if (state_ == FilamentSceneState::kRenderingEye)
        return decision_locked(
            {"cannot roll back scene creation while an "
             "eye is rendering"});
    state_ = FilamentSceneState::kIdle;
    next_eye_ = 2;
    rendering_eye_ = 2;
    return decision_locked({});
}

FilamentSceneDecision FilamentSceneLifecycle::begin_eye(
    size_t eye_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentSceneState::kIdle)
        return decision_locked(
            {"no Filament scene to render with"});
    if (state_ == FilamentSceneState::kRenderingEye)
        return decision_locked(
            {"eye " + std::to_string(rendering_eye_) +
             " is already rendering; end it before "
             "beginning eye " +
             std::to_string(eye_index)});
    const size_t expected = next_eye_ == 2 ? 0 : next_eye_;
    if (eye_index != expected)
        return decision_locked(
            {"eyes render left then right; expected eye " +
             std::to_string(expected) + ", got eye " +
             std::to_string(eye_index)});
    state_ = FilamentSceneState::kRenderingEye;
    rendering_eye_ = eye_index;
    return decision_locked({});
}

FilamentSceneDecision
FilamentSceneLifecycle::finish_eye_locked(size_t eye_index,
                                          bool drawn,
                                          const char* verb) {
    if (state_ != FilamentSceneState::kRenderingEye)
        return decision_locked(
            {std::string("no eye is rendering to ") + verb});
    if (eye_index != rendering_eye_)
        return decision_locked(
            {"eye " + std::to_string(rendering_eye_) +
             " is rendering, not eye " +
             std::to_string(eye_index)});
    state_ = FilamentSceneState::kSceneLive;
    rendering_eye_ = 2;
    if (!drawn) ++eyes_skipped_;
    if (eye_index == 0) {
        next_eye_ = 1;
    } else {
        next_eye_ = 2;
        ++frames_completed_;
    }
    return decision_locked({});
}

FilamentSceneDecision FilamentSceneLifecycle::end_eye(
    size_t eye_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    return finish_eye_locked(eye_index, true, "end");
}

FilamentSceneDecision
FilamentSceneLifecycle::note_eye_skipped(size_t eye_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    return finish_eye_locked(eye_index, false, "skip");
}

FilamentSceneDecision FilamentSceneLifecycle::abort_frame() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentSceneState::kIdle)
        return decision_locked(
            {"no Filament scene frame to abort"});
    if (state_ == FilamentSceneState::kRenderingEye)
        return decision_locked(
            {"eye " + std::to_string(rendering_eye_) +
             " is rendering; endFrame is mandatory once "
             "beginFrame succeeded"});
    if (next_eye_ == 2)
        return decision_locked(
            {"no half-done Filament frame to abort"});
    next_eye_ = 2;
    return decision_locked({});
}

FilamentSceneDecision FilamentSceneLifecycle::destroy() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentSceneState::kIdle)
        return decision_locked(
            {"no Filament scene to destroy"});
    if (state_ == FilamentSceneState::kRenderingEye)
        return decision_locked(
            {"eye " + std::to_string(rendering_eye_) +
             " is rendering; end it before destroying "
             "the scene"});
    if (next_eye_ != 2)
        return decision_locked(
            {"a Filament frame is half done (right eye "
             "still owed); finish or abort it before "
             "destroying the scene"});
    state_ = FilamentSceneState::kIdle;
    return decision_locked({});
}

FilamentSceneState FilamentSceneLifecycle::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

uint64_t FilamentSceneLifecycle::generation() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return generation_;
}

uint64_t FilamentSceneLifecycle::frames_completed() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return frames_completed_;
}

size_t FilamentSceneLifecycle::next_eye() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return next_eye_;
}

std::string filament_scene_plan_summary(
    const FilamentScenePlan& plan) {
    if (!plan.ready()) {
        std::string out = "Filament scene plan blocked: ";
        out += plan.blockers.empty()
                   ? std::string("plan not ready")
                   : plan.blockers[0];
        if (plan.blockers.size() > 1)
            out += " (+" +
                   std::to_string(plan.blockers.size() - 1) +
                   " more)";
        return out;
    }
    std::string out =
        "Filament scene plan ready: Renderer+Scene+"
        "Skybox, 2 eye Views";
    if (plan.eyes.size() == 2)
        out += " " +
               std::to_string(plan.eyes[0].viewport_width) +
               "x" +
               std::to_string(plan.eyes[0].viewport_height);
    out += ", spike clears, FOV frustum near " +
           std::to_string(kFilamentSceneNear) + " far " +
           std::to_string(
               static_cast<int64_t>(kFilamentSceneFar));
    return out;
}

}  // namespace lpoculus
