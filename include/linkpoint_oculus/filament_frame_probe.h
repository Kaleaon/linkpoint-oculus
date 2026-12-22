// filament_frame_probe.h — M19.25: wire the M19.22
// Engine + M19.24 scene into the submitted frame leg,
// with the located head pose on the cameras.
//
// The joined leg, in one session:
//   * Session setup hook (M19.25, xr_frame_probe.h):
//     both swapchains alive, before the READY wait —
//     build the M19.20 seam plan from the live handles
//     and, when Filament is linked and the plan ready,
//     create the Engine + eye swapchains there. Teardown
//     hook destroys scene then Engine on every path,
//     still inside the swapchain observer, before the
//     VkDevice/session die; a still-pending image after
//     the teardown flush leaks by name instead
//     (filament_frame_plan.h teardown decision).
//   * Located-views observer: build the M19.15
//     projection layer (space kept alive for xrEndFrame,
//     as M19.18) and create the scene on the first
//     validated views (its frustum needs located FOV).
//   * Acquired-images observer (before the clear, via
//     the clear leg's external-write window): the pure
//     coordinator (filament_frame_plan.h) sequences
//     set_shell_acquired -> render_eye with head pose,
//     left then right, then flushAndWait (bounded 1 s),
//     consume + wait the finished-drawing semaphores
//     (vkWaitSemaphores, bounded), and verify both
//     presents recorded naming the acquired indices.
//     Only then is the clear suppressed. Any shortfall
//     after the flush falls back to the M19.17 clear in
//     the same write window (it overwrites any partial
//     Filament write) and marks the Engine broken, so
//     later frames clear instead of trusting damaged
//     bookkeeping. A flush that does not complete
//     suppresses the clear too — clearing would race
//     unproven GPU work — and the frame submits zero
//     layers by name. A beginFrame pacing refusal
//     withdraws the shell-acquired index (registry) and
//     falls back without breaking the Engine.
//   * Frame-end provider: the coordinator's submit
//     decision — layer only when the images provably
//     hold Filament content or fallback clear, both
//     released, space alive; space destroyed in cleanup
//     after xrEndFrame either way (M19.18 pattern).
//
// Without Filament linked, every frame takes the clear
// fallback: behaviour is the M19.18/M19.19 submitted
// clear, with the not-linked blocker named. Without a
// runtime or the OpenXR SDK, not attempted, named.
// Engine/scene creation and rendering have not been
// exercised: no Filament-linked build with a runtime
// has run yet. M19.26: Engine creation first creates
// the platform-owned per-eye depth images
// (filament_depth_plan.h) and attaches them to the
// registry bundles, so the bundle Filament reads
// carries depth + depthFormat; a depth failure fails
// Engine creation by name and this leg takes the named
// clear fallback. Depth is destroyed after the Engine
// in teardown, or leaks by name with it. M19.27: scene
// creation also creates the spike cube (embedded matc
// material, flat-shaded vertex colours, SL->XR world
// transform, spin from completed-frame count).
// M19.30: Touch joins this leg's own session — an
// XrTouchSession attaches in the setup hook (pre-READY,
// whether or not Filament is linked / the seam is
// ready, so the clear fallback still syncs input),
// syncs/reads in the located-views observer inside
// each begun frame, and tears down FIRST in the
// teardown hook (its spaces/actions must die before
// the session ends, and tearing it down before the
// Filament leak-by-name early returns means no path
// skips it). So sustained --vr now syncs Touch in the
// session the wearer sees; the standalone Touch probe
// leg remains for probe startup.
// M19.31: each converted frame's locomotion intent is
// applied once to a FilamentLocomotionState (smooth
// move + snap-turn yaw, dt from predicted display
// times) in the located observer — M19.32: a fired
// teleport builds its aim from the firing hand +
// located views and lands on the ground target, an
// unusable aim strips by name — and the acquired
// observer's frame plan composes the offset
// into both eyes' cameras (offset * located pose).
// The cube stays at its spike placement: the camera
// moves around it. Local view only — no grid traffic,
// no agent update (that waits on the core surface).
// M19.35: the located observer also builds each
// hand's aim-ray plan from the converted frame
// (filament_ray_plan.h — SL aim converted to XR,
// carried by the same locomotion offset as the
// camera, so the ray stays attached to the hand);
// the acquired observer feeds it to the scene before
// the eyes render. A frame that does not convert
// hides both rays rather than leaving a stale one.
// Shown/hidden counts cover only frames Filament
// actually rendered (presents verified), so the
// summary never claims a ray was seen on a
// clear-fallback frame. M19.36: the located observer
// also feeds each hand's post-offset ray + trigger
// to the panel interaction (filament_panel_plan.h —
// the M3 UiPointer per hand against the one
// world-fixed panel); the acquired observer sets the
// panel colour state before the eyes render. Hover
// frames per hand and press/click counts cover only
// present-verified rendered frames, same discipline;
// a non-converted frame clears hover via
// update_no_ray(false). M19.39: the located observer
// also builds the teleport landing marker from the
// converted frame against the PRE-frame locomotion
// snapshot (filament_teleport_marker_plan.h — the
// armed preview resolves through the fired path's own
// computation, world-fixed); the acquired observer
// feeds it to the scene beside the rays/panel. A
// non-converted frame hides it. Shown/hidden counts
// cover only present-verified rendered frames, same
// discipline. M19.40: the scene also carries the
// static world-fixed ground grid
// (filament_ground_grid_plan.h) from creation; the
// probe only records that it was created. M19.41:
// the located observer also builds each hand's
// controller grip proxy from the ORIGINAL ray plan
// (filament_controller_plan.h — visible exactly
// when the ray is, centre behind the aim origin);
// the acquired observer feeds it to the scene beside
// the rays. Grips are built before the rays toggle
// hides the scene copy, so toggling rays off hides
// the lasers, not the hands. Shown/hidden counts
// cover only present-verified rendered frames, same
// discipline. M19.43: the scene also carries the
// static world-fixed origin / north marker
// (filament_origin_marker_plan.h) from creation;
// the probe only records that it was created.
// M19.44: same for the static distance rings
// (filament_distance_rings_plan.h). M19.45: same
// for the static cardinal pillars
// (filament_cardinal_pillars_plan.h). M19.46: same
// for the static compass letters
// (filament_compass_letters_plan.h). M19.47: same
// for the static corner posts
// (filament_corner_posts_plan.h). M19.48: same
// for the static edge rails
// (filament_edge_rails_plan.h). M19.49: same
// for the static floor strips
// (filament_floor_strips_plan.h). M19.50: same
// for the static corner caps
// (filament_corner_caps_plan.h). M19.51: same
// for the static teleport range ring
// (filament_teleport_range_ring_plan.h). M19.52:
// same for the static distance labels
// (filament_distance_labels_plan.h). M19.53: same
// for the static height ruler
// (filament_height_ruler_plan.h). M19.54: same
// for the static height labels
// (filament_height_labels_plan.h).
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_frame_plan.h"
#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_layer_submit_probe.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_touch_actions_probe.h"

