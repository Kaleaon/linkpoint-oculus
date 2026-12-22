// filament_scene.h — M19.24: the Filament-facing scene
// wrapper. Compiled only when LINKPOINT_OCULUS_HAVE_FILAMENT
// is defined; without it this header is empty and the
// scene plan reports its blockers by name.
//
// Signatures verified against the pinned Filament 1.81
// headers (filament/{Engine,Renderer,Scene,View,Camera,
// Skybox,Viewport}.h, utils/EntityManager.h):
//   engine->createRenderer()/createScene()/createView()
//   engine->createCamera(utils::Entity)
//   Skybox::Builder().color(math::float4).build(*engine)
//   scene->setSkybox(skybox); skybox->setColor(float4)
//   view->setScene/setCamera/setViewport(Viewport)
//   view->setPostProcessingEnabled(bool)
//   view->setBlendMode(View::BlendMode::OPAQUE)
//   camera->setProjection(Camera::Projection::PERSPECTIVE,
//       left, right, bottom, top, near, far)
//   renderer->setClearOptions(Renderer::ClearOptions)
//   renderer->beginFrame(swapChain) -> bool
//   renderer->render(view); renderer->endFrame()
//   engine->destroy(ptr) per object;
//   engine->destroyCameraComponent(entity)
// M19.27 cube (filament_cube_plan.h): Material::Builder
//   .package(embedded matc output).build, createInstance,
//   VertexBuffer/IndexBuffer builders + setBufferAt/
//   setBuffer, RenderableManager::Builder(1).boundingBox/
//   .material/.geometry/.castShadows/.receiveShadows,
//   TransformManager create/setTransform, scene->
//   addEntity/remove — all verified vs the 1.81 headers.
//
// All decisions (may we create, render this eye now, may
// we destroy) come from the pure FilamentScenePlan /
// FilamentSceneLifecycle (filament_scene_plan.h,
// harness-tested without Filament); this class only
// translates a ready plan into the creation calls and
// the per-eye begin/render/end sequence. The Engine and
// its eye swapchains are borrowed from XrFilamentEngine
// and must outlive this scene (destroy the scene first,
// per the plan's teardown order). M19.25: render_eye
// takes the frame coordinator's per-eye plan and puts
// the located head pose (Camera::setModelMatrix) and
// this frame's FOV frustum on the camera before
// beginFrame. M19.35: create also creates the two
// controller aim rays (filament_ray_plan.h — shared
// cube material, own instance per hand, created out of
// the scene); update_aim_rays feeds each frame's ray
// plan in before the eyes render, adding/removing each
// hand's entity as its aim appears/disappears and
// setting its transform from the plan matrix. M19.39:
// create also creates the teleport landing marker
// (filament_teleport_marker_plan.h — shared cube
// material, own green instance, created last out of
// the scene); update_teleport_marker feeds each
// frame's marker plan in the same way, so the ring
// joins/leaves the scene with the armed preview.
// M19.40: create also creates the ground grid
// (filament_ground_grid_plan.h — shared cube
// material, white instance, vertex-coloured lines,
// in the scene from creation, static); it is created
// before the grips/marker so the marker stays
// last-created / first-torn-down, and the grid dies
// after both. M19.41: create also creates the
// controller
// grip proxies (filament_controller_plan.h — shared
// cube material, own darker instance per hand,
// created out of the scene after the grid and before
// the marker, torn down right after the marker and
// before the grid); update_controller_grips feeds
// each frame's grip plan in beside the aim rays.
// M19.43: create also creates the origin / north
// marker (filament_origin_marker_plan.h — shared
// cube material, white instance, vertex-coloured
// ground arrow pointing -z, in the scene from
// creation, static); it is created after the grid
// and before the grips so the marker (teleport
// ring) stays last-created / first-torn-down, and
// the arrow dies after the grips, before the grid.
// M19.44: create also creates the distance rings
// (filament_distance_rings_plan.h — shared cube
// material, white instance, vertex-coloured annulus
// strips at 2/4/6/8 m, in the scene from creation,
// static); created after the origin marker and
// before the grips so the teleport marker stays
// last-created / first-torn-down, torn down after
// the grips, before the origin marker.
// M19.45: create also creates the cardinal pillars
// (filament_cardinal_pillars_plan.h — shared cube
// material, white instance, vertex-coloured boxes
// at the grid-edge cardinal points, in the scene
// from creation, static); created after the
// distance rings and before the grips so the
// teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the distance rings.
// M19.46: create also creates the compass letters
// (filament_compass_letters_plan.h — shared cube
// material, white instance, vertex-coloured glyph
// quads above the cardinal pillars, in the scene
// from creation, static); created after the
// cardinal pillars and before the grips so the
// teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the cardinal pillars.
// M19.47: create also creates the corner posts
// (filament_corner_posts_plan.h — shared cube
// material, white instance, pale slate boxes at
// the grid corners, in the scene from creation,
// static); created after the compass letters and
// before the grips so the teleport marker stays
// last-created / first-torn-down, torn down after
// the grips, before the compass letters.
// M19.48: create also creates the edge rails
// (filament_edge_rails_plan.h — shared cube
// material, white instance, pale slate boxes
// along the grid perimeter edges, in the scene
// from creation, static); created after the
// corner posts and before the grips so the
// teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the corner posts.
// M19.49: create also creates the floor strips
// (filament_floor_strips_plan.h — shared cube
// material, white instance, amber flat quads
// along the grid perimeter edges, in the scene
// from creation, static); created after the
// edge rails and before the grips so the
// teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the edge rails.
// M19.50: create also creates the corner caps
// (filament_corner_caps_plan.h — shared cube
// material, white instance, amber boxes atop
// the corner posts, in the scene from creation,
// static); created after the floor strips and
// before the grips so the teleport marker stays
// last-created / first-torn-down, torn down
// after the grips, before the floor strips.
// M19.51: create also creates the teleport
// max-range ring
// (filament_teleport_range_ring_plan.h — shared
// cube material, white instance, dashed muted-red
// ring at the 10 m teleport maximum, in the scene
// from creation, static); created after the
// corner caps and before the grips so the
// teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the corner caps.
// M19.52: create also creates the distance
// labels (filament_distance_labels_plan.h —
// shared cube material, white instance, flat
// pale blue-grey numerals 2/4/6/8/10 just inside
// their rings on the north side, in the scene
// from creation, static); created after the
// teleport range ring and before the grips so
// the teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the range ring.
// M19.53: create also creates the eye-height ruler
// pole (filament_height_ruler_plan.h — shared cube
// material, white instance, banded box pole east
// of the cube mirroring the panel, in the scene
// from creation, static); created after the
// distance labels and before the grips so the
// teleport marker stays last-created /
// first-torn-down, torn down after the grips,
// before the distance labels.
// M19.54: create also creates the height labels
// (filament_height_labels_plan.h — shared cube
// material, white instance, flat vertical
// numerals 1/2 east of the ruler pole facing the
// origin, in the scene from creation, static);
// created after the height ruler and before the
// grips so the teleport marker stays
// last-created / first-torn-down, torn down
// after the grips, before the height ruler.
// Scene
// creation/rendering has not been exercised:
// no Filament-linked build with a runtime has run yet.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand.
#pragma once

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <array>

