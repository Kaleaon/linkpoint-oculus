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
// M19.31: Touch locomotion intent now moves the camera.
// The offset state (FilamentLocomotionState below) lives
// in OpenXR reference space — ground-plane position
// (y = 0 always; the located head pose carries eye
// height) plus a yaw about +y, positive = turned right
// — and composes per eye as offset * located pose, so
// both eyes keep their relative stereo offset and head
// tracking still rides on top. It deliberately does NOT
// reuse the M3 AvatarRig: the rig's SL seam calls +y
// "right" (xr_math.h / xr_rig.h), but the cube leg's
// SL->XR conversion (filament_cube_plan.h, (x,y,z) ->
// (-y,z,-x)) maps SL +y to XR -x (left), and the Touch
// conversion (xr_touch_actions_probe.h) likewise reads
// SL +y as left. Feeding intent through the rig and
// that conversion would invert strafe and snap turn
// visually. Until the seam handedness is reconciled
// (a core/agent-update leg, not this one), the camera
// offset is XR-space and sign-pinned by the harness:
// forward stick moves -z at identity yaw, strafe right
// moves +x, snap +45 turns the gaze right. No grid
// traffic: this moves the local view only, exactly as
// the rig's header already states for its pose.
//
// M19.32: a fired teleport now lands. The firing hand's
// aim ray (located in reference space, converted from
// the SL seam by filament_teleport_aim_from_input) is
// carried into offset world space, intersected with the
// ground plane y = 0, and the offset is set so the
// head's ground projection lands on the target — the
// playspace origin does not, unless the head is over
// it. A ray that never meets the ground, meets it
// behind the controller, or lands past the configured
// max distance is stripped and counted by name, move
// and snap still applying (the M19.31 contract for an
// unusable teleport, now with the reason named).
//
// M19.39: the same resolution previews. While a
// teleport is squeeze-armed but not fired, the armed
// hand's aim (filament_teleport_preview_aim_from_input)
// resolves through the one shared target computation
// apply_intent uses, so the landing marker
// (filament_teleport_marker_plan.h) sits on the exact
// spot a fired teleport would land — preview == fired
// by construction, harness-pinned, and previewing
// mutates no locomotion state. The target is offset
// WORLD space (the carry is already inside the
// resolution); the marker is world-fixed and must not
// be carried a second time.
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
#include "linkpoint_oculus/xr_input.h"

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

// --- M19.31: locomotion offset state ------------------
// Tuning mirrors the rig's where the meaning is shared:
// walk speed at full stick, and a max dt so a stalled
// frame can never jump the camera. default_dt_s is the
// named stand-in when no honest dt exists (first
// converted frame, non-positive or non-finite dt,
// predicted display time not advancing).
struct FilamentLocomotionConfig {
    double walk_speed_mps = 3.0;
    double max_dt_s = 0.25;
    double default_dt_s = 1.0 / 90.0;
    // M19.32: farthest a teleport target may land from
    // the head's current ground projection.
    double max_teleport_distance_m = 10.0;
};

// walk speed in (0, 20], max dt in (0, 1], default dt
// in (0, max_dt_s], max teleport distance in (0, 50].
bool valid_filament_locomotion_config(
    const FilamentLocomotionConfig& cfg);

// M19.32: one fired teleport's aim, in OpenXR
// reference space (pre-offset, as located): the firing
// controller's ray plus the head's ground projection
// (located view midpoint x/z) so the landing puts the
// head over the target. head_present false = assume
// the head is over the reference origin.
struct FilamentTeleportAim {
    double origin[3] = {0.0, 0.0, 0.0};
    double direction[3] = {0.0, 0.0, -1.0};
    double head_ground[2] = {0.0, 0.0};  // x, z
    bool head_present = false;
};

// Builds the aim for a fired intent from the finished
// input frame: the firing hand's SL aim ray converted
// to XR space ((x,y,z) -> (-y,z,-x), the cube/Touch
// conversion), head ground from the located views'
// midpoint. Refuses by name (false, *out untouched) a
// non-fired intent, an unnamed/invalid firing hand, an
// invalid controller pose (aim_ray's contract), or
// views that are not exactly two finite poses.
bool filament_teleport_aim_from_input(
    const InputSession& input,
    const std::vector<ViewMirror>& views,
    FilamentTeleportAim* out, std::string* error = nullptr);

// M19.39: the armed-but-not-fired twin of the above,
// for the landing marker: the armed hand's SL aim ray
// converted the same way, head ground the same
// midpoint. Refuses by name (false, *out untouched) an
// intent that is not armed, one that already fired
// (the marker's job ends at the fire), an unnamed/
// invalid armed hand, an invalid controller pose, or
// views that are not exactly two finite poses. For
// the same hand/pose/views it builds the identical
// aim the fired builder would, so preview and landing
// cannot diverge at the input either.
bool filament_teleport_preview_aim_from_input(
    const InputSession& input,
    const std::vector<ViewMirror>& views,
    FilamentTeleportAim* out, std::string* error = nullptr);

// What one apply call did, named rather than implied.
// `applied` false = refused, state untouched, `error`
// names why. dt_defaulted / dt_clamped name the dt
// actually used. teleport_applied: the fired teleport
// landed on teleport_target (offset world ground
// point). teleport_not_applied: the intent fired but
// the aim was absent/unusable, so it was stripped and
// counted with teleport_blocker naming why — never a
// refusal of the whole intent; move and snap still
// applied.
struct FilamentLocomotionApplyResult {
    bool applied = false;
    bool dt_defaulted = false;
    bool dt_clamped = false;
    bool teleport_applied = false;
    bool teleport_not_applied = false;
    double teleport_target[3] = {0.0, 0.0, 0.0};
    std::string teleport_blocker;
    double dt_used_s = 0.0;
    std::string error;
};

