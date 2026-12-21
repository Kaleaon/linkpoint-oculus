// xr_swapchain_clear_probe.h — M19.16 plumbing, M19.17 write.
//
// M19.15 built the projection layer inside the begun frame and
// deliberately did not submit it: the swapchain images have
// never been written. M19.16 threaded what a Vulkan clear
// needs through the live-handle chain (VkDevice, graphics
// VkQueue + queue family, per-eye VkImage lists, swapchains
// created with XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT) and
// validated the clear inputs inside the begun frame — without
// clearing, because that observer runs before
// xrAcquireSwapchainImage and clearing an image the runtime
// has not handed over is invalid.
//
// M19.17 is the write: a new acquired-images observer hook in
// the frame leg runs after BOTH eyes are acquired and waited
// and before either is released — the only valid write
// window. There the probe records one command buffer:
// barrier UNDEFINED -> TRANSFER_DST_OPTIMAL, vkCmdClearColor-
// Image per eye, barrier TRANSFER_DST_OPTIMAL ->
// COLOR_ATTACHMENT_OPTIMAL (the layout the compositor expects
// at release), submits it on the graphics queue with a fence,
// and waits on the fence (bounded, 1 s) before returning, so
// release never races the clear. images_cleared counts only
// after the fence signals. Standalone this leg still
// submits zero layers; M19.18 puts the M19.15 layer in
// xrEndFrame over these cleared images.
//
// Pure half (inputs builder, write-plan builder, mirrors,
// summary) needs no OpenXR/Vulkan headers so the harness pins
// it; Vulkan enum values and struct sizes are spelled locally
// (the established pattern). The live half rides the M19.14
// locate-views probe and dynamically loads the Vulkan loader
// for the command entry points; without the SDK or a runtime
// it returns not-attempted with the reason named.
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

// The one clear colour the probe writes: a dark blue-grey,
// alpha 1 (the layer is opaque). Distinct from black so a
// first headset run can tell "cleared" from "never written"
// at a glance; channels in [0,1], validated by the builder.
constexpr float kSwapchainClearColor[4] = {0.05f, 0.07f,
                                           0.10f, 1.0f};

// Bounded fence wait for the clear submit — never infinite in
// a startup probe. A trivial clear that has not signalled in
// 1 s is a wedged queue, named as such.
constexpr uint64_t kSwapchainClearFenceTimeoutNs = 1000000000;

// Vulkan enum values, spelled as plain numbers (Vulkan core
// spec; no Vulkan headers in this shell).
constexpr int32_t kVkStructureTypeFenceCreateInfo = 8;
constexpr int32_t kVkStructureTypeSubmitInfo = 4;
constexpr int32_t kVkStructureTypeCommandPoolCreateInfo = 39;
constexpr int32_t kVkStructureTypeCommandBufferAllocateInfo = 40;
constexpr int32_t kVkStructureTypeCommandBufferBeginInfo = 42;
constexpr int32_t kVkStructureTypeImageMemoryBarrier = 45;

constexpr int32_t kVkImageLayoutUndefined = 0;
constexpr int32_t kVkImageLayoutColorAttachmentOptimal = 2;
constexpr int32_t kVkImageLayoutTransferDstOptimal = 7;

constexpr uint32_t kVkPipelineStageTopOfPipeBit = 0x1;
constexpr uint32_t kVkPipelineStageColorAttachmentOutputBit =
    0x400;
constexpr uint32_t kVkPipelineStageTransferBit = 0x1000;

constexpr uint32_t kVkAccessColorAttachmentReadBit = 0x80;
constexpr uint32_t kVkAccessTransferWriteBit = 0x1000;

constexpr uint32_t kVkImageAspectColorBit = 0x1;
constexpr uint32_t kVkQueueFamilyIgnored = 0xFFFFFFFFu;
constexpr uint32_t kVkCommandPoolCreateTransientBit = 0x1;
constexpr int32_t kVkCommandBufferLevelPrimary = 0;
constexpr uint32_t kVkCommandBufferUsageOneTimeSubmitBit = 0x1;

