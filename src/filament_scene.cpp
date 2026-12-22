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

// Column-major double[16] (the plans' layout) as a
// Filament mat4 (columns in order).
filament::math::mat4 to_mat4(const double m[16]) {
    return filament::math::mat4(
        filament::math::double4(m[0], m[1], m[2], m[3]),
        filament::math::double4(m[4], m[5], m[6], m[7]),
        filament::math::double4(m[8], m[9], m[10], m[11]),
        filament::math::double4(m[12], m[13], m[14],
                                m[15]));
}

}  // namespace

void XrFilamentScene::rollback_create(
    filament::Engine* engine) {
    if (engine != nullptr) {
        // Teleport marker first (created last; its
        // instance borrows the cube material). It is
        // out of scene until shown — removal only when
        // in scene.
        if (scene_ != nullptr && marker_in_scene_) {
            scene_->remove(marker_entity_);
            marker_in_scene_ = false;
        }
        if (marker_entity_) {
            engine->getRenderableManager().destroy(
                marker_entity_);
            engine->getTransformManager().destroy(
                marker_entity_);
            utils::EntityManager::get().destroy(
                marker_entity_);
            marker_entity_ = utils::Entity{};
        }
        if (marker_instance_ != nullptr) {
            engine->destroy(marker_instance_);
            marker_instance_ = nullptr;
        }
        if (marker_indices_ != nullptr) {
            engine->destroy(marker_indices_);
            marker_indices_ = nullptr;
        }
        if (marker_vertices_ != nullptr) {
            engine->destroy(marker_vertices_);
            marker_vertices_ = nullptr;
        }
        // Controller grips next (created after the
        // grid, origin marker, distance rings,
        // cardinal pillars, compass letters, corner
        // posts, edge rails, floor strips, corner
        // caps, teleport range ring, distance
        // labels, height ruler, and height labels,
        // before the teleport
        // marker; out of scene
        // until
        // shown — removal only when in scene; their
        // instances borrow the cube material).
        for (int hand = 1; hand >= 0; --hand) {
            if (scene_ != nullptr &&
                grip_in_scene_[hand]) {
                scene_->remove(grip_entities_[hand]);
                grip_in_scene_[hand] = false;
            }
            if (grip_entities_[hand]) {
                engine->getRenderableManager().destroy(
                    grip_entities_[hand]);
                engine->getTransformManager().destroy(
                    grip_entities_[hand]);
                utils::EntityManager::get().destroy(
                    grip_entities_[hand]);
                grip_entities_[hand] = utils::Entity{};
            }
            if (grip_instances_[hand] != nullptr) {
                engine->destroy(grip_instances_[hand]);
                grip_instances_[hand] = nullptr;
            }
        }
        if (grip_indices_ != nullptr) {
            engine->destroy(grip_indices_);
            grip_indices_ = nullptr;
        }
        if (grip_vertices_ != nullptr) {
            engine->destroy(grip_vertices_);
            grip_vertices_ = nullptr;
        }
        // Height labels next (created after the
        // height ruler, before the grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr &&
            height_labels_entity_) {
            scene_->remove(height_labels_entity_);
        }
        if (height_labels_entity_) {
            engine->getRenderableManager().destroy(
                height_labels_entity_);
            engine->getTransformManager().destroy(
                height_labels_entity_);
            utils::EntityManager::get().destroy(
                height_labels_entity_);
            height_labels_entity_ = utils::Entity{};
        }
        if (height_labels_instance_ != nullptr) {
            engine->destroy(height_labels_instance_);
            height_labels_instance_ = nullptr;
        }
        if (height_labels_indices_ != nullptr) {
            engine->destroy(height_labels_indices_);
            height_labels_indices_ = nullptr;
        }
        if (height_labels_vertices_ != nullptr) {
            engine->destroy(height_labels_vertices_);
            height_labels_vertices_ = nullptr;
        }
        // Height ruler next (created after the
        // distance labels, before the height
        // labels, grips and
        // teleport marker, in scene from creation;
        // its instance borrows the cube material).
        if (scene_ != nullptr &&
            height_ruler_entity_) {
            scene_->remove(height_ruler_entity_);
        }
        if (height_ruler_entity_) {
            engine->getRenderableManager().destroy(
                height_ruler_entity_);
            engine->getTransformManager().destroy(
                height_ruler_entity_);
            utils::EntityManager::get().destroy(
                height_ruler_entity_);
            height_ruler_entity_ = utils::Entity{};
        }
        if (height_ruler_instance_ != nullptr) {
            engine->destroy(height_ruler_instance_);
            height_ruler_instance_ = nullptr;
        }
        if (height_ruler_indices_ != nullptr) {
            engine->destroy(height_ruler_indices_);
            height_ruler_indices_ = nullptr;
        }
        if (height_ruler_vertices_ != nullptr) {
            engine->destroy(height_ruler_vertices_);
            height_ruler_vertices_ = nullptr;
        }
        // Distance labels next (created after the
        // teleport range ring, before the height
        // ruler, grips and teleport marker, in scene
        // from creation; their instance borrows the
        // cube material).
        if (scene_ != nullptr &&
            distance_labels_entity_) {
            scene_->remove(distance_labels_entity_);
        }
        if (distance_labels_entity_) {
            engine->getRenderableManager().destroy(
                distance_labels_entity_);
            engine->getTransformManager().destroy(
                distance_labels_entity_);
            utils::EntityManager::get().destroy(
                distance_labels_entity_);
            distance_labels_entity_ = utils::Entity{};
        }
        if (distance_labels_instance_ != nullptr) {
            engine->destroy(distance_labels_instance_);
            distance_labels_instance_ = nullptr;
        }
        if (distance_labels_indices_ != nullptr) {
            engine->destroy(distance_labels_indices_);
            distance_labels_indices_ = nullptr;
        }
        if (distance_labels_vertices_ != nullptr) {
            engine->destroy(distance_labels_vertices_);
            distance_labels_vertices_ = nullptr;
        }
        // Teleport range ring next (created after
        // the corner caps, before the distance
        // labels, grips and teleport marker, in
        // scene from creation; its instance borrows
        // the cube material).
        if (scene_ != nullptr && range_ring_entity_) {
            scene_->remove(range_ring_entity_);
        }
        if (range_ring_entity_) {
            engine->getRenderableManager().destroy(
                range_ring_entity_);
            engine->getTransformManager().destroy(
                range_ring_entity_);
            utils::EntityManager::get().destroy(
                range_ring_entity_);
            range_ring_entity_ = utils::Entity{};
        }
        if (range_ring_instance_ != nullptr) {
            engine->destroy(range_ring_instance_);
            range_ring_instance_ = nullptr;
        }
        if (range_ring_indices_ != nullptr) {
            engine->destroy(range_ring_indices_);
            range_ring_indices_ = nullptr;
        }
        if (range_ring_vertices_ != nullptr) {
            engine->destroy(range_ring_vertices_);
            range_ring_vertices_ = nullptr;
        }
        // Corner caps next (created after the
        // floor strips, before the teleport range
        // ring, grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr && caps_entity_) {
            scene_->remove(caps_entity_);
        }
        if (caps_entity_) {
            engine->getRenderableManager().destroy(
                caps_entity_);
            engine->getTransformManager().destroy(
                caps_entity_);
            utils::EntityManager::get().destroy(
                caps_entity_);
            caps_entity_ = utils::Entity{};
        }
        if (caps_instance_ != nullptr) {
            engine->destroy(caps_instance_);
            caps_instance_ = nullptr;
        }
        if (caps_indices_ != nullptr) {
            engine->destroy(caps_indices_);
            caps_indices_ = nullptr;
        }
        if (caps_vertices_ != nullptr) {
            engine->destroy(caps_vertices_);
            caps_vertices_ = nullptr;
        }
        // Floor strips next (created after the
        // edge rails, before the corner caps, grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr && strips_entity_) {
            scene_->remove(strips_entity_);
        }
        if (strips_entity_) {
            engine->getRenderableManager().destroy(
                strips_entity_);
            engine->getTransformManager().destroy(
                strips_entity_);
            utils::EntityManager::get().destroy(
                strips_entity_);
            strips_entity_ = utils::Entity{};
        }
        if (strips_instance_ != nullptr) {
            engine->destroy(strips_instance_);
            strips_instance_ = nullptr;
        }
        if (strips_indices_ != nullptr) {
            engine->destroy(strips_indices_);
            strips_indices_ = nullptr;
        }
        if (strips_vertices_ != nullptr) {
            engine->destroy(strips_vertices_);
            strips_vertices_ = nullptr;
        }
        // Edge rails next (created after the
        // corner posts, before the grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr && rails_entity_) {
            scene_->remove(rails_entity_);
        }
        if (rails_entity_) {
            engine->getRenderableManager().destroy(
                rails_entity_);
            engine->getTransformManager().destroy(
                rails_entity_);
            utils::EntityManager::get().destroy(
                rails_entity_);
            rails_entity_ = utils::Entity{};
        }
        if (rails_instance_ != nullptr) {
            engine->destroy(rails_instance_);
            rails_instance_ = nullptr;
        }
        if (rails_indices_ != nullptr) {
            engine->destroy(rails_indices_);
            rails_indices_ = nullptr;
        }
        if (rails_vertices_ != nullptr) {
            engine->destroy(rails_vertices_);
            rails_vertices_ = nullptr;
        }
        // Corner posts next (created after the
        // compass letters, before the grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr && posts_entity_) {
            scene_->remove(posts_entity_);
        }
        if (posts_entity_) {
            engine->getRenderableManager().destroy(
                posts_entity_);
            engine->getTransformManager().destroy(
                posts_entity_);
            utils::EntityManager::get().destroy(
                posts_entity_);
            posts_entity_ = utils::Entity{};
        }
        if (posts_instance_ != nullptr) {
            engine->destroy(posts_instance_);
            posts_instance_ = nullptr;
        }
        if (posts_indices_ != nullptr) {
            engine->destroy(posts_indices_);
            posts_indices_ = nullptr;
        }
        if (posts_vertices_ != nullptr) {
            engine->destroy(posts_vertices_);
            posts_vertices_ = nullptr;
        }
        // Compass letters next (created after the
        // cardinal pillars, before the grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr && letters_entity_) {
            scene_->remove(letters_entity_);
        }
        if (letters_entity_) {
            engine->getRenderableManager().destroy(
                letters_entity_);
            engine->getTransformManager().destroy(
                letters_entity_);
            utils::EntityManager::get().destroy(
                letters_entity_);
            letters_entity_ = utils::Entity{};
        }
        if (letters_instance_ != nullptr) {
            engine->destroy(letters_instance_);
            letters_instance_ = nullptr;
        }
        if (letters_indices_ != nullptr) {
            engine->destroy(letters_indices_);
            letters_indices_ = nullptr;
        }
        if (letters_vertices_ != nullptr) {
            engine->destroy(letters_vertices_);
            letters_vertices_ = nullptr;
        }
        // Cardinal pillars next (created after the
        // distance rings, before the grips and
        // teleport marker, in scene from creation;
        // their instance borrows the cube material).
        if (scene_ != nullptr && pillars_entity_) {
            scene_->remove(pillars_entity_);
        }
        if (pillars_entity_) {
            engine->getRenderableManager().destroy(
                pillars_entity_);
            engine->getTransformManager().destroy(
                pillars_entity_);
            utils::EntityManager::get().destroy(
                pillars_entity_);
            pillars_entity_ = utils::Entity{};
        }
        if (pillars_instance_ != nullptr) {
            engine->destroy(pillars_instance_);
            pillars_instance_ = nullptr;
        }
        if (pillars_indices_ != nullptr) {
            engine->destroy(pillars_indices_);
            pillars_indices_ = nullptr;
        }
        if (pillars_vertices_ != nullptr) {
            engine->destroy(pillars_vertices_);
            pillars_vertices_ = nullptr;
        }
        // Distance rings next (created after the
        // origin marker, before the cardinal pillars,
        // compass letters, corner posts, edge rails,
        // floor strips, corner caps, grips, and
        // teleport
        // marker, in scene from
        // creation; their instance borrows the cube
        // material).
        if (scene_ != nullptr && rings_entity_) {
            scene_->remove(rings_entity_);
        }
        if (rings_entity_) {
            engine->getRenderableManager().destroy(
                rings_entity_);
            engine->getTransformManager().destroy(
                rings_entity_);
            utils::EntityManager::get().destroy(
                rings_entity_);
            rings_entity_ = utils::Entity{};
        }
        if (rings_instance_ != nullptr) {
            engine->destroy(rings_instance_);
            rings_instance_ = nullptr;
        }
        if (rings_indices_ != nullptr) {
            engine->destroy(rings_indices_);
            rings_indices_ = nullptr;
        }
        if (rings_vertices_ != nullptr) {
            engine->destroy(rings_vertices_);
            rings_vertices_ = nullptr;
        }
        // Origin marker next (created after the
        // grid, before the distance rings, cardinal
        // pillars, compass letters, corner posts,
        // edge rails, floor strips, corner caps,
        // grips, and teleport marker, in
        // scene from creation;
        // its instance borrows the cube material).
        if (scene_ != nullptr && origin_entity_) {
            scene_->remove(origin_entity_);
        }
        if (origin_entity_) {
            engine->getRenderableManager().destroy(
                origin_entity_);
            engine->getTransformManager().destroy(
                origin_entity_);
            utils::EntityManager::get().destroy(
                origin_entity_);
            origin_entity_ = utils::Entity{};
        }
        if (origin_instance_ != nullptr) {
            engine->destroy(origin_instance_);
            origin_instance_ = nullptr;
        }
        if (origin_indices_ != nullptr) {
            engine->destroy(origin_indices_);
            origin_indices_ = nullptr;
        }
        if (origin_vertices_ != nullptr) {
            engine->destroy(origin_vertices_);
            origin_vertices_ = nullptr;
        }
        // Ground grid next (created before the
        // origin marker, distance rings, cardinal
        // pillars, compass letters, corner posts,
        // edge rails, floor strips, corner caps,
        // grips, and teleport marker,
        // in scene from creation; its instance
        // borrows the cube material).
        if (scene_ != nullptr && grid_entity_) {
            scene_->remove(grid_entity_);
        }
        if (grid_entity_) {
            engine->getRenderableManager().destroy(
                grid_entity_);
            engine->getTransformManager().destroy(
                grid_entity_);
            utils::EntityManager::get().destroy(
                grid_entity_);
            grid_entity_ = utils::Entity{};
        }
        if (grid_instance_ != nullptr) {
            engine->destroy(grid_instance_);
            grid_instance_ = nullptr;
        }
        if (grid_indices_ != nullptr) {
            engine->destroy(grid_indices_);
            grid_indices_ = nullptr;
        }
        if (grid_vertices_ != nullptr) {
            engine->destroy(grid_vertices_);
            grid_vertices_ = nullptr;
        }
        // Panel text next (its instance borrows the
        // cube material).
        if (scene_ != nullptr && text_entity_) {
            scene_->remove(text_entity_);
        }
        if (text_entity_) {
            engine->getRenderableManager().destroy(
                text_entity_);
            engine->getTransformManager().destroy(
                text_entity_);
            utils::EntityManager::get().destroy(
                text_entity_);
            text_entity_ = utils::Entity{};
        }
        if (text_instance_ != nullptr) {
            engine->destroy(text_instance_);
            text_instance_ = nullptr;
        }
        if (text_indices_ != nullptr) {
            engine->destroy(text_indices_);
            text_indices_ = nullptr;
        }
        if (text_vertices_ != nullptr) {
            engine->destroy(text_vertices_);
            text_vertices_ = nullptr;
        }
        // Buttons next (instances borrow the cube
        // material).
        for (size_t button = kFilamentPanelButtonCount;
             button-- > 0;) {
            if (scene_ != nullptr &&
                button_entities_[button]) {
                scene_->remove(button_entities_[button]);
            }
            if (button_entities_[button]) {
                engine->getRenderableManager().destroy(
                    button_entities_[button]);
                engine->getTransformManager().destroy(
                    button_entities_[button]);
                utils::EntityManager::get().destroy(
                    button_entities_[button]);
                button_entities_[button] = utils::Entity{};
            }
            if (button_instances_[button] != nullptr) {
                engine->destroy(button_instances_[button]);
                button_instances_[button] = nullptr;
            }
        }
        if (button_indices_ != nullptr) {
            engine->destroy(button_indices_);
            button_indices_ = nullptr;
        }
        if (button_vertices_ != nullptr) {
            engine->destroy(button_vertices_);
            button_vertices_ = nullptr;
        }
        // Panel next (created after the rays; its
        // instance borrows the cube material).
        if (scene_ != nullptr && panel_entity_) {
            scene_->remove(panel_entity_);
        }
        if (panel_entity_) {
            engine->getRenderableManager().destroy(
                panel_entity_);
            engine->getTransformManager().destroy(
                panel_entity_);
            utils::EntityManager::get().destroy(
                panel_entity_);
            panel_entity_ = utils::Entity{};
        }
        if (panel_instance_ != nullptr) {
            engine->destroy(panel_instance_);
            panel_instance_ = nullptr;
        }
        if (panel_indices_ != nullptr) {
            engine->destroy(panel_indices_);
            panel_indices_ = nullptr;
        }
        if (panel_vertices_ != nullptr) {
            engine->destroy(panel_vertices_);
            panel_vertices_ = nullptr;
        }
        // Aim rays next (created after the cube; their
        // instances borrow its material).
        for (int hand = 1; hand >= 0; --hand) {
            if (scene_ != nullptr && ray_in_scene_[hand]) {
                scene_->remove(ray_entities_[hand]);
                ray_in_scene_[hand] = false;
            }
            if (ray_entities_[hand]) {
                engine->getRenderableManager().destroy(
                    ray_entities_[hand]);
                engine->getTransformManager().destroy(
                    ray_entities_[hand]);
                utils::EntityManager::get().destroy(
                    ray_entities_[hand]);
                ray_entities_[hand] = utils::Entity{};
            }
            if (ray_instances_[hand] != nullptr) {
                engine->destroy(ray_instances_[hand]);
                ray_instances_[hand] = nullptr;
            }
        }
        if (ray_indices_ != nullptr) {
            engine->destroy(ray_indices_);
            ray_indices_ = nullptr;
        }
        if (ray_vertices_ != nullptr) {
            engine->destroy(ray_vertices_);
            ray_vertices_ = nullptr;
        }
        if (scene_ != nullptr && cube_entity_ &&
            cube_in_scene_) {
            scene_->remove(cube_entity_);
            cube_in_scene_ = false;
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
    const FilamentRayPlan ray_plan =
        build_filament_ray_plan(kCubeMaterialPackage_size);
    if (!ray_plan.ready()) {
        return failed(lifecycle_,
                      ray_plan.blockers[0].c_str());
    }
    const FilamentPanelPlan panel_plan =
        build_filament_panel_plan(
            kCubeMaterialPackage_size);
    if (!panel_plan.ready()) {
        return failed(lifecycle_,
                      panel_plan.blockers[0].c_str());
    }
    const FilamentGroundGridPlan grid_plan =
        build_filament_ground_grid_plan(
            kCubeMaterialPackage_size);
    if (!grid_plan.ready()) {
        return failed(lifecycle_,
                      grid_plan.blockers[0].c_str());
    }
    const FilamentOriginMarkerPlan origin_plan =
        build_filament_origin_marker_plan(
            kCubeMaterialPackage_size);
    if (!origin_plan.ready()) {
        return failed(lifecycle_,
                      origin_plan.blockers[0].c_str());
    }
    const FilamentDistanceRingsPlan rings_plan =
        build_filament_distance_rings_plan(
            kCubeMaterialPackage_size);
    if (!rings_plan.ready()) {
        return failed(lifecycle_,
                      rings_plan.blockers[0].c_str());
    }
    const FilamentCardinalPillarsPlan pillars_plan =
        build_filament_cardinal_pillars_plan(
            kCubeMaterialPackage_size);
    if (!pillars_plan.ready()) {
        return failed(lifecycle_,
                      pillars_plan.blockers[0].c_str());
    }
    const FilamentCompassLettersPlan letters_plan =
        build_filament_compass_letters_plan(
            kCubeMaterialPackage_size);
    if (!letters_plan.ready()) {
        return failed(lifecycle_,
                      letters_plan.blockers[0].c_str());
    }
    const FilamentCornerPostsPlan posts_plan =
        build_filament_corner_posts_plan(
            kCubeMaterialPackage_size);
    if (!posts_plan.ready()) {
        return failed(lifecycle_,
                      posts_plan.blockers[0].c_str());
    }
    const FilamentEdgeRailsPlan rails_plan =
        build_filament_edge_rails_plan(
            kCubeMaterialPackage_size);
    if (!rails_plan.ready()) {
        return failed(lifecycle_,
                      rails_plan.blockers[0].c_str());
    }
    const FilamentFloorStripsPlan strips_plan =
        build_filament_floor_strips_plan(
            kCubeMaterialPackage_size);
    if (!strips_plan.ready()) {
        return failed(lifecycle_,
                      strips_plan.blockers[0].c_str());
    }
    const FilamentCornerCapsPlan caps_plan =
        build_filament_corner_caps_plan(
            kCubeMaterialPackage_size);
    if (!caps_plan.ready()) {
        return failed(lifecycle_,
                      caps_plan.blockers[0].c_str());
    }
    const FilamentTeleportRangeRingPlan
        range_ring_plan =
            build_filament_teleport_range_ring_plan(
                kCubeMaterialPackage_size);
    if (!range_ring_plan.ready()) {
        return failed(
            lifecycle_,
            range_ring_plan.blockers[0].c_str());
    }
    const FilamentDistanceLabelsPlan labels_plan =
        build_filament_distance_labels_plan(
            kCubeMaterialPackage_size);
    if (!labels_plan.ready()) {
        return failed(lifecycle_,
                      labels_plan.blockers[0].c_str());
    }
    const FilamentHeightRulerPlan ruler_plan =
        build_filament_height_ruler_plan(
            kCubeMaterialPackage_size);
    if (!ruler_plan.ready()) {
        return failed(lifecycle_,
                      ruler_plan.blockers[0].c_str());
    }
    const FilamentHeightLabelsPlan height_labels_plan =
        build_filament_height_labels_plan(
            kCubeMaterialPackage_size);
    if (!height_labels_plan.ready()) {
        return failed(
            lifecycle_,
            height_labels_plan.blockers[0].c_str());
    }
    const FilamentControllerPlan grip_plan =
        build_filament_controller_plan(
            kCubeMaterialPackage_size);
    if (!grip_plan.ready()) {
        return failed(lifecycle_,
                      grip_plan.blockers[0].c_str());
    }
    const FilamentTeleportMarkerPlan marker_plan =
        build_filament_teleport_marker_plan(
            kCubeMaterialPackage_size);
    if (!marker_plan.ready()) {
        return failed(lifecycle_,
                      marker_plan.blockers[0].c_str());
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
    cube_in_scene_ = true;

    // M19.35 aim rays, in plan order: unit-box buffers,
    // then per hand an instance of the cube's material
    // (hand colour), entity + identity transform, and
    // renderable. Entities stay OUT of the scene until
    // update_aim_rays first shows that hand — no aim,
    // no ray.
    ray_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(
                static_cast<uint32_t>(kFilamentRayVertexCount))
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
    ray_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            ray_plan.vertices.data(),
            sizeof(ray_plan.vertices)));
    ray_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(
                static_cast<uint32_t>(kFilamentRayIndexCount))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    ray_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            ray_plan.indices.data(),
            sizeof(ray_plan.indices)));
    for (int hand = 0; hand < 2; ++hand) {
        ray_instances_[hand] =
            cube_material_->createInstance();
        ray_instances_[hand]->setParameter(
            "uColor",
            filament::math::float4(
                static_cast<float>(ray_plan.u_colors[hand][0]),
                static_cast<float>(ray_plan.u_colors[hand][1]),
                static_cast<float>(ray_plan.u_colors[hand][2]),
                static_cast<float>(
                    ray_plan.u_colors[hand][3])));
        ray_entities_[hand] =
            utils::EntityManager::get().create();
        filament_engine->getTransformManager().create(
            ray_entities_[hand],
            filament::TransformManager::Instance{},
            filament::math::mat4());
        filament::RenderableManager::Builder(1)
            .boundingBox(
                {{static_cast<float>(
                      ray_plan.bounding_center[0]),
                  static_cast<float>(
                      ray_plan.bounding_center[1]),
                  static_cast<float>(
                      ray_plan.bounding_center[2])},
                 {static_cast<float>(
                      ray_plan.bounding_half_extent[0]),
                  static_cast<float>(
                      ray_plan.bounding_half_extent[1]),
                  static_cast<float>(
                      ray_plan.bounding_half_extent[2])}})
            .material(0, ray_instances_[hand])
            .geometry(0,
                      filament::RenderableManager::
                          PrimitiveType::TRIANGLES,
                      ray_vertices_, ray_indices_)
            .castShadows(false)
            .receiveShadows(false)
            .build(*filament_engine, ray_entities_[hand]);
        ray_in_scene_[hand] = false;
    }

    // M19.36 panel, in plan order: quad buffers, an
    // instance of the cube's material (idle colour),
    // entity + translation-only transform, renderable,
    // and straight into the scene — the panel is
    // always visible; only its colour state moves
    // (update_panel).
    panel_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                kFilamentPanelVertexCount))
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
    panel_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            panel_plan.vertices.data(),
            sizeof(panel_plan.vertices)));
    panel_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                kFilamentPanelIndexCount))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    panel_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            panel_plan.indices.data(),
            sizeof(panel_plan.indices)));
    panel_instance_ = cube_material_->createInstance();
    panel_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(panel_plan.u_colors[0][0]),
            static_cast<float>(panel_plan.u_colors[0][1]),
            static_cast<float>(panel_plan.u_colors[0][2]),
            static_cast<float>(panel_plan.u_colors[0][3])));
    panel_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        panel_entity_,
        filament::TransformManager::Instance{},
        to_mat4(panel_plan.world_matrix));
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  panel_plan.bounding_center[0]),
              static_cast<float>(
                  panel_plan.bounding_center[1]),
              static_cast<float>(
                  panel_plan.bounding_center[2])},
             {static_cast<float>(
                  panel_plan.bounding_half_extent[0]),
              static_cast<float>(
                  panel_plan.bounding_half_extent[1]),
              static_cast<float>(
                  panel_plan.bounding_half_extent[2])}})
        .material(0, panel_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  panel_vertices_, panel_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, panel_entity_);
    scene_->addEntity(panel_entity_);

    // M19.37 buttons on the panel front: shared quad
    // buffers, per button an instance (on-hue), entity
    // + translation transform, renderable, in scene.
    button_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                kFilamentPanelVertexCount))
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
    button_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            panel_plan.button_vertices.data(),
            sizeof(panel_plan.button_vertices)));
    button_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                kFilamentPanelIndexCount))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    button_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            panel_plan.button_indices.data(),
            sizeof(panel_plan.button_indices)));
    for (size_t button = 0;
         button < kFilamentPanelButtonCount; ++button) {
        button_instances_[button] =
            cube_material_->createInstance();
        const double* hue =
            kFilamentPanelButtonOnColors[button];
        button_instances_[button]->setParameter(
            "uColor",
            filament::math::float4(
                static_cast<float>(hue[0]),
                static_cast<float>(hue[1]),
                static_cast<float>(hue[2]),
                static_cast<float>(hue[3])));
        button_entities_[button] =
            utils::EntityManager::get().create();
        filament_engine->getTransformManager().create(
            button_entities_[button],
            filament::TransformManager::Instance{},
            to_mat4(panel_plan
                        .button_world_matrices[button]));
        filament::RenderableManager::Builder(1)
            .boundingBox(
                {{0.0f, 0.0f, 0.0f},
                 {static_cast<float>(
                      panel_plan
                          .button_bounding_half_extent[0]),
                  static_cast<float>(
                      panel_plan
                          .button_bounding_half_extent[1]),
                  static_cast<float>(
                      panel_plan
                          .button_bounding_half_extent[2])}})
            .material(0, button_instances_[button])
            .geometry(0,
                      filament::RenderableManager::
                          PrimitiveType::TRIANGLES,
                      button_vertices_, button_indices_)
            .castShadows(false)
            .receiveShadows(false)
            .build(*filament_engine,
                   button_entities_[button]);
        scene_->addEntity(button_entities_[button]);
    }

    // M19.38 panel text: merged glyph quads
    // (SPIN/RAYS/CUBE labels + LINKPOINT title) from
    // the plan, shared cube material with white
    // uColor (vertex shade carries dark/white), own
    // buffers/instance/entity, in scene. Static —
    // update_panel never touches it.
    text_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                panel_plan.text_vertices.size()))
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
    text_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            panel_plan.text_vertices.data(),
            panel_plan.text_vertices.size() *
                sizeof(FilamentCubeVertex)));
    text_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                panel_plan.text_indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    text_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            panel_plan.text_indices.data(),
            panel_plan.text_indices.size() *
                sizeof(uint32_t)));
    text_instance_ = cube_material_->createInstance();
    text_instance_->setParameter(
        "uColor", filament::math::float4(1.0f, 1.0f, 1.0f,
                                         1.0f));
    text_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        text_entity_, filament::TransformManager::Instance{},
        to_mat4(panel_plan.text_world_matrix));
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{0.0f, 0.0f, 0.0f},
             {static_cast<float>(
                  panel_plan.text_bounding_half_extent[0]),
              static_cast<float>(
                  panel_plan.text_bounding_half_extent[1]),
              static_cast<float>(
                  panel_plan
                      .text_bounding_half_extent[2])}})
        .material(0, text_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  text_vertices_, text_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, text_entity_);
    scene_->addEntity(text_entity_);

    // M19.40 ground grid, in plan order: merged line
    // quads, an instance of the cube's material
    // (white; vertex colours carry slate/red/blue),
    // entity + identity transform (quads already sit
    // at world height), renderable, in scene. Static
    // — no per-frame update touches it. Created
    // before the origin marker, grips, and teleport
    // marker so the marker stays last-created /
    // first-torn-down.
    grid_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                grid_plan.vertices.size()))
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
    grid_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            grid_plan.vertices.data(),
            grid_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    grid_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                grid_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    grid_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            grid_plan.indices.data(),
            grid_plan.indices.size() * sizeof(uint32_t)));
    grid_instance_ = cube_material_->createInstance();
    grid_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(grid_plan.u_color[0]),
            static_cast<float>(grid_plan.u_color[1]),
            static_cast<float>(grid_plan.u_color[2]),
            static_cast<float>(grid_plan.u_color[3])));
    grid_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        grid_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  grid_plan.bounding_center[0]),
              static_cast<float>(
                  grid_plan.bounding_center[1]),
              static_cast<float>(
                  grid_plan.bounding_center[2])},
             {static_cast<float>(
                  grid_plan.bounding_half_extent[0]),
              static_cast<float>(
                  grid_plan.bounding_half_extent[1]),
              static_cast<float>(
                  grid_plan.bounding_half_extent[2])}})
        .material(0, grid_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  grid_vertices_, grid_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, grid_entity_);
    scene_->addEntity(grid_entity_);

    // M19.43 origin / north marker, in plan order:
    // shaft quad + head triangle, an instance of the
    // cube's material (white; vertex colours carry
    // yellow/orange), entity + identity transform
    // (arrow already sits at world height),
    // renderable, in scene. Static — no per-frame
    // update touches it. Created after the grid and
    // before the grips so the teleport marker stays
    // last-created / first-torn-down.
    origin_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                origin_plan.vertices.size()))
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
    origin_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            origin_plan.vertices.data(),
            origin_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    origin_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                origin_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    origin_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            origin_plan.indices.data(),
            origin_plan.indices.size() * sizeof(uint32_t)));
    origin_instance_ = cube_material_->createInstance();
    origin_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(origin_plan.u_color[0]),
            static_cast<float>(origin_plan.u_color[1]),
            static_cast<float>(origin_plan.u_color[2]),
            static_cast<float>(origin_plan.u_color[3])));
    origin_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        origin_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  origin_plan.bounding_center[0]),
              static_cast<float>(
                  origin_plan.bounding_center[1]),
              static_cast<float>(
                  origin_plan.bounding_center[2])},
             {static_cast<float>(
                  origin_plan.bounding_half_extent[0]),
              static_cast<float>(
                  origin_plan.bounding_half_extent[1]),
              static_cast<float>(
                  origin_plan.bounding_half_extent[2])}})
        .material(0, origin_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  origin_vertices_, origin_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, origin_entity_);
    scene_->addEntity(origin_entity_);

    // M19.44 distance rings, in plan order: annulus
    // strips at 2/4/6/8 m, an instance of the cube's
    // material (white; vertex colours carry the muted
    // blue-grey), entity + identity transform (rings
    // already sit at world height), renderable, in
    // scene. Static — no per-frame update touches
    // them. Created after the origin marker and
    // before the grips so the teleport marker stays
    // last-created / first-torn-down.
    rings_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                rings_plan.vertices.size()))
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
    rings_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            rings_plan.vertices.data(),
            rings_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    rings_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                rings_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    rings_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            rings_plan.indices.data(),
            rings_plan.indices.size() * sizeof(uint32_t)));
    rings_instance_ = cube_material_->createInstance();
    rings_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(rings_plan.u_color[0]),
            static_cast<float>(rings_plan.u_color[1]),
            static_cast<float>(rings_plan.u_color[2]),
            static_cast<float>(rings_plan.u_color[3])));
    rings_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        rings_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  rings_plan.bounding_center[0]),
              static_cast<float>(
                  rings_plan.bounding_center[1]),
              static_cast<float>(
                  rings_plan.bounding_center[2])},
             {static_cast<float>(
                  rings_plan.bounding_half_extent[0]),
              static_cast<float>(
                  rings_plan.bounding_half_extent[1]),
              static_cast<float>(
                  rings_plan.bounding_half_extent[2])}})
        .material(0, rings_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  rings_vertices_, rings_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, rings_entity_);
    scene_->addEntity(rings_entity_);

    // M19.45 cardinal pillars, in plan order: four
    // boxes at the grid-edge cardinal points, an
    // instance of the cube's material (white; vertex
    // colours carry the north/east/south/west hues),
    // entity + identity transform (pillars already
    // sit at world positions), renderable, in
    // scene. Static — no per-frame update touches
    // them. Created after the distance rings and
    // before the grips so the teleport marker stays
    // last-created / first-torn-down.
    pillars_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                pillars_plan.vertices.size()))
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
    pillars_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            pillars_plan.vertices.data(),
            pillars_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    pillars_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                pillars_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    pillars_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            pillars_plan.indices.data(),
            pillars_plan.indices.size() * sizeof(uint32_t)));
    pillars_instance_ =
        cube_material_->createInstance();
    pillars_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(pillars_plan.u_color[0]),
            static_cast<float>(pillars_plan.u_color[1]),
            static_cast<float>(pillars_plan.u_color[2]),
            static_cast<float>(pillars_plan.u_color[3])));
    pillars_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        pillars_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  pillars_plan.bounding_center[0]),
              static_cast<float>(
                  pillars_plan.bounding_center[1]),
              static_cast<float>(
                  pillars_plan.bounding_center[2])},
             {static_cast<float>(
                  pillars_plan.bounding_half_extent[0]),
              static_cast<float>(
                  pillars_plan.bounding_half_extent[1]),
              static_cast<float>(
                  pillars_plan.bounding_half_extent[2])}})
        .material(0, pillars_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  pillars_vertices_, pillars_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, pillars_entity_);
    scene_->addEntity(pillars_entity_);

    // M19.46 compass letters, in plan order: glyph
    // quads above the cardinal pillars, an instance
    // of the cube's material (white; vertex colours
    // carry each pillar's hue), entity + identity
    // transform (letters already sit at world
    // positions), renderable, in scene. Static — no
    // per-frame update touches them. Created after
    // the cardinal pillars and before the grips so
    // the teleport marker stays last-created /
    // first-torn-down.
    letters_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                letters_plan.vertices.size()))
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
    letters_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            letters_plan.vertices.data(),
            letters_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    letters_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                letters_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    letters_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            letters_plan.indices.data(),
            letters_plan.indices.size() * sizeof(uint32_t)));
    letters_instance_ =
        cube_material_->createInstance();
    letters_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(letters_plan.u_color[0]),
            static_cast<float>(letters_plan.u_color[1]),
            static_cast<float>(letters_plan.u_color[2]),
            static_cast<float>(letters_plan.u_color[3])));
    letters_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        letters_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  letters_plan.bounding_center[0]),
              static_cast<float>(
                  letters_plan.bounding_center[1]),
              static_cast<float>(
                  letters_plan.bounding_center[2])},
             {static_cast<float>(
                  letters_plan.bounding_half_extent[0]),
              static_cast<float>(
                  letters_plan.bounding_half_extent[1]),
              static_cast<float>(
                  letters_plan.bounding_half_extent[2])}})
        .material(0, letters_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  letters_vertices_, letters_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, letters_entity_);
    scene_->addEntity(letters_entity_);

    // M19.47 corner posts, in plan order: pale
    // slate boxes at the grid corners, an instance
    // of the cube's material (white; vertex colours
    // carry the slate), entity + identity transform
    // (posts already sit at world positions),
    // renderable, in scene. Static — no per-frame
    // update touches them. Created after the
    // compass letters and before the grips so the
    // teleport marker stays last-created /
    // first-torn-down.
    posts_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                posts_plan.vertices.size()))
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
    posts_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            posts_plan.vertices.data(),
            posts_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    posts_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                posts_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    posts_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            posts_plan.indices.data(),
            posts_plan.indices.size() * sizeof(uint32_t)));
    posts_instance_ =
        cube_material_->createInstance();
    posts_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(posts_plan.u_color[0]),
            static_cast<float>(posts_plan.u_color[1]),
            static_cast<float>(posts_plan.u_color[2]),
            static_cast<float>(posts_plan.u_color[3])));
    posts_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        posts_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  posts_plan.bounding_center[0]),
              static_cast<float>(
                  posts_plan.bounding_center[1]),
              static_cast<float>(
                  posts_plan.bounding_center[2])},
             {static_cast<float>(
                  posts_plan.bounding_half_extent[0]),
              static_cast<float>(
                  posts_plan.bounding_half_extent[1]),
              static_cast<float>(
                  posts_plan.bounding_half_extent[2])}})
        .material(0, posts_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  posts_vertices_, posts_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, posts_entity_);
    scene_->addEntity(posts_entity_);

    // M19.48 edge rails, in plan order: pale slate
    // boxes along the grid perimeter edges, an
    // instance of the cube's material (white; vertex
    // colours carry the slate), entity + identity
    // transform (rails already sit at world
    // positions), renderable, in scene. Static — no
    // per-frame update touches them. Created after
    // the corner posts and before the grips so the
    // teleport marker stays last-created /
    // first-torn-down.
    rails_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                rails_plan.vertices.size()))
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
    rails_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            rails_plan.vertices.data(),
            rails_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    rails_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                rails_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    rails_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            rails_plan.indices.data(),
            rails_plan.indices.size() * sizeof(uint32_t)));
    rails_instance_ =
        cube_material_->createInstance();
    rails_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(rails_plan.u_color[0]),
            static_cast<float>(rails_plan.u_color[1]),
            static_cast<float>(rails_plan.u_color[2]),
            static_cast<float>(rails_plan.u_color[3])));
    rails_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        rails_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  rails_plan.bounding_center[0]),
              static_cast<float>(
                  rails_plan.bounding_center[1]),
              static_cast<float>(
                  rails_plan.bounding_center[2])},
             {static_cast<float>(
                  rails_plan.bounding_half_extent[0]),
              static_cast<float>(
                  rails_plan.bounding_half_extent[1]),
              static_cast<float>(
                  rails_plan.bounding_half_extent[2])}})
        .material(0, rails_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  rails_vertices_, rails_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, rails_entity_);
    scene_->addEntity(rails_entity_);

    // M19.49 floor strips, in plan order: amber
    // flat quads along the grid perimeter edges,
    // an instance of the cube's material (white;
    // vertex colours carry the amber), entity +
    // identity transform (strips already sit at
    // world positions), renderable, in scene.
    // Static — no per-frame update touches them.
    // Created after the edge rails and before the
    // grips so the teleport marker stays
    // last-created / first-torn-down.
    strips_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                strips_plan.vertices.size()))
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
    strips_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            strips_plan.vertices.data(),
            strips_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    strips_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                strips_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    strips_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            strips_plan.indices.data(),
            strips_plan.indices.size() * sizeof(uint32_t)));
    strips_instance_ =
        cube_material_->createInstance();
    strips_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(strips_plan.u_color[0]),
            static_cast<float>(strips_plan.u_color[1]),
            static_cast<float>(strips_plan.u_color[2]),
            static_cast<float>(strips_plan.u_color[3])));
    strips_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        strips_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  strips_plan.bounding_center[0]),
              static_cast<float>(
                  strips_plan.bounding_center[1]),
              static_cast<float>(
                  strips_plan.bounding_center[2])},
             {static_cast<float>(
                  strips_plan.bounding_half_extent[0]),
              static_cast<float>(
                  strips_plan.bounding_half_extent[1]),
              static_cast<float>(
                  strips_plan.bounding_half_extent[2])}})
        .material(0, strips_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  strips_vertices_, strips_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, strips_entity_);
    scene_->addEntity(strips_entity_);

    // M19.50 corner caps, in plan order: amber
    // boxes atop the corner posts, an instance
    // of the cube's material (white; vertex
    // colours carry the amber), entity +
    // identity transform (caps already sit at
    // world positions), renderable, in scene.
    // Static — no per-frame update touches them.
    // Created after the floor strips and before
    // the grips so the teleport marker stays
    // last-created / first-torn-down.
    caps_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                caps_plan.vertices.size()))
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
    caps_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            caps_plan.vertices.data(),
            caps_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    caps_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                caps_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    caps_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            caps_plan.indices.data(),
            caps_plan.indices.size() * sizeof(uint32_t)));
    caps_instance_ =
        cube_material_->createInstance();
    caps_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(caps_plan.u_color[0]),
            static_cast<float>(caps_plan.u_color[1]),
            static_cast<float>(caps_plan.u_color[2]),
            static_cast<float>(caps_plan.u_color[3])));
    caps_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        caps_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  caps_plan.bounding_center[0]),
              static_cast<float>(
                  caps_plan.bounding_center[1]),
              static_cast<float>(
                  caps_plan.bounding_center[2])},
             {static_cast<float>(
                  caps_plan.bounding_half_extent[0]),
              static_cast<float>(
                  caps_plan.bounding_half_extent[1]),
              static_cast<float>(
                  caps_plan.bounding_half_extent[2])}})
        .material(0, caps_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  caps_vertices_, caps_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, caps_entity_);
    scene_->addEntity(caps_entity_);

    // M19.51 teleport range ring, in plan order:
    // dashed muted-red ring at the 10 m teleport
    // maximum, an instance of the cube's material
    // (white; vertex colours carry the red),
    // entity + identity transform (the ring
    // already sits at world height), renderable,
    // in scene. Static — no per-frame update
    // touches it. Created after the corner caps
    // and before the grips so the teleport marker
    // stays last-created / first-torn-down.
    range_ring_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                range_ring_plan.vertices.size()))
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
    range_ring_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            range_ring_plan.vertices.data(),
            range_ring_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    range_ring_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                range_ring_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    range_ring_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            range_ring_plan.indices.data(),
            range_ring_plan.indices.size() * sizeof(uint32_t)));
    range_ring_instance_ =
        cube_material_->createInstance();
    range_ring_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(range_ring_plan.u_color[0]),
            static_cast<float>(range_ring_plan.u_color[1]),
            static_cast<float>(range_ring_plan.u_color[2]),
            static_cast<float>(range_ring_plan.u_color[3])));
    range_ring_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        range_ring_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  range_ring_plan.bounding_center[0]),
              static_cast<float>(
                  range_ring_plan.bounding_center[1]),
              static_cast<float>(
                  range_ring_plan.bounding_center[2])},
             {static_cast<float>(
                  range_ring_plan.bounding_half_extent[0]),
              static_cast<float>(
                  range_ring_plan.bounding_half_extent[1]),
              static_cast<float>(
                  range_ring_plan.bounding_half_extent[2])}})
        .material(0, range_ring_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  range_ring_vertices_, range_ring_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, range_ring_entity_);
    scene_->addEntity(range_ring_entity_);

    // M19.52 distance labels, in plan order: flat
    // pale blue-grey numerals 2/4/6/8/10 just
    // inside their rings on the north side, an
    // instance of the cube's material (white;
    // vertex colours carry the pale blue-grey),
    // entity + identity transform (the labels
    // already sit at world positions), renderable,
    // in scene. Static — no per-frame update
    // touches them. Created after the teleport
    // range ring and before the grips so the
    // teleport marker stays last-created /
    // first-torn-down.
    distance_labels_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                labels_plan.vertices.size()))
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
    distance_labels_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            labels_plan.vertices.data(),
            labels_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    distance_labels_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                labels_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    distance_labels_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            labels_plan.indices.data(),
            labels_plan.indices.size() * sizeof(uint32_t)));
    distance_labels_instance_ =
        cube_material_->createInstance();
    distance_labels_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(labels_plan.u_color[0]),
            static_cast<float>(labels_plan.u_color[1]),
            static_cast<float>(labels_plan.u_color[2]),
            static_cast<float>(labels_plan.u_color[3])));
    distance_labels_entity_ =
        utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        distance_labels_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  labels_plan.bounding_center[0]),
              static_cast<float>(
                  labels_plan.bounding_center[1]),
              static_cast<float>(
                  labels_plan.bounding_center[2])},
             {static_cast<float>(
                  labels_plan.bounding_half_extent[0]),
              static_cast<float>(
                  labels_plan.bounding_half_extent[1]),
              static_cast<float>(
                  labels_plan.bounding_half_extent[2])}})
        .material(0, distance_labels_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  distance_labels_vertices_,
                  distance_labels_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine,
               distance_labels_entity_);
    scene_->addEntity(distance_labels_entity_);

    // M19.53 height ruler, in plan order: banded
    // box pole east of the cube mirroring the
    // panel, an instance of the cube's material
    // (white; vertex colours carry the bands),
    // entity + identity transform (the pole already
    // sits at its world position), renderable, in
    // scene. Static — no per-frame update touches
    // it. Created after the distance labels and
    // before the grips so the teleport marker
    // stays last-created / first-torn-down.
    height_ruler_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                ruler_plan.vertices.size()))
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
    height_ruler_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            ruler_plan.vertices.data(),
            ruler_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    height_ruler_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                ruler_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    height_ruler_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            ruler_plan.indices.data(),
            ruler_plan.indices.size() * sizeof(uint32_t)));
    height_ruler_instance_ =
        cube_material_->createInstance();
    height_ruler_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(ruler_plan.u_color[0]),
            static_cast<float>(ruler_plan.u_color[1]),
            static_cast<float>(ruler_plan.u_color[2]),
            static_cast<float>(ruler_plan.u_color[3])));
    height_ruler_entity_ =
        utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        height_ruler_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  ruler_plan.bounding_center[0]),
              static_cast<float>(
                  ruler_plan.bounding_center[1]),
              static_cast<float>(
                  ruler_plan.bounding_center[2])},
             {static_cast<float>(
                  ruler_plan.bounding_half_extent[0]),
              static_cast<float>(
                  ruler_plan.bounding_half_extent[1]),
              static_cast<float>(
                  ruler_plan.bounding_half_extent[2])}})
        .material(0, height_ruler_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  height_ruler_vertices_,
                  height_ruler_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine,
               height_ruler_entity_);
    scene_->addEntity(height_ruler_entity_);

    // M19.54 height labels, in plan order: flat
    // vertical numerals east of the ruler pole
    // facing the origin, an instance of the cube's
    // material (white; vertex colours carry the
    // glyphs), entity + identity transform (the
    // labels already sit at their world positions),
    // renderable, in scene. Static — no per-frame
    // update touches them. Created after the
    // height ruler and before the grips so the
    // teleport marker stays last-created /
    // first-torn-down.
    height_labels_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                height_labels_plan.vertices.size()))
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
    height_labels_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            height_labels_plan.vertices.data(),
            height_labels_plan.vertices.size() *
                sizeof(FilamentCubeVertex)));
    height_labels_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                height_labels_plan.indices.size()))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    height_labels_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            height_labels_plan.indices.data(),
            height_labels_plan.indices.size() * sizeof(uint32_t)));
    height_labels_instance_ =
        cube_material_->createInstance();
    height_labels_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(height_labels_plan.u_color[0]),
            static_cast<float>(height_labels_plan.u_color[1]),
            static_cast<float>(height_labels_plan.u_color[2]),
            static_cast<float>(height_labels_plan.u_color[3])));
    height_labels_entity_ =
        utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        height_labels_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  height_labels_plan.bounding_center[0]),
              static_cast<float>(
                  height_labels_plan.bounding_center[1]),
              static_cast<float>(
                  height_labels_plan.bounding_center[2])},
             {static_cast<float>(
                  height_labels_plan.bounding_half_extent[0]),
              static_cast<float>(
                  height_labels_plan.bounding_half_extent[1]),
              static_cast<float>(
                  height_labels_plan.bounding_half_extent[2])}})
        .material(0, height_labels_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  height_labels_vertices_,
                  height_labels_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine,
               height_labels_entity_);
    scene_->addEntity(height_labels_entity_);

    // M19.41 controller grips, in plan order: shared
    // unit-box buffers, an instance of the cube's
    // material per hand (darker shade of the ray
    // colour), entity + identity transform,
    // renderable. The entities stay OUT of the scene
    // until update_controller_grips first shows that
    // hand — no aim, no grip. Created after the grid,
    // origin marker, distance rings, cardinal
    // pillars, compass letters, corner posts,
    // edge rails, floor strips, corner caps,
    // teleport range ring, distance labels, height
    // ruler, and height labels, before the teleport
    // marker so the
    // marker stays last-created / first-torn-down.
    grip_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                kFilamentControllerVertexCount))
            .bufferCount(1)
            .attribute(filament::VertexAttribute::POSITION,
                       0,
                       filament::VertexBuffer::
                           AttributeType::FLOAT3,
                       0, static_cast<uint8_t>(
                              kFilamentCubeVertexStride))
            .attribute(filament::VertexAttribute::COLOR, 0,
                       filament::VertexBuffer::
                           AttributeType::FLOAT4,
                       12, static_cast<uint8_t>(
                               kFilamentCubeVertexStride))
            .build(*filament_engine);
    grip_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            grip_plan.vertices.data(),
            sizeof(grip_plan.vertices)));
    grip_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                kFilamentControllerIndexCount))
            .bufferType(
                filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    grip_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            grip_plan.indices.data(),
            sizeof(grip_plan.indices)));
    for (int hand = 0; hand < 2; ++hand) {
        grip_instances_[hand] =
            cube_material_->createInstance();
        grip_instances_[hand]->setParameter(
            "uColor",
            filament::math::float4(
                static_cast<float>(
                    grip_plan.u_colors[hand][0]),
                static_cast<float>(
                    grip_plan.u_colors[hand][1]),
                static_cast<float>(
                    grip_plan.u_colors[hand][2]),
                static_cast<float>(
                    grip_plan.u_colors[hand][3])));
        grip_entities_[hand] =
            utils::EntityManager::get().create();
        filament_engine->getTransformManager().create(
            grip_entities_[hand],
            filament::TransformManager::Instance{},
            filament::math::mat4());
        filament::RenderableManager::Builder(1)
            .boundingBox(
                {{static_cast<float>(
                      grip_plan.bounding_center[0]),
                  static_cast<float>(
                      grip_plan.bounding_center[1]),
                  static_cast<float>(
                      grip_plan.bounding_center[2])},
                 {static_cast<float>(
                      grip_plan
                          .bounding_half_extent[0]),
                  static_cast<float>(
                      grip_plan
                          .bounding_half_extent[1]),
                  static_cast<float>(
                      grip_plan
                          .bounding_half_extent[2])}})
            .material(0, grip_instances_[hand])
            .geometry(0,
                      filament::RenderableManager::
                          PrimitiveType::TRIANGLES,
                      grip_vertices_, grip_indices_)
            .castShadows(false)
            .receiveShadows(false)
            .build(*filament_engine,
                   grip_entities_[hand]);
        grip_in_scene_[hand] = false;
    }

    // M19.39 teleport landing marker, in plan order:
    // ring buffers, an instance of the cube's material
    // (green), entity + identity transform, renderable.
    // The entity stays OUT of the scene until
    // update_teleport_marker first shows it — not
    // armed, no ring.
    marker_vertices_ =
        filament::VertexBuffer::Builder()
            .vertexCount(static_cast<uint32_t>(
                kFilamentTeleportMarkerVertexCount))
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
    marker_vertices_->setBufferAt(
        *filament_engine, 0,
        filament::VertexBuffer::BufferDescriptor(
            marker_plan.vertices.data(),
            sizeof(marker_plan.vertices)));
    marker_indices_ =
        filament::IndexBuffer::Builder()
            .indexCount(static_cast<uint32_t>(
                kFilamentTeleportMarkerIndexCount))
            .bufferType(filament::IndexBuffer::IndexType::UINT)
            .build(*filament_engine);
    marker_indices_->setBuffer(
        *filament_engine,
        filament::IndexBuffer::BufferDescriptor(
            marker_plan.indices.data(),
            sizeof(marker_plan.indices)));
    marker_instance_ = cube_material_->createInstance();
    marker_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(marker_plan.u_color[0]),
            static_cast<float>(marker_plan.u_color[1]),
            static_cast<float>(marker_plan.u_color[2]),
            static_cast<float>(marker_plan.u_color[3])));
    marker_entity_ = utils::EntityManager::get().create();
    filament_engine->getTransformManager().create(
        marker_entity_,
        filament::TransformManager::Instance{},
        filament::math::mat4());
    filament::RenderableManager::Builder(1)
        .boundingBox(
            {{static_cast<float>(
                  marker_plan.bounding_center[0]),
              static_cast<float>(
                  marker_plan.bounding_center[1]),
              static_cast<float>(
                  marker_plan.bounding_center[2])},
             {static_cast<float>(
                  marker_plan.bounding_half_extent[0]),
              static_cast<float>(
                  marker_plan.bounding_half_extent[1]),
              static_cast<float>(
                  marker_plan.bounding_half_extent[2])}})
        .material(0, marker_instance_)
        .geometry(0,
                  filament::RenderableManager::
                      PrimitiveType::TRIANGLES,
                  marker_vertices_, marker_indices_)
        .castShadows(false)
        .receiveShadows(false)
        .build(*filament_engine, marker_entity_);
    marker_in_scene_ = false;
    return begun;
}