#include <filament/Box.h>
#include <filament/Camera.h>
#include <filament/IndexBuffer.h>
#include <filament/Material.h>
#include <filament/MaterialInstance.h>
#include <filament/RenderableManager.h>
#include <filament/TransformManager.h>
#include <filament/VertexBuffer.h>
#include <filament/Renderer.h>
#include <filament/Scene.h>
#include <filament/Skybox.h>
#include <filament/View.h>
#include <utils/Entity.h>

#include "linkpoint_oculus/filament_controller_plan.h"
#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_engine.h"
#include "linkpoint_oculus/filament_frame_plan.h"
#include "linkpoint_oculus/filament_ground_grid_plan.h"
#include "linkpoint_oculus/filament_cardinal_pillars_plan.h"
#include "linkpoint_oculus/filament_compass_letters_plan.h"
#include "linkpoint_oculus/filament_corner_posts_plan.h"
#include "linkpoint_oculus/filament_edge_rails_plan.h"
#include "linkpoint_oculus/filament_floor_strips_plan.h"
#include "linkpoint_oculus/filament_corner_caps_plan.h"
#include "linkpoint_oculus/filament_teleport_range_ring_plan.h"
#include "linkpoint_oculus/filament_distance_labels_plan.h"
#include "linkpoint_oculus/filament_height_ruler_plan.h"
#include "linkpoint_oculus/filament_height_labels_plan.h"
#include "linkpoint_oculus/filament_distance_rings_plan.h"
#include "linkpoint_oculus/filament_origin_marker_plan.h"
#include "linkpoint_oculus/filament_panel_plan.h"
#include "linkpoint_oculus/filament_ray_plan.h"
#include "linkpoint_oculus/filament_scene_plan.h"
#include "linkpoint_oculus/filament_teleport_marker_plan.h"

