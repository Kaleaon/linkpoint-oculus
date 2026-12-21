// xr_vulkan_session_probe.h — M19.11: the xrCreateSession leg.
//
// M19.3-M19.10 built every input separately and destroyed each
// handle before returning: the runtime's stereo/Vulkan
// capabilities, the session plan, a VkInstance, the selected
// physical device, a VkDevice with queue 0. A session needs
// them alive together, in one order: XrInstance (with
// XR_KHR_vulkan_enable) + system, the graphics-requirements
// call the spec requires before a Vulkan session, VkInstance,
// xrGetVulkanGraphicsDeviceKHR naming the physical device the
// runtime wants, VkDevice on that device, then xrCreateSession
// with an XrGraphicsBindingVulkanKHR chained into
// XrSessionCreateInfo. This module is that leg as a probe:
// create the session, destroy it immediately, then let the
// device probe destroy device and VkInstance, then destroy
// the XrInstance. Still no swapchain, no frame loop, nothing
// kept alive.
//
// The cross-check is a hard gate, not advice: if the runtime's
// graphics device is not the device selection picked (or was
// not reported, or is not among the enumerated devices),
// session creation is not attempted and the mismatch is named.
// Reselecting onto the runtime's device is a later leg if a
// real multi-GPU machine ever reports a mismatch; guessing
// past it here would create a session on a device the runtime
// did not name.
//
// Pure half (mirrors, inputs builder, cross-check, summary)
// needs no OpenXR/Vulkan headers so the harness pins it. The
// live half needs LINKPOINT_OCULUS_HAVE_OPENXR; without the
// SDK it returns not-attempted with the reason named, never a
// faked session. UNVERIFIED-ON-HEADSET /
// UNVERIFIED-AGAINST-REAL-DLL until a Rift runtime answers.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_device_probe.h"
#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/vulkan_session_plan.h"
#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

// OpenXR enum values, spelled as plain numbers (verified
// against the pinned 1.1.65 headers, M19.11).
constexpr int32_t kXrTypeSessionCreateInfo = 8;
constexpr int32_t kXrTypeGraphicsBindingVulkanKhr = 1000025000;

// XrGraphicsBindingVulkanKHR, spelled locally so this header
// needs no Vulkan/OpenXR platform headers. Field order/types
// mirror openxr_platform.h (type, next, instance,
// physicalDevice, device, queueFamilyIndex, queueIndex); the
// size/offset asserts pin the 64-bit ABI the runtime reads.
struct GraphicsBindingVulkanMirror {
    int32_t type = kXrTypeGraphicsBindingVulkanKhr;
    const void* next = nullptr;
    void* instance = nullptr;         // VkInstance
    void* physical_device = nullptr;  // VkPhysicalDevice
    void* device = nullptr;           // VkDevice
    uint32_t queue_family_index = 0;
    uint32_t queue_index = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(GraphicsBindingVulkanMirror) == 48,
              "XrGraphicsBindingVulkanKHR ABI is 48 bytes on 64-bit");

// XrSessionCreateInfo, spelled the same way (type, next,
// createFlags, systemId). next chains the graphics binding;
// createFlags stays 0 (no overlay/other session flags named).
struct SessionCreateInfoMirror {
    int32_t type = kXrTypeSessionCreateInfo;
    const void* next = nullptr;
    uint64_t create_flags = 0;
    uint64_t system_id = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SessionCreateInfoMirror) == 32,
              "XrSessionCreateInfo ABI is 32 bytes on 64-bit");

// Cross-check verdict: the runtime's graphics device versus
// the device selection picked. runtime_index is into the same
// enumerated list as selected_index, or -1 when the runtime
// named a device that is not among them (or a null handle).
// Every fault is a named blocker; empty = the runtime named
// exactly the selected device.
std::vector<std::string> evaluate_graphics_device_crosscheck(
    const std::vector<PhysicalDeviceInfo>& devices,
    int32_t selected_index, int32_t runtime_index, bool reported);

