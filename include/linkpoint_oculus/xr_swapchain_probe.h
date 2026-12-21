// xr_swapchain_probe.h — M19.12: swapchain enumeration/creation.
//
// M19.11 created and destroyed an XrSession with every Vulkan
// handle alive together. This leg stays inside that session:
// xrEnumerateSwapchainFormats (bounded two-call), format chosen
// ONLY via choose_swapchain_format over kPreferredFormats (the
// runtime is the authority — no preferred format enumerated is a
// named blocker and creation is not attempted), then
// xrCreateSwapchain once per eye from the plan's per-eye extents
// and the probe views' recommended sample counts, image counts
// enumerated per swapchain, and both swapchains destroyed in
// reverse order before the session teardown. Still no frame
// loop, no acquire/wait/release, no Filament — nothing is
// rendered and nothing is kept alive.
//
// Pure half (mirrors, inputs builder, summary) needs no
// OpenXR/Vulkan headers so the harness pins it. The live half
// needs LINKPOINT_OCULUS_HAVE_OPENXR; without the SDK it returns
// not-attempted with the reason named, never faked swapchains.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift runtime answers.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/vulkan_session_plan.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_swapchain.h"
#include "linkpoint_oculus/xr_vulkan_session_probe.h"

namespace lpoculus {

// OpenXR enum values, spelled as plain numbers (verified
// against the pinned 1.1.65 headers, M19.12).
constexpr int32_t kXrTypeSwapchainCreateInfo = 9;
constexpr int32_t kXrTypeSwapchainImageVulkanKhr = 1000025001;
// XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT: the usage M2's
// renderer needs. XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT joined
// in M19.16: vkCmdClearColorImage is a transfer write, so the
// clear leg consumes it; sampled/other usages are still named
// only when a leg actually consumes them, not on spec. (Both
// values verified against the pinned 1.1.65 headers.)
constexpr uint64_t kSwapchainUsageColorAttachmentBit = 0x00000001;
constexpr uint64_t kSwapchainUsageTransferDstBit = 0x00000010;
constexpr uint64_t kSwapchainUsageFlags =
    kSwapchainUsageColorAttachmentBit |
    kSwapchainUsageTransferDstBit;

// XrSwapchainCreateInfo, spelled locally (type, next,
// createFlags, usageFlags, format, sampleCount, width, height,
// faceCount, arraySize, mipCount); the size assert pins the
// 64-bit ABI the runtime reads.
struct SwapchainCreateInfoMirror {
    int32_t type = kXrTypeSwapchainCreateInfo;
    const void* next = nullptr;
    uint64_t create_flags = 0;
    uint64_t usage_flags = kSwapchainUsageFlags;
    int64_t format = kNoFormat;
    uint32_t sample_count = 1;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t face_count = 1;
    uint32_t array_size = 1;
    uint32_t mip_count = 1;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SwapchainCreateInfoMirror) == 64,
              "XrSwapchainCreateInfo ABI is 64 bytes on 64-bit");

// XrSwapchainImageVulkanKHR, spelled the same way (type, next,
// image). The application presets type on every element before
// xrEnumerateSwapchainImages; image is the VkImage the runtime
// hands back (counted here, never rendered into yet).
struct SwapchainImageVulkanMirror {
    int32_t type = kXrTypeSwapchainImageVulkanKhr;
    void* next = nullptr;
    void* image = nullptr;  // VkImage
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SwapchainImageVulkanMirror) == 24,
              "XrSwapchainImageVulkanKHR ABI is 24 bytes on 64-bit");

// One eye's swapchain inputs, from the plan extent and the
// probe view's sample counts.
struct SwapchainEyeInputs {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t sample_count = 0;
};