namespace lpoculus {

class XrFilamentScene {
public:
    XrFilamentScene() = default;
    XrFilamentScene(const XrFilamentScene&) = delete;
    XrFilamentScene& operator=(const XrFilamentScene&) =
        delete;
    // No Engine is borrowed at destruction time, so the
    // destructor cannot tear down; explicit destroy()
    // before the Engine dies is the contract. A scene
    // still live here is a caller bug.
    ~XrFilamentScene() = default;

    // Create Renderer/Scene/Skybox, per-eye View+Camera,
    // and configure them from a ready plan. Any refusal
    // leaves no scene objects behind.
    // Also creates the M19.27 spike cube from the same
    // SceneConfig the plan was built with, the M19.35
    // aim rays (out of scene until shown), the
    // M19.36 panel (in scene, idle colour), the
    // M19.40 ground grid (in scene, static), the
    // M19.43 origin marker (in scene, static), the
    // M19.44 distance rings (in scene, static), the
    // M19.45 cardinal pillars (in scene, static),
    // the M19.46 compass letters (in scene, static),
    // the M19.47 corner posts (in scene, static),
    // the M19.48 edge rails (in scene, static),
    // the M19.49 floor strips (in scene, static),
    // the M19.50 corner caps (in scene, static),
    // the M19.51 teleport range ring (in scene,
    // static), the M19.52 distance labels (in
    // scene, static), the M19.53 height ruler (in
    // scene, static), the M19.54 height labels (in
    // scene, static),
    // the M19.41 controller grips (out of scene
    // until shown), and the M19.39 teleport marker
    // (out of scene until an armed preview
    // resolves); a
    // cube/ray/panel/grid/origin/rings/pillars/letters/posts/rails/strips/caps/range-ring/labels/ruler/height-labels/grip/
    // marker-plan
    // refusal
    // fails creation by name (no half scene).
    FilamentSceneDecision create(XrFilamentEngine& engine,
                                 const FilamentScenePlan& plan,
                                 const SceneConfig& scene_config);

    // M19.35: apply this frame's aim-ray plan before
    // the eyes render (between frames, never mid-eye):
    // a shown hand's entity joins the scene (first
    // shown frame) with its transform set from the
    // plan matrix; a hidden hand's entity leaves the
    // scene, so no stale ray survives a lost aim.
    // Refuses by name when the scene is not live.
    FilamentSceneDecision update_aim_rays(
        XrFilamentEngine& engine,
        const FilamentRayFramePlan& rays);

    // M19.41: apply this frame's controller-grip
    // plan before the eyes render (between frames,
    // never mid-eye): a shown hand's entity joins
    // the scene (first shown frame) with its
    // transform set from the plan matrix; a hidden
    // hand's entity leaves the scene, so no stale
    // grip survives a lost aim. Refuses by name when
    // the scene is not live with grips created.
    FilamentSceneDecision update_controller_grips(
        XrFilamentEngine& engine,
        const FilamentControllerFramePlan& grips);

    // M19.36/37: apply the panel outcome before the
    // eyes render (between frames, never mid-eye):
    // panel + button uColors, cube spin toggle
    // (spin frame advances only while on, so the
    // cube freezes at its angle), cube visibility
    // toggle (entity leaves/joins the scene). The
    // aim-rays toggle is the frame leg's (it owns
    // the ray plan). Refuses by name when the scene
    // is not live with panel + buttons created.
    FilamentSceneDecision update_panel(
        const FilamentPanelFrameOutcome& outcome);