FilamentSceneDecision XrFilamentScene::update_aim_rays(
    XrFilamentEngine& engine,
    const FilamentRayFramePlan& rays) {
    if (!live() || scene_ == nullptr ||
        engine.engine() == nullptr || !aim_rays_created()) {
        return failed(lifecycle_,
                      "aim rays cannot update: scene is "
                      "not live with rays created");
    }
    if (lifecycle_.state() ==
        FilamentSceneState::kRenderingEye) {
        return failed(lifecycle_,
                      "aim rays cannot update mid-eye; "
                      "feed them before the eyes render");
    }
    auto& transforms =
        engine.engine()->getTransformManager();
    for (int hand = 0; hand < 2; ++hand) {
        const FilamentRayHandPlan& ray = rays.hands[hand];
        if (ray.visible) {
            transforms.setTransform(
                transforms.getInstance(ray_entities_[hand]),
                to_mat4(ray.world_matrix));
            if (!ray_in_scene_[hand]) {
                scene_->addEntity(ray_entities_[hand]);
                ray_in_scene_[hand] = true;
            }
        } else if (ray_in_scene_[hand]) {
            scene_->remove(ray_entities_[hand]);
            ray_in_scene_[hand] = false;
        }
    }
    FilamentSceneDecision decision;
    decision.state = lifecycle_.state();
    decision.generation = lifecycle_.generation();
    decision.frames_completed =
        lifecycle_.frames_completed();
    return decision;
}