// Accumulated camera offset in OpenXR reference space
// (see the header note for why not AvatarRig). One
// finished LocomotionIntent per converted frame:
//   * smooth move — left stick forward/strafe rotated
//     by the current yaw, * walk speed * dt (dt
//     defaulted/clamped by name, never trusted raw);
//   * snap turn — yaw += intent degrees, normalised to
//     [0, 360), positive = turned right;
//   * teleport fired (M19.32) — with a usable aim, the
//     offset lands the head's ground projection on the
//     ray/ground target (move superseded that frame,
//     snap kept, the rig's order); without one it is
//     stripped + counted by name, move/snap still apply.
// Zero intent leaves the offset exactly identity, and
// composing an identity offset returns the located
// camera plan bit-for-bit.
class FilamentLocomotionState {
public:
    explicit FilamentLocomotionState(
        const FilamentLocomotionConfig& config =
            FilamentLocomotionConfig())
        : config_(config) {}

    // Applies one intent with an explicit dt. A
    // non-finite / non-positive dt defaults by name; a
    // dt past max_dt_s clamps by name. Refuses (state
    // untouched) an invalid config, a non-finite
    // intent, move axes outside [-1, 1], a snap step
    // outside {-1, 0, +1}, or |snap degrees| > 180.
    // `aim` is the fired teleport's aim (M19.32), or
    // nullptr when none could be built; it is read only
    // when the intent fired.
    FilamentLocomotionApplyResult apply_intent(
        const LocomotionIntent& intent, double dt_seconds,
        const FilamentTeleportAim* aim = nullptr);

    // Applies one intent timed by the frame's predicted
    // display time (XrTime nanoseconds): dt is the
    // delta from the previous converted frame. The
    // first frame, a non-advancing time, or a backwards
    // time defaults dt by name (and never moves the
    // stored time backwards); an absurd delta clamps
    // in apply_intent. The stored time advances only
    // when the intent applied.
    FilamentLocomotionApplyResult apply_intent_at(
        const LocomotionIntent& intent,
        int64_t predicted_display_time_ns,
        const FilamentTeleportAim* aim = nullptr);

    // offset * located: position' = R_yaw * position +
    // offset, axes rotated by R_yaw (yaw positive right
    // = rotation about +y by -yaw). Refuses a located
    // plan that is not ready or a null out, leaving
    // *out untouched; `error` (when given) names why.
    bool compose_camera(const FilamentCameraPosePlan& located,
                        FilamentCameraPosePlan* out,
                        std::string* error = nullptr) const;

    // M19.35: carry a reference-space point/direction
    // into offset world space — the same composition
    // compose_camera and the M19.32 teleport carry
    // apply, exposed for content attached to the
    // user's rig (the controller aim rays): point' =
    // R_yaw * point + offset, direction' = R_yaw *
    // direction. False on null in/out (out untouched);
    // finiteness is the caller's named refusal, as
    // with the teleport aim.
    // M19.39: where a teleport with this aim would
    // land if fired against the CURRENT (pre-frame)
    // offset — the shared resolution apply_intent
    // runs, without mutating anything (position, yaw,
    // counters, display time all untouched). True and
    // target_out = the offset-world ground target;
    // false with `blocker` naming why (the fired
    // path's exact blocker strings), target_out
    // untouched. A null aim blocks as the fired path's
    // absent aim does.
    bool preview_teleport_target(
        const FilamentTeleportAim* aim,
        double target_out[3],
        std::string* blocker = nullptr) const;

    bool carry_reference_point(const double in[3],
                               double out[3]) const;
    bool carry_reference_direction(const double in[3],
                                   double out[3]) const;

    void reset();

    const double* position() const { return position_; }
    double yaw_degrees() const { return yaw_degrees_; }
    bool identity() const {
        return position_[0] == 0.0 && position_[1] == 0.0 &&
               position_[2] == 0.0 && yaw_degrees_ == 0.0;
    }
    uint64_t frames_applied() const { return frames_applied_; }
    uint64_t teleport_applied_frames() const {
        return teleport_applied_frames_;
    }
    uint64_t teleport_not_applied_frames() const {
        return teleport_not_applied_frames_;
    }
    const FilamentLocomotionConfig& config() const {
        return config_;
    }
    const std::string& last_error() const { return last_error_; }

private:
    FilamentLocomotionConfig config_;
    double position_[3] = {0.0, 0.0, 0.0};  // y stays 0
    double yaw_degrees_ = 0.0;  // [0, 360), + = right
    uint64_t frames_applied_ = 0;
    uint64_t teleport_applied_frames_ = 0;
    uint64_t teleport_not_applied_frames_ = 0;
    bool have_display_time_ = false;
    int64_t last_display_time_ns_ = 0;
    std::string last_error_;
};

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
    // M19.31: the locomotion offset composed into both
    // eyes' cameras (identity when no intent applied).
    double locomotion_position[3] = {0.0, 0.0, 0.0};
    double locomotion_yaw_degrees = 0.0;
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
// name; fields are filled where they can be. M19.31:
// `locomotion` (identity by default) composes into
// each eye's camera as offset * located pose.
FilamentFramePlan build_filament_frame_plan(
    bool filament_linked, FilamentEngineState engine_state,
    FilamentSceneState scene_state, bool engine_broken,
    const FilamentScenePlan& scene_plan,
    const std::vector<ViewMirror>& views,
    const std::vector<uint32_t>& acquired_indices,
    const std::vector<uint32_t>& images_per_eye,
    bool should_render,
    const FilamentLocomotionState& locomotion =
        FilamentLocomotionState());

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