namespace lpoculus {

// Bounded waits for the Filament completion proof —
// never infinite inside a begun frame.
constexpr uint64_t kFilamentFrameFlushTimeoutNs =
    1000000000;
constexpr uint64_t kFilamentFrameSemaphoreTimeoutNs =
    1000000000;

// Outcome of one Filament frame probe. `attempted`
// means located views reached the layer builder inside
// a begun frame. frames_filament_rendered counts frames
// whose both eyes rendered with presents recorded and
// finished-drawing waited; frames_fallback_cleared
// counts frames the clear wrote instead. The booleans
// describe the whole run; last_content the last frame
// whose decision ran. layer_submitted is the frame
// leg's own count, never intent.
struct FilamentFrameProbe {
    bool attempted = false;
    bool filament_linked = false;
    bool engine_attempted = false;
    bool engine_created = false;
    bool engine_destroyed = false;
    // M19.26: platform depth created with the Engine
    // and the VkFormat the live query chose.
    bool depth_created = false;
    int64_t depth_format = kNoFormat;
    bool scene_attempted = false;
    bool scene_created = false;
    // M19.27: spike cube created with the scene.
    bool cube_created = false;
    bool scene_destroyed = false;
    bool engine_broken = false;
    bool teardown_leaked = false;
    uint32_t frames_target = 1;
    uint32_t frames_filament_rendered = 0;
    uint32_t frames_fallback_cleared = 0;
    uint32_t frames_decision_ready = 0;
    uint32_t layers_submitted = 0;
    bool layer_submitted = false;
    FilamentFrameContent last_content =
        FilamentFrameContent::kNone;
    // M19.30: the joined Touch session's outcome in
    // this leg's session (its frame_probe stays empty —
    // the frame truth is clear_probe's). When the leg
    // never reached setup, touch is not-attempted with
    // this leg's blocker/reason named. The locomotion
    // count mirrors touch's for the summary.
    XrTouchActionsProbe touch;
    uint32_t touch_locomotion_frames = 0;
    // M19.31: locomotion applied to the camera in this
    // leg — converted frames whose intent applied (or
    // refused, named in the summary when nonzero) and
    // the final offset/yaw snapshot. M19.32: fired
    // teleports that landed vs stripped, with the last
    // strip's blocker named.
    uint32_t locomotion_frames_applied = 0;
    uint32_t locomotion_frames_refused = 0;
    // M19.42: thumbstick-click recenters applied in
    // this leg (offset/yaw reset to identity; that
    // frame's move/snap/teleport intent superseded).
    uint32_t locomotion_recenter_frames = 0;
    uint32_t locomotion_teleport_applied_frames = 0;
    uint32_t locomotion_teleport_not_applied_frames = 0;
    std::string locomotion_last_teleport_blocker;
    double locomotion_offset[3] = {0.0, 0.0, 0.0};
    double locomotion_yaw_degrees = 0.0;
    // M19.35: aim rays on frames Filament rendered
    // (presents verified): per-hand shown vs hidden,
    // with the last hidden hand's blocker named. Zero
    // everywhere = no rendered frame ever carried a
    // ray decision; the summary says not shown.
    uint32_t aim_ray_left_shown_frames = 0;
    uint32_t aim_ray_right_shown_frames = 0;
    uint32_t aim_ray_left_hidden_frames = 0;
    uint32_t aim_ray_right_hidden_frames = 0;
    std::string aim_ray_last_blocker;
    // M19.36: panel created with the scene; hover
    // frames per hand + press/click counts on frames
    // Filament rendered (presents verified) only.
    // Zero everywhere = no rendered frame ever hovered
    // or clicked the panel; the summary says not
    // hovered.
    bool panel_created = false;
    uint32_t panel_left_hover_frames = 0;
    uint32_t panel_right_hover_frames = 0;
    uint32_t panel_presses = 0;
    uint32_t panel_clicks = 0;
    // M19.37: per-button clicks (spin/rays/cube) on
    // rendered frames + final toggle truth.
    uint32_t panel_button_clicks[3] = {0, 0, 0};
    bool panel_toggles[3] = {true, true, true};
    // M19.39: teleport marker created with the scene;
    // shown vs hidden on frames Filament rendered
    // (presents verified), with the last armed-but-
    // unshown blocker named. Zero everywhere = no
    // rendered frame ever carried a marker decision;
    // the summary says not shown.
    bool teleport_marker_created = false;
    uint32_t teleport_marker_shown_frames = 0;
    uint32_t teleport_marker_hidden_frames = 0;
    std::string teleport_marker_last_blocker;
    // M19.40: ground grid created with the scene and
    // in it from creation (static, world-fixed; no
    // per-frame decision to count). False = no scene
    // ever created it; the summary says not created.
    bool ground_grid_created = false;
    // M19.43: origin / north marker created with
    // the scene and in it from creation (static,
    // world-fixed; no per-frame decision to count).
    // False = no scene ever created it; the summary
    // says not created.
    bool origin_marker_created = false;
    // M19.44: distance rings created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created them; the summary says not
    // created.
    bool distance_rings_created = false;
    // M19.45: cardinal pillars created with the
    // scene and in it from creation (static,
    // world-fixed; no per-frame decision to count).
    // False = no scene ever created them; the
    // summary says not created.
    bool cardinal_pillars_created = false;
    // M19.46: compass letters created with the
    // scene and in it from creation (static,
    // world-fixed; no per-frame decision to count).
    // False = no scene ever created them; the
    // summary says not created.
    bool compass_letters_created = false;
    // M19.47: corner posts created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created them; the summary says not
    // created.
    bool corner_posts_created = false;
    // M19.48: edge rails created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created them; the summary says not
    // created.
    bool edge_rails_created = false;
    // M19.49: floor strips created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created them; the summary says not
    // created.
    bool floor_strips_created = false;
    // M19.50: corner caps created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created them; the summary says not
    // created.
    bool corner_caps_created = false;
    // M19.51: teleport range ring created with
    // the scene and in it from creation (static,
    // world-fixed; no per-frame decision to
    // count). False = no scene ever created it;
    // the summary says not created.
    bool teleport_range_ring_created = false;
    // M19.52: distance labels created with the
    // scene and in it from creation (static,
    // world-fixed; no per-frame decision to
    // count). False = no scene ever created them;
    // the summary says not created.
    bool distance_labels_created = false;
    // M19.53: height ruler created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created it; the summary says not
    // created.
    bool height_ruler_created = false;
    // M19.54: height labels created with the scene
    // and in it from creation (static, world-fixed;
    // no per-frame decision to count). False = no
    // scene ever created them; the summary says not
    // created.
    bool height_labels_created = false;
    // M19.41: controller grips created with the
    // scene; per-hand shown vs hidden on frames
    // Filament rendered (presents verified), with
    // the last hidden hand's blocker named. Zero
    // everywhere = no rendered frame ever carried a
    // grip decision; the summary says not shown.
    bool controller_grips_created = false;
    uint32_t controller_grip_left_shown_frames = 0;
    uint32_t controller_grip_right_shown_frames = 0;
    uint32_t controller_grip_left_hidden_frames = 0;
    uint32_t controller_grip_right_hidden_frames = 0;
    std::string controller_grip_last_blocker;
    std::vector<std::string> decision_blockers;
    XrSwapchainClearProbe clear_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Runs the whole leg over a bounded frame loop
// (max_frames, default 1; startup sustains
// kXrLayerSubmitProbeFrames). `path` overrides the
// Vulkan loader name (harness honesty check).
FilamentFrameProbe probe_filament_frame(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "", uint32_t max_frames = 1);

// One human line for the mirror status area / console,
// e.g. "Filament frame submitted (probe): scene content
// over 30 of 30 frames, head-pose cameras, presents
// verified, Engine/scene destroyed, Touch synced 30
// frame(s), converted 30, locomotion intent 0
// frame(s), Touch torn down, locomotion applied 30
// frame(s), offset (0.00, 0.00) m yaw 0.00 deg,
// teleport applied 0 frame(s), not applied 0
// frame(s)", "Filament
// frame fallback (probe): clear content submitted over
// 30 frames, Touch not attempted: <why>, locomotion
// not applied, aim rays not shown; <why Filament did
// not write>", or "Filament frame not attempted:
// <first blocker>, Touch not attempted, locomotion
// not applied, aim rays not shown". Every shape names
// the joined Touch outcome (M19.30), the locomotion
// application (M19.31), the aim-ray outcome
// (M19.35), the panel outcome (M19.36), the
// teleport-marker outcome (M19.39), the
// ground-grid outcome (M19.40), and the
// controller-grip outcome (M19.41).
std::string filament_frame_summary(
    const FilamentFrameProbe& probe);

}  // namespace lpoculus