FilamentSceneDecision
XrFilamentScene::update_controller_grips(
    XrFilamentEngine& engine,
    const FilamentControllerFramePlan& grips) {
    if (!live() || scene_ == nullptr ||
        engine.engine() == nullptr ||
        !controller_grips_created()) {
        return failed(lifecycle_,
                      "controller grips cannot update: "
                      "scene is not live with grips "
                      "created");
    }
    if (lifecycle_.state() ==
        FilamentSceneState::kRenderingEye) {
        return failed(lifecycle_,
                      "controller grips cannot update "
                      "mid-eye; feed them before the "
                      "eyes render");
    }
    auto& transforms =
        engine.engine()->getTransformManager();
    for (int hand = 0; hand < 2; ++hand) {
        const FilamentControllerHandPlan& grip =
            grips.hands[hand];
        if (grip.visible) {
            transforms.setTransform(
                transforms.getInstance(
                    grip_entities_[hand]),
                to_mat4(grip.world_matrix));
            if (!grip_in_scene_[hand]) {
                scene_->addEntity(grip_entities_[hand]);
                grip_in_scene_[hand] = true;
            }
        } else if (grip_in_scene_[hand]) {
            scene_->remove(grip_entities_[hand]);
            grip_in_scene_[hand] = false;
        }
    }
    FilamentSceneDecision decision;
    decision.state = lifecycle_.state();
    decision.generation = lifecycle_.generation();
    decision.frames_completed =
        lifecycle_.frames_completed();
    return decision;
}