    // M19.39: apply this frame's teleport-marker plan
    // before the eyes render (between frames, never
    // mid-eye): a shown marker's entity joins the
    // scene (first shown frame) with its transform set
    // from the plan matrix; a hidden marker's entity
    // leaves, so no stale ring survives the fire, the
    // disarm, or a lost aim. Refuses by name when the
    // scene is not live.
    FilamentSceneDecision update_teleport_marker(
        XrFilamentEngine& engine,
        const FilamentTeleportMarkerFramePlan& marker);

    // Render one eye into its Filament swapchain from
    // the frame coordinator's plan: camera pose +
    // frustum from this frame's located view, skybox/
    // clear recoloured to the eye's spike colour,
    // beginFrame -> render -> endFrame. A beginFrame
    // refusal (frame pacing) skips the eye by name via
    // the lifecycle and reports it in the decision.
    // The shell must have set the registry's
    // shell-acquired index for this eye first (M19.21);
    // present bookkeeping stays the shell's.
    FilamentSceneDecision render_eye(
        XrFilamentEngine& engine,
        const FilamentEyeFramePlan& eye_plan);

    // Between eyes only: abandon a half-done frame (the
    // other eye could not start), so destroy is legal
    // again. Lifecycle decision, forwarded.
    FilamentSceneDecision abort_frame() {
        return lifecycle_.abort_frame();
    }

    // Destroy Views, Cameras, Skybox, Scene, Renderer —
    // before the eye swapchains/Engine. Refuses (changing
    // nothing) mid-frame or between eyes.
    FilamentSceneDecision destroy(XrFilamentEngine& engine);

    FilamentSceneState state() const {
        return lifecycle_.state();
    }
    bool cube_created() const { return cube_entity_.getId() != 0; }
    bool aim_rays_created() const {
        return ray_entities_[0].getId() != 0 &&
               ray_entities_[1].getId() != 0;
    }
    bool aim_ray_in_scene(int hand) const {
        return hand >= 0 && hand < 2 && ray_in_scene_[hand];
    }
    bool panel_created() const {
        return panel_entity_.getId() != 0 &&
               button_entities_[0].getId() != 0 &&
               button_entities_[1].getId() != 0 &&
               button_entities_[2].getId() != 0 &&
               text_entity_.getId() != 0;
    }
    bool teleport_marker_created() const {
        return marker_entity_.getId() != 0;
    }
    bool teleport_marker_in_scene() const {
        return marker_in_scene_;
    }
    bool ground_grid_created() const {
        return grid_entity_.getId() != 0;
    }
    bool origin_marker_created() const {
        return origin_entity_.getId() != 0;
    }
    bool distance_rings_created() const {
        return rings_entity_.getId() != 0;
    }
    bool cardinal_pillars_created() const {
        return pillars_entity_.getId() != 0;
    }
    bool compass_letters_created() const {
        return letters_entity_.getId() != 0;
    }
    bool corner_posts_created() const {
        return posts_entity_.getId() != 0;
    }
    bool edge_rails_created() const {
        return rails_entity_.getId() != 0;
    }
    bool floor_strips_created() const {
        return strips_entity_.getId() != 0;
    }
    bool corner_caps_created() const {
        return caps_entity_.getId() != 0;
    }
    bool teleport_range_ring_created() const {
        return range_ring_entity_.getId() != 0;
    }
    bool distance_labels_created() const {
        return distance_labels_entity_.getId() != 0;
    }
    bool height_ruler_created() const {
        return height_ruler_entity_.getId() != 0;
    }
    bool height_labels_created() const {
        return height_labels_entity_.getId() != 0;
    }
    bool controller_grips_created() const {
        return grip_entities_[0].getId() != 0 &&
               grip_entities_[1].getId() != 0;
    }
    bool controller_grip_in_scene(int hand) const {
        return hand >= 0 && hand < 2 &&
               grip_in_scene_[hand];
    }
    bool cube_in_scene() const { return cube_in_scene_; }
    bool cube_spin_enabled() const {
        return cube_spin_enabled_;
    }
    bool live() const {
        return lifecycle_.state() !=
               FilamentSceneState::kIdle;
    }

private:
    void rollback_create(filament::Engine* engine);

