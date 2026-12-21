// xr_layer_submit_probe.h — M19.18: submit the projection
// layer in xrEndFrame over the cleared swapchain images;
// M19.19: sustain that submission over a bounded frame loop.
//
// M19.15 built the layer and did not submit it (unwritten
// images); M19.17 cleared both acquired images and still
// submitted zero layers. This leg joins them in ONE frame:
// located views build the M19.15 layer while the reference
// space is kept alive past the locate observer, the M19.17
// clear writes both acquired images and waits its fence,
// both images are released, and only then does the frame
// leg's frame-end provider hand the layer to xrEndFrame.
// The space is destroyed in the provider's cleanup, after
// the xrEndFrame attempt on every path.
//
// Submission is gated, never assumed: the pure decision
// builder requires the layer built, the space still alive,
// shouldRender, both images cleared with the fence
// signalled, and both images released. Anything less ends
// the frame with zero layers and every blocker named —
// undefined or half-written contents never reach a wearer,
// and a blocked submission is never dressed up as rendered.
//
// Pure half (decision builder, summary) needs no OpenXR/
// Vulkan headers so the harness pins it. The live half rides
// the M19.17 clear probe; without the SDK or a runtime it
// returns not-attempted with the reason named.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift runtime answers.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_projection_layer_probe.h"
#include "linkpoint_oculus/xr_swapchain_clear_probe.h"

namespace lpoculus {

// Frames the startup probe sustains the submitted clear
// for (M19.19): about a third of a second at Rift rates —
// enough to rotate every swapchain image more than once.
constexpr uint32_t kXrLayerSubmitProbeFrames = 30;

// The pure submit decision. `blockers` is every reason the
// layer must not go to xrEndFrame; empty = submit.
struct XrLayerSubmitDecision {
    std::vector<std::string> blockers;

    bool submit() const { return blockers.empty(); }
};

// Builds the decision from what the frame actually did:
// layer built from validated views, reference space kept
// alive for the submission, the runtime asked for rendering,
// both acquired images cleared and the clear fence
// signalled (the write is complete, not just submitted),
// and both images released back to the runtime. Each unmet
// condition blocks by name.
XrLayerSubmitDecision build_xr_layer_submit_decision(
    bool layer_built, bool reference_space_alive,
    bool should_render, uint32_t images_cleared,
    bool fence_signalled, uint32_t images_released);

// Outcome of one layer-submission probe. `attempted` means
// located views were handed to the layer builder inside a
// begun frame; `layer_submitted` means xrEndFrame actually
// succeeded carrying the layer (the frame leg's count, not
// intent). Blocked decisions, no runtime, and a frame that
// never began are not submissions (each named in
// decision_blockers/reason/clear_probe).
struct XrLayerSubmitProbe {
    bool attempted = false;
    bool layer_built = false;
    uint32_t view_count = 0;
    std::vector<SwapchainEyeInputs> eyes;
    bool reference_space_kept_alive = false;
    bool reference_space_destroyed = false;
    uint32_t images_cleared = 0;
    bool fence_signalled = false;
    uint32_t images_released = 0;
    bool decision_ready = false;
    std::vector<std::string> decision_blockers;
    bool layer_submitted = false;
    uint32_t layers_submitted = 0;
    // M19.19 loop aggregates: frames asked for, frames whose
    // layer was built, frames whose decision allowed
    // submission, and reference spaces destroyed after
    // xrEndFrame. The booleans above describe the last frame.
    uint32_t frames_target = 1;
    uint32_t frames_layer_built = 0;
    uint32_t frames_decision_ready = 0;
    uint32_t reference_spaces_destroyed = 0;
    XrSwapchainClearProbe clear_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Runs the whole leg: the M19.17 clear probe with a located
// observer that builds the M19.15 layer, the reference space
// kept alive, and a frame-end provider that submits the
// layer only when the decision builder allows it and
// destroys the space after xrEndFrame either way. `path`
// overrides the Vulkan loader name (harness honesty check).
// Without the OpenXR SDK at build time, or with no runtime
// answering, this is named not-attempted — never a faked
// submission.
XrLayerSubmitProbe probe_xr_layer_submit(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "", uint32_t max_frames = 1);

// One human line for the mirror status area / console, e.g.
// "OpenXR projection layer submitted (probe): 1 layer, 2
// views, 2 images cleared, fence signalled, reference space
// destroyed after xrEndFrame", "OpenXR projection layer not
// submitted (probe): <first decision blocker> (+N more)", or
// "OpenXR layer submission not attempted: <first blocker>".
std::string xr_layer_submit_summary(
    const XrLayerSubmitProbe& probe);

}  // namespace lpoculus