FilamentSceneDecision XrFilamentScene::update_panel(
    const FilamentPanelFrameOutcome& outcome) {
    if (!live() || scene_ == nullptr ||
        panel_instance_ == nullptr || !panel_created()) {
        return failed(lifecycle_,
                      "panel cannot update: scene is "
                      "not live with the panel created");
    }
    if (lifecycle_.state() ==
        FilamentSceneState::kRenderingEye) {
        return failed(lifecycle_,
                      "panel cannot update mid-eye; "
                      "feed it before the eyes render");
    }
    const double* color =
        filament_panel_state_color(outcome.state);
    panel_instance_->setParameter(
        "uColor",
        filament::math::float4(
            static_cast<float>(color[0]),
            static_cast<float>(color[1]),
            static_cast<float>(color[2]),
            static_cast<float>(color[3])));
    // M19.37: button colours + spin/cube toggles.
    for (size_t button = 0;
         button < kFilamentPanelButtonCount; ++button) {
        const double* button_color =
            outcome.button_colors[button];
        button_instances_[button]->setParameter(
            "uColor",
            filament::math::float4(
                static_cast<float>(button_color[0]),
                static_cast<float>(button_color[1]),
                static_cast<float>(button_color[2]),
                static_cast<float>(button_color[3])));
    }
    cube_spin_enabled_ = outcome.toggles[static_cast<
        size_t>(FilamentPanelButton::kCubeSpin)];
    if (cube_spin_enabled_) ++cube_spin_frame_;
    const bool cube_visible = outcome.toggles[static_cast<
        size_t>(FilamentPanelButton::kCubeVisible)];
    if (cube_visible && !cube_in_scene_ && cube_entity_) {
        scene_->addEntity(cube_entity_);
        cube_in_scene_ = true;
    } else if (!cube_visible && cube_in_scene_ &&
               cube_entity_) {
        scene_->remove(cube_entity_);
        cube_in_scene_ = false;
    }
    FilamentSceneDecision decision;
    decision.state = lifecycle_.state();
    decision.generation = lifecycle_.generation();
    decision.frames_completed =
        lifecycle_.frames_completed();
    return decision;
}

