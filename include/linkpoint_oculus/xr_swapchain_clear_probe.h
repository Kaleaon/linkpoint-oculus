// xr_swapchain_clear_probe.h — M19.16: clear-leg plumbing.
//
// M19.15 built the projection layer inside the begun frame and
// deliberately did not submit it: the swapchain images have
// never been written. Writing them (vkCmdClearColorImage
// first, Filament after) needs four things no earlier leg
// carried together: the VkDevice, its graphics VkQueue and
// queue family (command pool), the per-eye VkImage handles
// behind the XrSwapchains, and swapchains created with
// XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT (a clear is a transfer
// write; colour-attachment usage alone does not permit it).
// This leg threads exactly those through the live-handle
// chain (device -> session -> swapchain -> frame) and, inside
// the begun frame, builds and validates the clear inputs from
// the live handles.
//
// It does NOT clear yet, and says so: the frame observer runs
// before xrAcquireSwapchainImage, and clearing an image the
// runtime has not handed over is invalid. The next leg moves
// the write between acquire/wait and release; only then does
// xrEndFrame carry the M19.15 layer. Until then zero layers,
// nothing rendered, images_cleared stays 0.
//
// Pure half (inputs builder, summary) needs no OpenXR/Vulkan
// headers so the harness pins it. The live half rides the
// M19.14 locate-views probe; without the SDK or a runtime it
// returns not-attempted with the reason named.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift runtime answers.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_locate_views_probe.h"
#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

// The one clear colour the probe will write: a dark blue-grey,
// alpha 1 (the layer is opaque). Distinct from black so a
// first headset run can tell "cleared" from "never written"
// at a glance; channels in [0,1], validated by the builder.
constexpr float kSwapchainClearColor[4] = {0.05f, 0.07f,
                                           0.10f, 1.0f};

// The pure inputs one vkCmdClearColorImage pass will take.
// `blockers` is every reason the clear must not be attempted;
// empty = ready. Handles are opaque void* (VkDevice, VkQueue,
// VkImage) — pass them to Vulkan, never dereference.
struct XrSwapchainClearInputs {
    void* vk_device = nullptr;
    void* vk_queue = nullptr;
    int32_t graphics_queue_family = kNoQueueFamily;
    uint64_t usage_flags = 0;
    int64_t format = kNoFormat;
    // VkImage handles per eye, in enumeration order; the
    // acquired index selects within each eye's list.
    std::vector<std::vector<void*>> images;
    float clear_color[4] = {kSwapchainClearColor[0],
                            kSwapchainClearColor[1],
                            kSwapchainClearColor[2],
                            kSwapchainClearColor[3]};
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the clear inputs from the live handles the frame leg
// carries. Non-null device and queue, a named queue family,
// both colour-attachment and transfer-dst usage on the
// swapchains, a chosen format, exactly two eyes each with at
// least one non-null image, no image handle repeated within
// or across eyes, positive extents, and a finite clear colour
// in [0,1] — anything less blocks by name. A clear is never
// attempted on guessed handles.
XrSwapchainClearInputs build_xr_swapchain_clear_inputs(
    void* vk_device, void* vk_queue,
    int32_t graphics_queue_family, uint64_t usage_flags,
    int64_t format,
    const std::vector<std::vector<void*>>& images,
    const std::vector<SwapchainEyeInputs>& eyes,
    const float clear_color[4]);

// Outcome of one clear-plumbing probe. `attempted` means the
// live handles were actually handed to the builder inside a
// begun frame; blocked inputs, no runtime, and a frame that
// never began are not attempts (each named in
// blockers/reason/locate_probe). `inputs_ready` never implies
// cleared — see the header note.
struct XrSwapchainClearProbe {
    bool attempted = false;
    bool inputs_ready = false;
    int32_t graphics_queue_family = kNoQueueFamily;
    std::vector<uint32_t> images_per_eye;
    // Always 0 in M19.16: the observer runs before acquire.
    // Kept explicit so no summary can imply a clear that did
    // not happen.
    uint32_t images_cleared = 0;
    XrLocateViewsProbe locate_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Runs the whole leg: the M19.14 locate-views probe with an
// observer that, inside the begun frame, builds and validates
// the clear inputs from the frame's live Vulkan handles and
// per-eye image lists. Nothing is cleared (pre-acquire);
// the frame ends with zero layers as in M19.13. `path`
// overrides the Vulkan loader name (harness honesty check).
// Without the OpenXR SDK at build time, or with no runtime
// answering, this is named not-attempted — never faked
// handles.
XrSwapchainClearProbe probe_xr_swapchain_clear(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "");

// One human line for the mirror status area / console, e.g.
// "OpenXR swapchain clear inputs ready (probe): VkDevice +
// queue family 0, images 3/3, transfer-dst usage, not cleared
// (acquire-order leg next)", "OpenXR swapchain clear not
// attempted: <first blocker> (+N more)", or "OpenXR swapchain
// clear failed: <reason>".
std::string xr_swapchain_clear_summary(
    const XrSwapchainClearProbe& probe);

}  // namespace lpoculus