// The pure inputs xrCreateSession will take. `blockers` is
// every reason creation must not be attempted; empty = ready.
struct XrVulkanSessionInputs {
    int32_t graphics_queue_family = kNoQueueFamily;
    uint32_t queue_index = 0;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the inputs from the probe, its plan, the selected
// device, the chosen queue family/index, which live handles
// actually exist, and the cross-check blockers. Plan blockers
// carry over except "queue families not reported" — by the
// time this leg runs a device has been enumerated, and the
// family arguments below are the answer to that blocker (the
// M19.9 sequencing, one leg later). A queue index at or past
// the family's queue count blocks by name, as do missing
// handles and an unobtained queue.
XrVulkanSessionInputs build_xr_vulkan_session_inputs(
    const ProbeResult& probe, const VulkanSessionPlan& plan,
    const PhysicalDeviceInfo* selected,
    int32_t graphics_queue_family, uint32_t queue_index,
    bool vk_instance_present, bool physical_device_present,
    bool device_present, bool queue_obtained,
    const std::vector<std::string>& crosscheck_blockers);

// Outcome of one create-and-destroy session probe.
// `attempted` means xrCreateSession was actually called;
// blocked inputs, no runtime, a cross-check mismatch, and a
// failed Vulkan leg are not attempts (each named in
// blockers/reason/device_probe). A created session is always
// destroyed before returning.
struct XrVulkanSessionProbe {
    bool attempted = false;
    bool session_created = false;
    bool session_destroyed = false;
    // XrResult from xrCreateSession when attempted (or from
    // the XrInstance/system call that stopped the leg).
    bool xr_result_reported = false;
    int32_t xr_result = 0;
    bool graphics_device_reported = false;
    bool graphics_device_matches = false;
    std::string selected_device_name;
    int32_t graphics_queue_family = kNoQueueFamily;
    // The Vulkan leg's own outcome (instance/device/queue).
    VulkanDeviceCreateProbe device_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Live handles handed to the session observer while the
// session is alive (M19.12). session is the XrSession; plan and
// probe are the values the session was created from. The
// observer must destroy anything it creates before returning —
// the session is destroyed immediately after it.
struct XrSessionLiveHandles {
    void* instance = nullptr;  // XrInstance (xrPollEvent, M19.13)
    void* session = nullptr;   // XrSession
    // Vulkan handles alive around the session (M19.16 clear
    // leg): the device the session was created on, queue 0 of
    // its graphics family, and that family (command pool).
    void* vk_device = nullptr;  // VkDevice
    void* vk_queue = nullptr;   // VkQueue
    int32_t graphics_queue_family = kNoQueueFamily;
    // VkInstance + VkPhysicalDevice + the graphics family's
    // queue count (M19.20): Filament's VulkanSharedContext
    // needs all three alongside the device.
    void* vk_instance = nullptr;         // VkInstance
    void* vk_physical_device = nullptr;  // VkPhysicalDevice
    uint32_t graphics_queue_count = 0;
    const VulkanSessionPlan* plan = nullptr;
    const ProbeResult* probe = nullptr;
};
using XrSessionObserver =
    std::function<void(const XrSessionLiveHandles&)>;

// Runs the whole leg: gate-check the probe/plan, create the
// XrInstance with XR_KHR_vulkan_enable, get the HMD system,
// call xrGetVulkanGraphicsRequirementsKHR, then drive the
// M19.10 device probe with an observer that cross-checks
// xrGetVulkanGraphicsDeviceKHR before vkCreateDevice and
// creates+destroys the session while the VkDevice is alive.
// `session_observer`, when set, runs with the session alive before it
// is destroyed (M19.12 swapchain leg); empty = M19.11
// behaviour unchanged. `path` overrides the Vulkan loader name
// (harness honesty check). Without the OpenXR SDK at build
// time, or with no runtime answering, this is named
// not-attempted — never a faked session.
XrVulkanSessionProbe probe_create_xr_vulkan_session(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "",
    const XrSessionObserver& session_observer = XrSessionObserver{});

// One human line for the mirror status area / console, e.g.
// "OpenXR Vulkan session created and destroyed (probe):
// <name> (graphics queue family 0, queue 0, runtime graphics
// device matches)", "OpenXR Vulkan session not attempted:
// <first blocker> (+N more)", or "OpenXR Vulkan session
// creation failed: xrCreateSession result -6".
std::string xr_vulkan_session_summary(
    const XrVulkanSessionProbe& probe);

}  // namespace lpoculus