FilamentSceneDecision
XrFilamentScene::update_teleport_marker(
    XrFilamentEngine& engine,
    const FilamentTeleportMarkerFramePlan& marker) {
    if (!live() || scene_ == nullptr ||
        engine.engine() == nullptr ||
        !teleport_marker_created()) {
        return failed(lifecycle_,
                      "teleport marker cannot update: "
                      "scene is not live with the marker "
                      "created");
    }
    if (lifecycle_.state() ==
        FilamentSceneState::kRenderingEye) {
        return failed(lifecycle_,
                      "teleport marker cannot update "
                      "mid-eye; feed it before the eyes "
                      "render");
    }
    if (marker.visible) {
        auto& transforms =
            engine.engine()->getTransformManager();
        transforms.setTransform(
            transforms.getInstance(marker_entity_),
            to_mat4(marker.world_matrix));
        if (!marker_in_scene_) {
            scene_->addEntity(marker_entity_);
            marker_in_scene_ = true;
        }
    } else if (marker_in_scene_) {
        scene_->remove(marker_entity_);
        marker_in_scene_ = false;
    }
    FilamentSceneDecision decision;
    decision.state = lifecycle_.state();
    decision.generation = lifecycle_.generation();
    decision.frames_completed =
        lifecycle_.frames_completed();
    return decision;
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

    // M19.27 cube spin, M19.37 panel toggle: the spin
    // frame advances in update_panel only while spin
    // is on, so both eyes agree and off freezes the
    // angle instead of jumping on resume.
    if (cube_entity_) {
        double world[16];
        if (filament_cube_world_matrix(
                scene_config_, cube_spin_frame_, world)) {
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
        // Teleport marker first (created last; removal
        // only when in scene), then controller grips,
        // then height labels, then height ruler,
        // then distance labels,
        // then teleport range
        // ring, then corner
        // caps, then floor strips, then
        // edge rails, then
        // corner posts, then
        // compass letters,
        // then cardinal
        // pillars, then distance rings,
        // then origin marker,
        // then ground grid, then panel text, then
        // buttons, then panel —
        // instances borrow the cube material, so they
        // die before it.
        if (scene_ != nullptr && marker_in_scene_) {
            scene_->remove(marker_entity_);
            marker_in_scene_ = false;
        }
        if (marker_entity_) {
            filament_engine->getRenderableManager()
                .destroy(marker_entity_);
            filament_engine->getTransformManager()
                .destroy(marker_entity_);
            utils::EntityManager::get().destroy(
                marker_entity_);
            marker_entity_ = utils::Entity{};
        }
        filament_engine->destroy(marker_instance_);
        marker_instance_ = nullptr;
        filament_engine->destroy(marker_indices_);
        marker_indices_ = nullptr;
        filament_engine->destroy(marker_vertices_);
        marker_vertices_ = nullptr;
        // Controller grips next (their plan teardown
        // order, right hand then left, buffers last);
        // removal only when in scene.
        for (int hand = 1; hand >= 0; --hand) {
            if (scene_ != nullptr &&
                grip_in_scene_[hand]) {
                scene_->remove(grip_entities_[hand]);
                grip_in_scene_[hand] = false;
            }
            if (grip_entities_[hand]) {
                filament_engine->getRenderableManager()
                    .destroy(grip_entities_[hand]);
                filament_engine->getTransformManager()
                    .destroy(grip_entities_[hand]);
                utils::EntityManager::get().destroy(
                    grip_entities_[hand]);
                grip_entities_[hand] = utils::Entity{};
            }
            filament_engine->destroy(
                grip_instances_[hand]);
            grip_instances_[hand] = nullptr;
        }
        filament_engine->destroy(grip_indices_);
        grip_indices_ = nullptr;
        filament_engine->destroy(grip_vertices_);
        grip_vertices_ = nullptr;
        if (scene_ != nullptr &&
            height_labels_entity_) {
            scene_->remove(height_labels_entity_);
        }
        if (height_labels_entity_) {
            filament_engine->getRenderableManager()
                .destroy(height_labels_entity_);
            filament_engine->getTransformManager()
                .destroy(height_labels_entity_);
            utils::EntityManager::get().destroy(
                height_labels_entity_);
            height_labels_entity_ = utils::Entity{};
        }
        filament_engine->destroy(
            height_labels_instance_);
        height_labels_instance_ = nullptr;
        filament_engine->destroy(
            height_labels_indices_);
        height_labels_indices_ = nullptr;
        filament_engine->destroy(
            height_labels_vertices_);
        height_labels_vertices_ = nullptr;
        if (scene_ != nullptr &&
            height_ruler_entity_) {
            scene_->remove(height_ruler_entity_);
        }
        if (height_ruler_entity_) {
            filament_engine->getRenderableManager()
                .destroy(height_ruler_entity_);
            filament_engine->getTransformManager()
                .destroy(height_ruler_entity_);
            utils::EntityManager::get().destroy(
                height_ruler_entity_);
            height_ruler_entity_ = utils::Entity{};
        }
        filament_engine->destroy(
            height_ruler_instance_);
        height_ruler_instance_ = nullptr;
        filament_engine->destroy(
            height_ruler_indices_);
        height_ruler_indices_ = nullptr;
        filament_engine->destroy(
            height_ruler_vertices_);
        height_ruler_vertices_ = nullptr;
        if (scene_ != nullptr &&
            distance_labels_entity_) {
            scene_->remove(distance_labels_entity_);
        }
        if (distance_labels_entity_) {
            filament_engine->getRenderableManager()
                .destroy(distance_labels_entity_);
            filament_engine->getTransformManager()
                .destroy(distance_labels_entity_);
            utils::EntityManager::get().destroy(
                distance_labels_entity_);
            distance_labels_entity_ = utils::Entity{};
        }
        filament_engine->destroy(
            distance_labels_instance_);
        distance_labels_instance_ = nullptr;
        filament_engine->destroy(
            distance_labels_indices_);
        distance_labels_indices_ = nullptr;
        filament_engine->destroy(
            distance_labels_vertices_);
        distance_labels_vertices_ = nullptr;
        if (scene_ != nullptr && range_ring_entity_) {
            scene_->remove(range_ring_entity_);
        }
        if (range_ring_entity_) {
            filament_engine->getRenderableManager()
                .destroy(range_ring_entity_);
            filament_engine->getTransformManager()
                .destroy(range_ring_entity_);
            utils::EntityManager::get().destroy(
                range_ring_entity_);
            range_ring_entity_ = utils::Entity{};
        }
        filament_engine->destroy(range_ring_instance_);
        range_ring_instance_ = nullptr;
        filament_engine->destroy(range_ring_indices_);
        range_ring_indices_ = nullptr;
        filament_engine->destroy(range_ring_vertices_);
        range_ring_vertices_ = nullptr;
        if (scene_ != nullptr && caps_entity_) {
            scene_->remove(caps_entity_);
        }
        if (caps_entity_) {
            filament_engine->getRenderableManager()
                .destroy(caps_entity_);
            filament_engine->getTransformManager()
                .destroy(caps_entity_);
            utils::EntityManager::get().destroy(
                caps_entity_);
            caps_entity_ = utils::Entity{};
        }
        filament_engine->destroy(caps_instance_);
        caps_instance_ = nullptr;
        filament_engine->destroy(caps_indices_);
        caps_indices_ = nullptr;
        filament_engine->destroy(caps_vertices_);
        caps_vertices_ = nullptr;
        if (scene_ != nullptr && strips_entity_) {
            scene_->remove(strips_entity_);
        }
        if (strips_entity_) {
            filament_engine->getRenderableManager()
                .destroy(strips_entity_);
            filament_engine->getTransformManager()
                .destroy(strips_entity_);
            utils::EntityManager::get().destroy(
                strips_entity_);
            strips_entity_ = utils::Entity{};
        }
        filament_engine->destroy(strips_instance_);
        strips_instance_ = nullptr;
        filament_engine->destroy(strips_indices_);
        strips_indices_ = nullptr;
        filament_engine->destroy(strips_vertices_);
        strips_vertices_ = nullptr;
        if (scene_ != nullptr && rails_entity_) {
            scene_->remove(rails_entity_);
        }
        if (rails_entity_) {
            filament_engine->getRenderableManager()
                .destroy(rails_entity_);
            filament_engine->getTransformManager()
                .destroy(rails_entity_);
            utils::EntityManager::get().destroy(
                rails_entity_);
            rails_entity_ = utils::Entity{};
        }
        filament_engine->destroy(rails_instance_);
        rails_instance_ = nullptr;
        filament_engine->destroy(rails_indices_);
        rails_indices_ = nullptr;
        filament_engine->destroy(rails_vertices_);
        rails_vertices_ = nullptr;
        if (scene_ != nullptr && posts_entity_) {
            scene_->remove(posts_entity_);
        }
        if (posts_entity_) {
            filament_engine->getRenderableManager()
                .destroy(posts_entity_);
            filament_engine->getTransformManager()
                .destroy(posts_entity_);
            utils::EntityManager::get().destroy(
                posts_entity_);
            posts_entity_ = utils::Entity{};
        }
        filament_engine->destroy(posts_instance_);
        posts_instance_ = nullptr;
        filament_engine->destroy(posts_indices_);
        posts_indices_ = nullptr;
        filament_engine->destroy(posts_vertices_);
        posts_vertices_ = nullptr;
        if (scene_ != nullptr && letters_entity_) {
            scene_->remove(letters_entity_);
        }
        if (letters_entity_) {
            filament_engine->getRenderableManager()
                .destroy(letters_entity_);
            filament_engine->getTransformManager()
                .destroy(letters_entity_);
            utils::EntityManager::get().destroy(
                letters_entity_);
            letters_entity_ = utils::Entity{};
        }
        filament_engine->destroy(letters_instance_);
        letters_instance_ = nullptr;
        filament_engine->destroy(letters_indices_);
        letters_indices_ = nullptr;
        filament_engine->destroy(letters_vertices_);
        letters_vertices_ = nullptr;
        if (scene_ != nullptr && pillars_entity_) {
            scene_->remove(pillars_entity_);
        }
        if (pillars_entity_) {
            filament_engine->getRenderableManager()
                .destroy(pillars_entity_);
            filament_engine->getTransformManager()
                .destroy(pillars_entity_);
            utils::EntityManager::get().destroy(
                pillars_entity_);
            pillars_entity_ = utils::Entity{};
        }
        filament_engine->destroy(pillars_instance_);
        pillars_instance_ = nullptr;
        filament_engine->destroy(pillars_indices_);
        pillars_indices_ = nullptr;
        filament_engine->destroy(pillars_vertices_);
        pillars_vertices_ = nullptr;
        if (scene_ != nullptr && rings_entity_) {
            scene_->remove(rings_entity_);
        }
        if (rings_entity_) {
            filament_engine->getRenderableManager()
                .destroy(rings_entity_);
            filament_engine->getTransformManager()
                .destroy(rings_entity_);
            utils::EntityManager::get().destroy(
                rings_entity_);
            rings_entity_ = utils::Entity{};
        }
        filament_engine->destroy(rings_instance_);
        rings_instance_ = nullptr;
        filament_engine->destroy(rings_indices_);
        rings_indices_ = nullptr;
        filament_engine->destroy(rings_vertices_);
        rings_vertices_ = nullptr;
        if (scene_ != nullptr && origin_entity_) {
            scene_->remove(origin_entity_);
        }
        if (origin_entity_) {
            filament_engine->getRenderableManager()
                .destroy(origin_entity_);
            filament_engine->getTransformManager()
                .destroy(origin_entity_);
            utils::EntityManager::get().destroy(
                origin_entity_);
            origin_entity_ = utils::Entity{};
        }
        filament_engine->destroy(origin_instance_);
        origin_instance_ = nullptr;
        filament_engine->destroy(origin_indices_);
        origin_indices_ = nullptr;
        filament_engine->destroy(origin_vertices_);
        origin_vertices_ = nullptr;
        if (scene_ != nullptr && grid_entity_) {
            scene_->remove(grid_entity_);
        }
        if (grid_entity_) {
            filament_engine->getRenderableManager()
                .destroy(grid_entity_);
            filament_engine->getTransformManager()
                .destroy(grid_entity_);
            utils::EntityManager::get().destroy(
                grid_entity_);
            grid_entity_ = utils::Entity{};
        }
        filament_engine->destroy(grid_instance_);
        grid_instance_ = nullptr;
        filament_engine->destroy(grid_indices_);
        grid_indices_ = nullptr;
        filament_engine->destroy(grid_vertices_);
        grid_vertices_ = nullptr;
        if (scene_ != nullptr && text_entity_) {
            scene_->remove(text_entity_);
        }
        if (text_entity_) {
            filament_engine->getRenderableManager()
                .destroy(text_entity_);
            filament_engine->getTransformManager()
                .destroy(text_entity_);
            utils::EntityManager::get().destroy(
                text_entity_);
            text_entity_ = utils::Entity{};
        }
        filament_engine->destroy(text_instance_);
        text_instance_ = nullptr;
        filament_engine->destroy(text_indices_);
        text_indices_ = nullptr;
        filament_engine->destroy(text_vertices_);
        text_vertices_ = nullptr;
        for (size_t button = kFilamentPanelButtonCount;
             button-- > 0;) {
            if (scene_ != nullptr &&
                button_entities_[button]) {
                scene_->remove(button_entities_[button]);
            }
            if (button_entities_[button]) {
                filament_engine->getRenderableManager()
                    .destroy(button_entities_[button]);
                filament_engine->getTransformManager()
                    .destroy(button_entities_[button]);
                utils::EntityManager::get().destroy(
                    button_entities_[button]);
                button_entities_[button] = utils::Entity{};
            }
            filament_engine->destroy(
                button_instances_[button]);
            button_instances_[button] = nullptr;
        }
        filament_engine->destroy(button_indices_);
        button_indices_ = nullptr;
        filament_engine->destroy(button_vertices_);
        button_vertices_ = nullptr;
        if (scene_ != nullptr && panel_entity_) {
            scene_->remove(panel_entity_);
        }
        if (panel_entity_) {
            filament_engine->getRenderableManager()
                .destroy(panel_entity_);
            filament_engine->getTransformManager()
                .destroy(panel_entity_);
            utils::EntityManager::get().destroy(
                panel_entity_);
            panel_entity_ = utils::Entity{};
        }
        filament_engine->destroy(panel_instance_);
        panel_instance_ = nullptr;
        filament_engine->destroy(panel_indices_);
        panel_indices_ = nullptr;
        filament_engine->destroy(panel_vertices_);
        panel_vertices_ = nullptr;
        // Aim rays next (their plan teardown order,
        // right hand then left, buffers last) — their
        // instances borrow the cube material, so they
        // die before it; removal only when in scene.
        for (int hand = 1; hand >= 0; --hand) {
            if (scene_ != nullptr && ray_in_scene_[hand]) {
                scene_->remove(ray_entities_[hand]);
                ray_in_scene_[hand] = false;
            }
            if (ray_entities_[hand]) {
                filament_engine->getRenderableManager()
                    .destroy(ray_entities_[hand]);
                filament_engine->getTransformManager()
                    .destroy(ray_entities_[hand]);
                utils::EntityManager::get().destroy(
                    ray_entities_[hand]);
                ray_entities_[hand] = utils::Entity{};
            }
            filament_engine->destroy(ray_instances_[hand]);
            ray_instances_[hand] = nullptr;
        }
        filament_engine->destroy(ray_indices_);
        ray_indices_ = nullptr;
        filament_engine->destroy(ray_vertices_);
        ray_vertices_ = nullptr;
        // Cube next (its plan teardown order), while the
        // Scene it was added to is still alive.
        if (scene_ != nullptr && cube_entity_ &&
            cube_in_scene_) {
            scene_->remove(cube_entity_);
            cube_in_scene_ = false;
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