    filament::Material* cube_material_ = nullptr;
    filament::MaterialInstance* cube_instance_ = nullptr;
    filament::VertexBuffer* cube_vertices_ = nullptr;
    filament::IndexBuffer* cube_indices_ = nullptr;
    utils::Entity cube_entity_{};
    // M19.35 aim rays: shared cube material, own
    // instance/entity per hand, own unit-box buffers.
    std::array<filament::MaterialInstance*, 2>
        ray_instances_{{nullptr, nullptr}};
    filament::VertexBuffer* ray_vertices_ = nullptr;
    filament::IndexBuffer* ray_indices_ = nullptr;
    std::array<utils::Entity, 2> ray_entities_{};
    std::array<bool, 2> ray_in_scene_{{false, false}};
    // M19.36 panel: shared cube material, own
    // instance/entity, own quad buffers, in scene
    // from creation.
    filament::MaterialInstance* panel_instance_ = nullptr;
    filament::VertexBuffer* panel_vertices_ = nullptr;
    filament::IndexBuffer* panel_indices_ = nullptr;
    utils::Entity panel_entity_{};
    // M19.37 buttons: shared quad buffers, own
    // instance/entity per button, in scene from
    // creation (die before the panel/material).
    std::array<filament::MaterialInstance*,
               kFilamentPanelButtonCount>
        button_instances_{{nullptr, nullptr, nullptr}};
    filament::VertexBuffer* button_vertices_ = nullptr;
    filament::IndexBuffer* button_indices_ = nullptr;
    std::array<utils::Entity, kFilamentPanelButtonCount>
        button_entities_{};
    // M19.38 panel text (SPIN/RAYS/CUBE + LINKPOINT
    // title, glyph quads): shared cube material, own
    // instance/entity/buffers, in scene from creation
    // (created last, dies first).
    filament::MaterialInstance* text_instance_ = nullptr;
    filament::VertexBuffer* text_vertices_ = nullptr;
    filament::IndexBuffer* text_indices_ = nullptr;
    utils::Entity text_entity_{};
    // M19.40 ground grid: shared cube material, own
    // instance/entity/buffers, in scene from creation
    // (created before the grips/marker, dies after
    // both).
    filament::MaterialInstance* grid_instance_ = nullptr;
    filament::VertexBuffer* grid_vertices_ = nullptr;
    filament::IndexBuffer* grid_indices_ = nullptr;
    utils::Entity grid_entity_{};
    // M19.43 origin / north marker: shared cube
    // material, own instance/entity/buffers, in
    // scene from creation (created after the grid,
    // before the grips; dies after the grips,
    // before the grid).
    filament::MaterialInstance* origin_instance_ =
        nullptr;
    filament::VertexBuffer* origin_vertices_ = nullptr;
    filament::IndexBuffer* origin_indices_ = nullptr;
    utils::Entity origin_entity_{};
    // M19.44 distance rings: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the origin marker,
    // before the grips; dies after the grips, before
    // the origin marker).
    filament::MaterialInstance* rings_instance_ =
        nullptr;
    filament::VertexBuffer* rings_vertices_ = nullptr;
    filament::IndexBuffer* rings_indices_ = nullptr;
    utils::Entity rings_entity_{};
    // M19.45 cardinal pillars: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the distance rings,
    // before the grips; dies after the grips, before
    // the distance rings).
    filament::MaterialInstance* pillars_instance_ =
        nullptr;
    filament::VertexBuffer* pillars_vertices_ = nullptr;
    filament::IndexBuffer* pillars_indices_ = nullptr;
    utils::Entity pillars_entity_{};
    // M19.46 compass letters: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the cardinal pillars,
    // before the grips; dies after the grips, before
    // the cardinal pillars).
    filament::MaterialInstance* letters_instance_ =
        nullptr;
    filament::VertexBuffer* letters_vertices_ = nullptr;
    filament::IndexBuffer* letters_indices_ = nullptr;
    utils::Entity letters_entity_{};
    // M19.47 corner posts: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the compass letters,
    // before the grips; dies after the grips, before
    // the compass letters).
    filament::MaterialInstance* posts_instance_ =
        nullptr;
    filament::VertexBuffer* posts_vertices_ = nullptr;
    filament::IndexBuffer* posts_indices_ = nullptr;
    utils::Entity posts_entity_{};
    // M19.48 edge rails: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the corner posts,
    // before the grips; dies after the grips, before
    // the corner posts).
    filament::MaterialInstance* rails_instance_ =
        nullptr;
    filament::VertexBuffer* rails_vertices_ = nullptr;
    filament::IndexBuffer* rails_indices_ = nullptr;
    utils::Entity rails_entity_{};
    // M19.49 floor strips: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the edge rails,
    // before the grips; dies after the grips, before
    // the edge rails).
    filament::MaterialInstance* strips_instance_ =
        nullptr;
    filament::VertexBuffer* strips_vertices_ = nullptr;
    filament::IndexBuffer* strips_indices_ = nullptr;
    utils::Entity strips_entity_{};
    // M19.50 corner caps: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the floor strips,
    // before the grips; dies after the grips, before
    // the floor strips).
    filament::MaterialInstance* caps_instance_ =
        nullptr;
    filament::VertexBuffer* caps_vertices_ = nullptr;
    filament::IndexBuffer* caps_indices_ = nullptr;
    utils::Entity caps_entity_{};
    // M19.51 teleport range ring: shared cube
    // material, own instance/entity/buffers, in
    // scene from creation (created after the
    // corner caps, before the grips; dies after
    // the grips, before the corner caps).
    filament::MaterialInstance* range_ring_instance_ =
        nullptr;
    filament::VertexBuffer* range_ring_vertices_ =
        nullptr;
    filament::IndexBuffer* range_ring_indices_ =
        nullptr;
    utils::Entity range_ring_entity_{};
    // M19.52 distance labels: shared cube
    // material, own instance/entity/buffers, in
    // scene from creation (created after the
    // teleport range ring, before the grips; dies
    // after the grips, before the range ring).
    filament::MaterialInstance*
        distance_labels_instance_ = nullptr;
    filament::VertexBuffer* distance_labels_vertices_ =
        nullptr;
    filament::IndexBuffer* distance_labels_indices_ =
        nullptr;
    utils::Entity distance_labels_entity_{};
    // M19.53 height ruler: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the distance labels,
    // before the grips; dies after the grips,
    // before the distance labels).
    filament::MaterialInstance*
        height_ruler_instance_ = nullptr;
    filament::VertexBuffer* height_ruler_vertices_ =
        nullptr;
    filament::IndexBuffer* height_ruler_indices_ =
        nullptr;
    utils::Entity height_ruler_entity_{};
    // M19.54 height labels: shared cube material,
    // own instance/entity/buffers, in scene from
    // creation (created after the height ruler,
    // before the grips; dies after the grips,
    // before the height ruler).
    filament::MaterialInstance*
        height_labels_instance_ = nullptr;
    filament::VertexBuffer* height_labels_vertices_ =
        nullptr;
    filament::IndexBuffer* height_labels_indices_ =
        nullptr;
    utils::Entity height_labels_entity_{};
    // M19.41 controller grips: shared cube material,
    // own instance/entity per hand, own unit-box
    // buffers, out of scene until shown (created
    // after the grid, before the marker; dies right
    // after the marker, before the grid).
    std::array<filament::MaterialInstance*, 2>
        grip_instances_{{nullptr, nullptr}};
    filament::VertexBuffer* grip_vertices_ = nullptr;
    filament::IndexBuffer* grip_indices_ = nullptr;
    std::array<utils::Entity, 2> grip_entities_{};
    std::array<bool, 2> grip_in_scene_{{false, false}};
    // M19.39 teleport marker: shared cube material,
    // own instance/entity/buffers, out of scene until
    // shown (created last, dies first).
    filament::MaterialInstance* marker_instance_ =
        nullptr;
    filament::VertexBuffer* marker_vertices_ = nullptr;
    filament::IndexBuffer* marker_indices_ = nullptr;
    utils::Entity marker_entity_{};
    bool marker_in_scene_ = false;
    bool cube_in_scene_ = false;
    bool cube_spin_enabled_ = true;
    uint64_t cube_spin_frame_ = 0;
    SceneConfig scene_config_{};
    filament::Renderer* renderer_ = nullptr;
    filament::Scene* scene_ = nullptr;
    filament::Skybox* skybox_ = nullptr;
    std::array<filament::View*, 2> views_{{nullptr, nullptr}};
    std::array<filament::Camera*, 2> cameras_{
        {nullptr, nullptr}};
    std::array<utils::Entity, 2> camera_entities_{};
    FilamentScenePlan plan_;
    FilamentSceneLifecycle lifecycle_;
};

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
