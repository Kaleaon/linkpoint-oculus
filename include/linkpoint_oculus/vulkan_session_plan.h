// vulkan_session_plan.h — M19.6: the pure plan M2's Vulkan
// session leg will consume.
//
// M19.3-M19.5 made the probe report everything session creation
// needs from the runtime (stereo views, blend mode,
// XR_KHR_vulkan_enable, the Vulkan API range, the required
// instance/device extension lists) and pinned the gate
// (probe_ready_for_vulkan_session). This module turns a probe
// that passes that gate — plus the shell's own extension
// additions and the queue families of the physical device M2
// will enumerate — into the exact inputs VkInstance / VkDevice
// / xrCreateSession creation will take: the requested Vulkan
// API version, the merged extension lists, the graphics queue
// family index, and the per-eye swapchain extents.
//
// Pure: no Vulkan or OpenXR headers, no instance, no device, no
// session. Every input is a plain struct mirroring the real
// one's relevant fields, so the decisions are harness-pinned
// here and the Windows/headset leg only has to feed real values
// in. When anything is missing the plan names every blocker
// instead of guessing — a plan with blockers must not be used
// to create anything (UNVERIFIED-ON-HEADSET until a real
// runtime + GPU answer these inputs).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

// The newest Vulkan API version this shell targets. The plan
// never requests more than this, however new the runtime is:
// requesting a version the shell has not targeted would promise
// behaviour nobody here has written or tested against.
constexpr uint32_t kShellVulkanApiMajor = 1;
constexpr uint32_t kShellVulkanApiMinor = 3;
// The oldest Vulkan API version this shell can run on. A
// runtime whose range ends below it cannot host the session.
constexpr uint32_t kShellVulkanApiMinMajor = 1;
constexpr uint32_t kShellVulkanApiMinMinor = 0;

// VkQueueFlagBits values, spelled as plain numbers so this
// header needs no Vulkan headers (same pattern as xr_probe.h's
// OpenXR enum values).
constexpr uint32_t kQueueGraphicsBit = 0x00000001;  // VK_QUEUE_GRAPHICS_BIT
constexpr uint32_t kQueueComputeBit = 0x00000002;   // VK_QUEUE_COMPUTE_BIT
constexpr uint32_t kQueueTransferBit = 0x00000004;  // VK_QUEUE_TRANSFER_BIT
constexpr int32_t kNoQueueFamily = -1;

// The queue-family fields the plan reads, mirroring
// VkQueueFamilyProperties. M2 fills these from
// vkGetPhysicalDeviceQueueFamilyProperties on the device
// xrGetVulkanGraphicsDeviceKHR names; zeroes are "not a usable
// family", never a guessed capability.
struct QueueFamilyInfo {
    uint32_t queue_flags = 0;
    uint32_t queue_count = 0;
};

// One eye's swapchain extent (VkExtent2D's shape).
struct SwapchainExtent {
    uint32_t width = 0;
    uint32_t height = 0;
};