// Mirrors, spelled locally; size asserts pin the 64-bit ABI.
struct VkImageSubresourceRangeMirror {
    uint32_t aspect_mask = kVkImageAspectColorBit;
    uint32_t base_mip_level = 0;
    uint32_t level_count = 1;
    uint32_t base_array_layer = 0;
    uint32_t layer_count = 1;
};
static_assert(sizeof(VkImageSubresourceRangeMirror) == 20,
              "VkImageSubresourceRange ABI is 20 bytes");

struct VkClearColorValueMirror {
    float float32[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(VkClearColorValueMirror) == 16,
              "VkClearColorValue ABI is 16 bytes");

struct VkImageMemoryBarrierMirror {
    int32_t s_type = kVkStructureTypeImageMemoryBarrier;
    const void* next = nullptr;
    uint32_t src_access_mask = 0;
    uint32_t dst_access_mask = 0;
    int32_t old_layout = kVkImageLayoutUndefined;
    int32_t new_layout = kVkImageLayoutUndefined;
    uint32_t src_queue_family_index = kVkQueueFamilyIgnored;
    uint32_t dst_queue_family_index = kVkQueueFamilyIgnored;
    void* image = nullptr;  // VkImage
    VkImageSubresourceRangeMirror subresource_range;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkImageMemoryBarrierMirror) == 72,
              "VkImageMemoryBarrier ABI is 72 bytes on 64-bit");

struct VkCommandPoolCreateInfoMirror {
    int32_t s_type = kVkStructureTypeCommandPoolCreateInfo;
    const void* next = nullptr;
    uint32_t flags = kVkCommandPoolCreateTransientBit;
    uint32_t queue_family_index = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkCommandPoolCreateInfoMirror) == 24,
              "VkCommandPoolCreateInfo ABI is 24 bytes");

struct VkCommandBufferAllocateInfoMirror {
    int32_t s_type = kVkStructureTypeCommandBufferAllocateInfo;
    const void* next = nullptr;
    void* command_pool = nullptr;  // VkCommandPool
    int32_t level = kVkCommandBufferLevelPrimary;
    uint32_t command_buffer_count = 1;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkCommandBufferAllocateInfoMirror) == 32,
              "VkCommandBufferAllocateInfo ABI is 32 bytes");

struct VkCommandBufferBeginInfoMirror {
    int32_t s_type = kVkStructureTypeCommandBufferBeginInfo;
    const void* next = nullptr;
    uint32_t flags = kVkCommandBufferUsageOneTimeSubmitBit;
    const void* inheritance_info = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkCommandBufferBeginInfoMirror) == 32,
              "VkCommandBufferBeginInfo ABI is 32 bytes");

struct VkSubmitInfoMirror {
    int32_t s_type = kVkStructureTypeSubmitInfo;
    const void* next = nullptr;
    uint32_t wait_semaphore_count = 0;
    const void* wait_semaphores = nullptr;
    const uint32_t* wait_dst_stage_mask = nullptr;
    uint32_t command_buffer_count = 0;
    const void* command_buffers = nullptr;  // VkCommandBuffer*
    uint32_t signal_semaphore_count = 0;
    const void* signal_semaphores = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkSubmitInfoMirror) == 72,
              "VkSubmitInfo ABI is 72 bytes on 64-bit");

struct VkFenceCreateInfoMirror {
    int32_t s_type = kVkStructureTypeFenceCreateInfo;
    const void* next = nullptr;
    uint32_t flags = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkFenceCreateInfoMirror) == 24,
              "VkFenceCreateInfo ABI is 24 bytes");

// The pure inputs one vkCmdClearColorImage pass takes.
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

