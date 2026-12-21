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
#include <backend/DriverEnums.h>

// Generated at build time: matc output for
// materials/cube.mat, embedded (CMakeLists M19.27).
#include "cube_material_package.h"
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
        if (scene_ != nullptr && cube_entity_) {
            scene_->remove(cube_entity_);
        }
        if (cube_entity_) {
            engine->getRenderableManager().destroy(cube_entity_);
            engine->getTransformManager().destroy(cube_entity_);
            utils::EntityManager::get().destroy(cube_entity_);
            cube_entity_ = utils::Entity{};
        }
        if (cube_indices_ != nullptr) {
            engine->destroy(cube_indices_);
            cube_indices_ = nullptr;
        }
        if (cube_vertices_ != nullptr) {
            engine->destroy(cube_vertices_);
            cube_vertices_ = nullptr;
        }
        if (cube_instance_ != nullptr) {
            engine->destroy(cube_instance_);
            cube_instance_ = nullptr;
        }
        if (cube_material_ != nullptr) {
            engine->destroy(cube_material_);
            cube_material_ = nullptr;
        }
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
    const FilamentScenePlan& plan,
    const SceneConfig& scene_config) {
    const FilamentCubePlan cube_plan =
        build_filament_cube_plan(scene_config,
                                 kCubeMaterialPackage_size);
    if (!cube_plan.ready()) {
        return failed(lifecycle_,
                      cube_plan.blockers[0].c_str());
    }
    scene_config_ = scene_config;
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

    // M19.27 cube, in plan order. Buffer data is copied
    // by Filament's upload; the plan arrays outlive the
    // setBuffer calls here, and no callback frees them.
    cube_material_ = filament::Material::Builder()
                         .package(kCubeMaterialPackage,
                                  kCubeMaterialPackage_size)
                         .build(*filament_engine);
    cube_instance_ = cube_material_->createInstance();
    cube_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(cube_plan.u_color[0]),
            static_cast<float>(cube_plan.u_color[1]),
            static_cast<float>(cube_plan.u_color[2]),
            static_cast<float>(cube_plan.u_color[3])));
    cube_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(
                static_cast<uint32_t>(kFilamentCubeVertexCount))
            .bufferCount(1)
            .attribute(filament::VertexAttribute::POSITION, 0,
                       filament::VertexBuffer::AttributeType::FLOAT3,
                       0, static_cast<uint8_t>(
                              kFilamentCubeVertexStride))
            .attribute(filament::VertexAttribute::COLOR, 0,
                       filament::VertexBuffer::AttributeType::FLOAT4,
                       12, static_cast<uint8_t>(
                               kFilamentCubeVertexStride))
            .build(*filament_engine);
    cube_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            cube_plan.vertices.data(),
            sizeof(cube_plan.vertices)));
    cube_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(
                static_cast<uint32_t>(kFilamentCubeIndexCount))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    cube_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            cube_plan.indices.data(),
            sizeof(cube_plan.indices)));
    cube_entity_ = utils::EntityManager::get().create();
    double world[16];
    filament_cube_world_matrix(scene_config_, 0, world);
    filament_engine->getTransformManager().create(
        cube_entity_, filament::TransformManager::Instance{},
        filament::math::mat4(
            filament::math::double4(world[0], world[1],
                                    world[2], world[3]),
            filament::math::double4(world[4], world[5],
                                    world[6], world[7]),
            filament::math::double4(world[8], world[9],
                                    world[10], world[11]),
            filament::math::double4(world[12], world[13],
                                    world[14], world[15])));
    const float half =
        static_cast<float>(cube_plan.half_extent);
    filament::RenderableManager::Builder(1)
        .boundingBox({{0.0f, 0.0f, 0.0f}, {half, half, half}})
        .material(0, cube_instance_)
        .geometry(0,
                  filament::RenderableManager::PrimitiveType::
                      TRIANGLES,
                  cube_vertices_, cube_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, cube_entity_);
    scene_->addEntity(cube_entity_);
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

    // M19.27 cube spin: frame index = completed frames,
    // so both eyes see the same cube this frame.
    if (cube_entity_) {
        double world[16];
        if (filament_cube_world_matrix(
                scene_config_,
                lifecycle_.frames_completed(), world)) {
            auto& transforms =
                engine.engine()->getTransformManager();
            transforms.setTransform(
                transforms.getInstance(cube_entity_),
                filament::math::mat4(
                    filament::math::double4(
                        world[0], world[1], world[2], world[3]),
                    filament::math::double4(
                        world[4], world[5], world[6], world[7]),
                    filament::math::double4(
                        world[8], world[9], world[10],
                        world[11]),
                    filament::math::double4(
                        world[12], world[13], world[14],
                        world[15])));
        }
    }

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
        // Cube first (its plan teardown order), while the
        // Scene it was added to is still alive.
        if (scene_ != nullptr && cube_entity_) {
            scene_->remove(cube_entity_);
        }
        if (cube_entity_) {
            filament_engine->getRenderableManager().destroy(
                cube_entity_);
            filament_engine->getTransformManager().destroy(
                cube_entity_);
            utils::EntityManager::get().destroy(cube_entity_);
            cube_entity_ = utils::Entity{};
        }
        filament_engine->destroy(cube_indices_);
        cube_indices_ = nullptr;
        filament_engine->destroy(cube_vertices_);
        cube_vertices_ = nullptr;
        filament_engine->destroy(cube_instance_);
        cube_instance_ = nullptr;
        filament_engine->destroy(cube_material_);
        cube_material_ = nullptr;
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
