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
// verified, Engine/scene destroyed", "Filament frame
// fallback (probe): clear content submitted over 30
// frames; <why Filament did not write>", or "Filament
// frame not attempted: <first blocker>".
std::string filament_frame_summary(
    const FilamentFrameProbe& probe);

}  // namespace lpoculus