// The pure write plan for one acquired pair: the exact
// VkImage per eye the acquired indices selected, plus the
// barrier layouts/access the command buffer will record.
// `blockers` empty = the write may be recorded.
struct XrSwapchainClearWritePlan {
    std::vector<void*> images;  // VkImage, eye order
    std::vector<uint32_t> acquired_indices;
    int32_t barrier_old_layout = kVkImageLayoutUndefined;
    int32_t clear_layout = kVkImageLayoutTransferDstOptimal;
    int32_t release_layout =
        kVkImageLayoutColorAttachmentOptimal;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Selects the acquired image per eye. Blocked inputs carry
// their blockers through; a non-two index list, an index
// outside its eye's image list, or the same image selected
// for both eyes each block by name — the write never guesses
// which image the runtime handed over.
XrSwapchainClearWritePlan build_xr_swapchain_clear_write_plan(
    const XrSwapchainClearInputs& inputs,
    const std::vector<uint32_t>& acquired_indices);

// Outcome of one clear probe. `attempted` means the live
// handles were handed to the inputs builder inside a begun
// frame; `write_attempted` means the acquired-images observer
// actually recorded/submitted the clear. Blocked inputs, no
// runtime, a frame that never began, and shouldRender false
// are not write attempts (each named in
// blockers/reason/locate_probe). `images_cleared` counts only
// after the submit fence signals — never on submit alone.
struct XrSwapchainClearProbe {
    bool attempted = false;
    bool inputs_ready = false;
    bool write_attempted = false;
    bool fence_signalled = false;
    int32_t graphics_queue_family = kNoQueueFamily;
    std::vector<uint32_t> images_per_eye;
    std::vector<uint32_t> acquired_indices;
    uint32_t images_cleared = 0;
    // VkResult from the call that stopped the write, when one
    // did (VK_TIMEOUT = 2 for a fence that never signalled).
    bool vk_result_reported = false;
    int32_t vk_result = 0;
    XrLocateViewsProbe locate_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Live mirror of the clear outcome, updated inside the frame
// as each step lands (M19.18): the frame-end layer provider
// runs before this probe returns, so it reads the clear
// result from here rather than from the returned struct.
// The pointed-to state must outlive the probe call.
struct XrSwapchainClearLiveState {
    bool inputs_ready = false;
    bool write_attempted = false;
    bool fence_signalled = false;
    uint32_t images_cleared = 0;
    // M19.25 external write (the Filament frame leg): the
    // extra acquired-images observer runs before the
    // clear; setting external_write_handled suppresses
    // the clear for this frame (the images already hold
    // rendered content, or a failed render whose GPU
    // work could not be proven finished — clearing then
    // would race it). external_images_written /
    // external_write_complete are that observer's honest
    // counts for the submit decision. Reset per frame
    // with the rest of this state.
    bool external_write_handled = false;
    uint32_t external_images_written = 0;
    bool external_write_complete = false;
};

// Runs the whole leg: the M19.14 locate-views probe with an
// observer that validates the clear inputs inside the begun
// frame, plus the acquired-images observer that records and
// submits the clear between acquire/wait and release and
// waits its fence. Standalone, the frame still ends with
// zero layers. `extra_located_observer` runs after the clear
// inputs are validated, inside the same located-views
// observer (M19.18 builds the projection layer there);
// `frame_end_provider` and `keep_reference_space_alive`
// forward to the locate/frame legs; `live_state`, when set,
// mirrors the clear outcome as it lands. `path` overrides
// the Vulkan loader name (harness honesty check). Without
// the OpenXR SDK at build time, or with no runtime
// answering, this is named not-attempted — never faked
// handles or a faked clear.
XrSwapchainClearProbe probe_xr_swapchain_clear(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "",
    const XrLocatedViewsObserver& extra_located_observer =
        XrLocatedViewsObserver{},
    const XrFrameEndLayerProvider& frame_end_provider =
        XrFrameEndLayerProvider{},
    bool keep_reference_space_alive = false,
    XrSwapchainClearLiveState* live_state = nullptr,
    uint32_t max_frames = 1,
    const XrAcquiredImagesObserver& extra_acquired_observer =
        XrAcquiredImagesObserver{},
    const XrFrameSessionHooks& session_hooks =
        XrFrameSessionHooks{});

// One human line for the mirror status area / console, e.g.
// "OpenXR swapchain clear completed (probe): 2 images cleared
// (indices 1/0, queue family 0), fence signalled, zero layers
// submitted by the standalone clear leg", "OpenXR swapchain clear
// inputs ready (probe): ..., not cleared (no acquired pair)",
// "OpenXR swapchain clear not attempted: <first blocker> (+N
// more)", or "OpenXR swapchain clear failed: <reason>".
std::string xr_swapchain_clear_summary(
    const XrSwapchainClearProbe& probe);

}  // namespace lpoculus