struct VulkanSessionPlan {
    // Requested Vulkan API major.minor for VkApplicationInfo;
    // 0.0 when no version could be chosen (see blockers).
    uint32_t api_major = 0;
    uint32_t api_minor = 0;
    // Extensions to enable, runtime-required first, then the
    // shell's additions, duplicates collapsed to first
    // occurrence. Invalid names are excluded and named in
    // blockers instead of being passed to Vulkan to fail on.
    std::vector<std::string> instance_extensions;
    std::vector<std::string> device_extensions;
    // Index into the caller's queue-family list, or
    // kNoQueueFamily when none qualifies.
    int32_t graphics_queue_family = kNoQueueFamily;
    // One extent per reported view, in view order; a view whose
    // size could not be planned keeps 0x0 and a blocker.
    std::vector<SwapchainExtent> eye_extents;
    // Every reason this plan must not be used yet, in gate,
    // version, extension, queue, extent order. Empty = ready.
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Chooses the Vulkan API major.minor to request: the shell's
// preferred 1.3, clamped down to the runtime's reported maximum
// when that is lower (a 1.0-1.2 runtime gets 1.2). Two ranges
// block instead of clamping: a maximum below the shell's 1.0
// floor, and a minimum above the shell's 1.3 ceiling — the
// shell does not request a version it has not targeted, so a
// runtime demanding newer Vulkan is named, not obeyed blindly.
// An inverted range (min above max) blocks as malformed.
// Returns false and sets *blocker on any of those, and when the
// requirements were never reported. Patch is ignored, matching
// probe_vulkan_api_supported (a Vulkan instance asks major.minor).
bool choose_vulkan_api_version(const ProbeResult& probe,
                               uint32_t* major, uint32_t* minor,
                               std::string* blocker);

// Merges runtime-required extensions with the shell's additions:
// required first (the runtime's order), then additions in
// theirs, duplicates collapsed to first occurrence. A name that
// is empty or contains whitespace can never be a Vulkan
// extension name; it is excluded and named in *blockers (with
// list_name, "instance" / "device", saying which list carried
// it) rather than handed to vkCreateInstance to reject opaquely.
std::vector<std::string> merge_vulkan_extensions(
    const std::vector<std::string>& required,
    const std::vector<std::string>& shell_additions,
    const char* list_name, std::vector<std::string>* blockers);

// Picks the graphics queue family: a family must carry
// VK_QUEUE_GRAPHICS_BIT and at least one queue. Among those, a
// family WITHOUT VK_QUEUE_COMPUTE_BIT wins over an earlier
// universal (graphics+compute) family: the render/present queue
// then does not share its family with compute work, and a
// dedicated graphics family is the one presentation engines
// exist to use. (Transfer needs no check — Vulkan requires a
// graphics family to support transfer operations.) Ties keep
// the earliest family. kNoQueueFamily when none qualifies.
int32_t choose_graphics_queue_family(
    const std::vector<QueueFamilyInfo>& families);

// Plans one eye's swapchain extent from its reported view: the
// recommended size, each dimension clamped down to the reported
// maximum when a maximum was reported (nonzero) and is smaller.
// A zero recommended dimension blocks — the runtime did not
// report a usable size and the plan does not invent one. A zero
// maximum dimension means "not reported" for that dimension and
// does not clamp. Returns false and sets *blocker when blocked.
bool plan_swapchain_extent(const ProbeViewInfo& view,
                           SwapchainExtent* extent,
                           std::string* blocker);

// Builds the whole plan. Gate first: when the probe does not
// pass probe_ready_for_vulkan_session, blockers name each
// missing leg (no runtime / no primary-stereo / fewer than two
// views / no opaque blend / XR_KHR_vulkan_enable not offered /
// requirements unreported / either extension list unreported)
// and no plan fields are filled — stale probe fields are never
// planned from. Past the gate, every remaining input is checked
// in one pass so all blockers surface together: API version,
// extension-name validity, queue families (an empty list means
// no physical device has been enumerated yet, which blocks
// distinctly from "enumerated, none qualifies"), and per-eye
// extents. Fields that could be planned are filled even when a
// sibling input blocks; ready() is the only go signal.
VulkanSessionPlan build_vulkan_session_plan(
    const ProbeResult& probe,
    const std::vector<std::string>& shell_instance_extensions,
    const std::vector<std::string>& shell_device_extensions,
    const std::vector<QueueFamilyInfo>& queue_families);

// One human line for the mirror status area, e.g. "Vulkan
// session plan ready: API 1.3, 2 instance / 3 device
// extensions, graphics queue family 0, 2064x2208 per eye", or
// "Vulkan session plan blocked: <first blocker> (+N more)".
std::string vulkan_session_plan_summary(const VulkanSessionPlan& plan);

}  // namespace lpoculus
