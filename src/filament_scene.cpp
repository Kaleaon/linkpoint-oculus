// filament_scene.cpp — see filament_scene.h.
//
// Empty translation unit unless Filament is linked
// (LINKPOINT_OCULUS_HAVE_FILAMENT). Syntax-checked
// against the pinned Filament 1.81 headers; scene
// creation/rendering itself is not exercised without a
// runtime answering.
#include "linkpoint_oculus/filament_scene.h"

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <filament/Engine.h>
#include <filament/Viewport.h>
#include <math/mat4.h>
#include <math/vec4.h>
#include <utils/EntityManager.h>

namespace lpoculus {
namespace {

FilamentSceneDecision failed(
    const FilamentSceneLifecycle& lifecycle,
    const char* blocker) {
    FilamentSceneDecision decision;
    decision.state = lifecycle.state();
    decision.generation = lifecycle.generation();
    decision.frames_completed =
        lifecycle.frames_completed();
    decision.blockers = {blocker};
    return decision;
}

filament::math::float4 to_float4(const ClearColor& color) {
    return filament::math::float4(
        static_cast<float>(color.r),
        static_cast<float>(color.g),
        static_cast<float>(color.b),
        static_cast<float>(color.a));
}

}  // namespace

void XrFilamentScene::rollback_create(
    filament::Engine* engine) {
    if (engine != nullptr) {
        for (size_t eye = 0; eye < 2; ++eye) {
            if (views_[eye] != nullptr) {
                engine->destroy(views_[eye]);
                views_[eye] = nullptr;
            }
            if (cameras_[eye] != nullptr) {
                engine->destroyCameraComponent(
                    camera_entities_[eye]);
                cameras_[eye] = nullptr;
            }
            if (camera_entities_[eye]) {
                utils::EntityManager::get().destroy(
                    camera_entities_[eye]);
                camera_entities_[eye] = utils::Entity{};
            }
        }
        if (skybox_ != nullptr) {
            engine->destroy(skybox_);
            skybox_ = nullptr;
        }
        if (scene_ != nullptr) {
            engine->destroy(scene_);
            scene_ = nullptr;
        }
        if (renderer_ != nullptr) {
            engine->destroy(renderer_);
            renderer_ = nullptr;
        }
    }
    lifecycle_.note_create_failed();
}

FilamentSceneDecision XrFilamentScene::create(
    XrFilamentEngine& engine,
    const FilamentScenePlan& plan) {
    if (engine.engine() == nullptr ||
        engine.state() !=
            FilamentEngineState::kSwapchainsLive) {
        return failed(
            lifecycle_,
            "Filament Engine is not swapchains-live; "
            "scene objects render into the eye "
            "swapchains");
    }
    const FilamentSceneDecision begun =
        lifecycle_.create(plan);
    if (!begun.ok()) return begun;
    plan_ = plan;
    filament::Engine* filament_engine = engine.engine();

    // Creation order (plan): Renderer, Scene, Skybox,
    // per-eye Views, per-eye Cameras, configure.
    renderer_ = filament_engine->createRenderer();
    scene_ = filament_engine->createScene();
    skybox_ = filament::Skybox::Builder()
                  .color(to_float4(plan.eyes[0].clear))
                  .build(*filament_engine);
    scene_->setSkybox(skybox_);
    for (size_t eye = 0; eye < 2; ++eye) {
        views_[eye] = filament_engine->createView();
        camera_entities_[eye] =
            utils::EntityManager::get().create();
        cameras_[eye] = filament_engine->createCamera(
            camera_entities_[eye]);
        const FilamentEyeScenePlan& eye_plan =
            plan.eyes[eye];
        cameras_[eye]->setProjection(
            filament::Camera::Projection::PERSPECTIVE,
            eye_plan.frustum_left, eye_plan.frustum_right,
            eye_plan.frustum_bottom, eye_plan.frustum_top,
            eye_plan.near_plane, eye_plan.far_plane);
        views_[eye]->setScene(scene_);
        views_[eye]->setCamera(cameras_[eye]);
        views_[eye]->setViewport(filament::Viewport(
            0, 0, eye_plan.viewport_width,
            eye_plan.viewport_height));
        views_[eye]->setPostProcessingEnabled(
            plan.post_processing_enabled);
        views_[eye]->setBlendMode(
            filament::View::BlendMode::OPAQUE);
    }
    return begun;
}

FilamentSceneDecision XrFilamentScene::render_eye(
    XrFilamentEngine& engine,
    const FilamentEyeFramePlan& eye_plan) {
    const size_t eye_index = eye_plan.eye_index;
    if (eye_index >= 2 || views_[eye_index] == nullptr ||
        cameras_[eye_index] == nullptr ||
        engine.swapchain(eye_index) == nullptr) {
        return failed(lifecycle_,
                      "no live Filament View/swapchain "
                      "for that eye");
    }
    if (!eye_plan.camera.ready()) {
        return failed(lifecycle_,
                      "located camera pose plan is not "
                      "ready for that eye");
    }
    const FilamentSceneDecision begun =
        lifecycle_.begin_eye(eye_index);
    if (!begun.ok()) return begun;

    // M19.25 head pose: the located view pose verbatim
    // (axes agree, filament_frame_plan.h) plus this
    // frame's FOV frustum, before beginFrame queues the
    // render.
    const double* m = eye_plan.camera.model_matrix;
    cameras_[eye_index]->setModelMatrix(
        filament::math::mat4(
            filament::math::double4(m[0], m[1], m[2], m[3]),
            filament::math::double4(m[4], m[5], m[6], m[7]),
            filament::math::double4(m[8], m[9], m[10],
                                    m[11]),
            filament::math::double4(m[12], m[13], m[14],
                                    m[15])));
    cameras_[eye_index]->setProjection(
        filament::Camera::Projection::PERSPECTIVE,
        eye_plan.frustum_left, eye_plan.frustum_right,
        eye_plan.frustum_bottom, eye_plan.frustum_top,
        eye_plan.near_plane, eye_plan.far_plane);

    const ClearColor& clear = eye_plan.clear;
    skybox_->setColor(to_float4(clear));
    filament::Renderer::ClearOptions options;
    options.clearColor = filament::math::double4(
        clear.r, clear.g, clear.b, clear.a);
    options.clear = plan_.renderer_clear;
    options.discard = plan_.renderer_discard;
    renderer_->setClearOptions(options);

    if (!renderer_->beginFrame(
            engine.swapchain(eye_index))) {
        // Frame pacing refused: endFrame must not be
        // called, and the eye is skipped, not drawn.
        FilamentSceneDecision skipped =
            lifecycle_.note_eye_skipped(eye_index);
        skipped.blockers.push_back(
            "Filament Renderer::beginFrame refused "
            "(frame pacing); eye skipped, endFrame not "
            "called");
        return skipped;
    }
    renderer_->render(views_[eye_index]);
    renderer_->endFrame();
    return lifecycle_.end_eye(eye_index);
}

FilamentSceneDecision XrFilamentScene::destroy(
    XrFilamentEngine& engine) {
    const FilamentSceneDecision decision =
        lifecycle_.destroy();
    if (!decision.ok()) return decision;
    // Teardown order (plan): Views, Cameras, Skybox,
    // Scene, Renderer — before swapchains/Engine.
    filament::Engine* filament_engine = engine.engine();
    if (filament_engine != nullptr) {
        for (size_t eye = 0; eye < 2; ++eye) {
            filament_engine->destroy(views_[eye]);
            views_[eye] = nullptr;
            filament_engine->destroyCameraComponent(
                camera_entities_[eye]);
            cameras_[eye] = nullptr;
            utils::EntityManager::get().destroy(
                camera_entities_[eye]);
            camera_entities_[eye] = utils::Entity{};
        }
        filament_engine->destroy(skybox_);
        skybox_ = nullptr;
        filament_engine->destroy(scene_);
        scene_ = nullptr;
        filament_engine->destroy(renderer_);
        renderer_ = nullptr;
    }
    return decision;
}

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