// The pure inputs xrCreateSwapchain will take per eye.
// `blockers` is every reason creation must not be attempted;
// empty = ready.
struct XrSwapchainInputs {
    int64_t format = kNoFormat;
    uint64_t usage_flags = kSwapchainUsageFlags;
    std::vector<SwapchainEyeInputs> eyes;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the inputs from the probe, its plan, the formats the
// runtime enumerated (formats_reported distinguishes "runtime
// answered" from "not asked / call failed"), and whether a live
// session exists. Plan blockers carry over except
// "queue families not reported" (answered by enumeration, the
// M19.9/M19.11 sequencing). The format is
// choose_swapchain_format over kPreferredFormats only — no
// match blocks by name. Each eye needs a plan extent passing
// valid_extent and a recommended sample count, clamped down to
// the view's reported maximum when one was reported; a zero
// recommended count blocks rather than guessing 1.
XrSwapchainInputs build_xr_swapchain_inputs(
    const ProbeResult& probe, const VulkanSessionPlan& plan,
    const std::vector<int64_t>& enumerated_formats,
    bool formats_reported, bool session_present);

// Outcome of one enumerate-and-create swapchain probe.
// `attempted` means xrCreateSwapchain was actually called;
// blocked inputs, no runtime, no session, and no preferred
// format are not attempts (each named in
// blockers/reason/session_probe). Created swapchains are
// always destroyed (reverse order) before returning.
struct XrSwapchainProbe {
    bool attempted = false;
    bool formats_reported = false;
    uint32_t formats_enumerated = 0;
    int64_t chosen_format = kNoFormat;
    std::vector<SwapchainEyeInputs> eyes;
    uint32_t swapchains_created = 0;
    uint32_t swapchains_destroyed = 0;
    // Image count per created swapchain, in eye order; empty
    // when enumeration was not reached or failed (named in
    // reason).
    std::vector<uint32_t> images_per_eye;
    // VkImage handles per eye, enumeration order (M19.16
    // clear leg); parallel to images_per_eye, empty wherever
    // enumeration was not reached or failed.
    std::vector<std::vector<void*>> image_handles_per_eye;
    // XrResult from xrCreateSwapchain when attempted (or from
    // the enumeration call that stopped the leg).
    bool xr_result_reported = false;
    int32_t xr_result = 0;
    // The session leg's own outcome (instance/device/session).
    XrVulkanSessionProbe session_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Live handles handed to the swapchain observer while both
// swapchains are alive (M19.13 frame leg). swapchains are the
// XrSwapchain handles in eye order; the observer must release
// anything it acquires before returning — the swapchains are
// destroyed immediately after it.
struct XrSwapchainLiveHandles {
    void* instance = nullptr;  // XrInstance
    void* session = nullptr;   // XrSession
    // Vulkan handles + creation inputs the clear leg needs
    // (M19.16), alive around the swapchains.
    void* vk_device = nullptr;  // VkDevice
    void* vk_queue = nullptr;   // VkQueue
    int32_t graphics_queue_family = kNoQueueFamily;
    // Filament shared-context handles (M19.20), forwarded
    // from the session leg.
    void* vk_instance = nullptr;         // VkInstance
    void* vk_physical_device = nullptr;  // VkPhysicalDevice
    uint32_t graphics_queue_count = 0;
    uint64_t usage_flags = 0;
    int64_t format = kNoFormat;
    std::vector<void*> swapchains;  // XrSwapchain, eye order
    std::vector<uint32_t> images_per_eye;
    // VkImage handles per eye, enumeration order (M19.16).
    std::vector<std::vector<void*>> images;
    // Extents/sample counts the swapchains were created with,
    // eye order (M19.15 projection-layer sub-images).
    std::vector<SwapchainEyeInputs> eyes;
    const VulkanSessionPlan* plan = nullptr;
    const ProbeResult* probe = nullptr;
};
using XrSwapchainObserver =
    std::function<void(const XrSwapchainLiveHandles&)>;

// Runs the whole leg: the M19.11 session probe with an observer
// that, while the session is alive, enumerates swapchain
// formats, builds the inputs, creates one swapchain per eye,
// enumerates image counts, and destroys the swapchains in
// reverse order before session teardown. `swapchain_observer`,
// when set, runs with both swapchains alive before they are
// destroyed (M19.13 frame leg); empty = M19.12 behaviour
// unchanged. `path` overrides the Vulkan loader name (harness
// honesty check). Without the OpenXR SDK at build time, or
// with no runtime answering, this is named not-attempted —
// never faked swapchains.
XrSwapchainProbe probe_create_xr_swapchains(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "",
    const XrSwapchainObserver& swapchain_observer =
        XrSwapchainObserver{});

// One human line for the mirror status area / console, e.g.
// "OpenXR swapchains created and destroyed (probe): 2 eyes,
// format 43, 2064x2208, sample count 1, images 3/3", "OpenXR
// swapchains not attempted: <first blocker> (+N more)", or
// "OpenXR swapchain creation failed: xrCreateSwapchain result
// -6".
std::string xr_swapchain_summary(const XrSwapchainProbe& probe);

}  // namespace lpoculus
