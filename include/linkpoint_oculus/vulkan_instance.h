// vulkan_instance.h — M19.8: first VkInstance, created and
// destroyed as a probe.
//
// M19.6 built the pure session plan and M19.7 checked its
// instance side against the machine's real Vulkan loader.
// This module consumes both: it turns a ready plan plus a
// clear loader evaluation into the exact VkApplicationInfo /
// VkInstanceCreateInfo inputs vkCreateInstance takes, then —
// only when nothing blocks — dynamically loads the loader
// (vulkan-1.dll / libvulkan.so.1, no Vulkan headers, no
// link-time dependency, the base_bridge / loader-probe
// pattern), resolves vkCreateInstance + vkDestroyInstance,
// creates the instance, and destroys it immediately. This is
// a probe leg: no physical device, no VkDevice, no session,
// no swapchain yet, so nothing here keeps the instance alive.
//
// Refusal is the default: a plan with blockers, or a loader
// evaluation naming gaps, is never handed to vkCreateInstance
// to fail opaquely — the blockers are reported and creation
// is not attempted. Absence is honest: no loader, or a loader
// missing the creation entry points, is named in `reason`.
// A VkResult failure is reported by name and number.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift PC runs this against its runtime-required extensions.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/vulkan_session_plan.h"

namespace lpoculus {

// VkStructureType values for the two structs spelled below.
constexpr int32_t kVkStructureTypeApplicationInfo = 0;
constexpr int32_t kVkStructureTypeInstanceCreateInfo = 1;

// Identity this shell presents to the Vulkan loader/driver.
constexpr const char* kVulkanApplicationName = "Linkpoint";
constexpr const char* kVulkanEngineName = "Linkpoint";

// VkApplicationInfo, spelled locally so this header needs no
// Vulkan headers. Field order/types mirror vulkan_core.h; the
// size assert pins the 64-bit ABI the loader reads through.
struct VkApplicationInfoMirror {
    int32_t s_type = kVkStructureTypeApplicationInfo;
    const void* p_next = nullptr;
    const char* p_application_name = nullptr;
    uint32_t application_version = 0;
    const char* p_engine_name = nullptr;
    uint32_t engine_version = 0;
    uint32_t api_version = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkApplicationInfoMirror) == 48,
              "VkApplicationInfo ABI is 48 bytes on 64-bit");

// VkInstanceCreateInfo, spelled locally the same way. No
// layers are ever enabled by this shell (enabled_layer_count
// stays 0); extensions are exactly the plan's merged list.
struct VkInstanceCreateInfoMirror {
    int32_t s_type = kVkStructureTypeInstanceCreateInfo;
    const void* p_next = nullptr;
    uint32_t flags = 0;
    const VkApplicationInfoMirror* p_application_info = nullptr;
    uint32_t enabled_layer_count = 0;
    const char* const* pp_enabled_layer_names = nullptr;
    uint32_t enabled_extension_count = 0;
    const char* const* pp_enabled_extension_names = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkInstanceCreateInfoMirror) == 64,
              "VkInstanceCreateInfo ABI is 64 bytes on 64-bit");

// VK_MAKE_API_VERSION(0, major, minor, patch): variant(3) |
// major(7) | minor(10) | patch(12), variant 0 for desktop
// Vulkan — the packing vkEnumerateInstanceVersion reports and
// VkApplicationInfo.apiVersion asks in.
constexpr uint32_t pack_vulkan_api_version(uint32_t major,
                                           uint32_t minor,
                                           uint32_t patch = 0) {
    return (major << 22) | (minor << 12) | patch;
}

// VkResult by name for the codes instance creation can
// plausibly answer; anything else reads "VK_RESULT_<n>" so an
// unmapped code is still reported exactly, never guessed at.
std::string vk_result_name(int32_t result);

// The pure inputs vkCreateInstance will take, built from a
// plan. `blockers` is every reason creation must not be
// attempted, plan blockers first (each prefixed so its origin
// survives), then loader-evaluation gaps. Empty = ready.
struct VulkanInstanceInputs {
    std::string application_name;
    uint32_t application_version = 0;  // packed, see above
    std::string engine_name;
    uint32_t engine_version = 0;  // packed
    uint32_t api_major = 0;
    uint32_t api_minor = 0;
    uint32_t api_version = 0;  // packed api_major.api_minor.0
    std::vector<std::string> instance_extensions;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the inputs from a plan and the loader gaps already
// evaluated for it (evaluate_plan_against_loader's output).
// Fields are filled from the plan even when blocked, so the
// caller can log what would have been asked; ready() is the
// only go signal. A plan with no chosen API version (0.0)
// blocks here too even if its blocker list were somehow empty
// — an instance must never ask for version 0.
VulkanInstanceInputs build_vulkan_instance_inputs(
    const VulkanSessionPlan& plan,
    const std::vector<std::string>& loader_blockers);

// Convenience form: evaluates the plan against the loader
// probe, then builds as above.
VulkanInstanceInputs build_vulkan_instance_inputs(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader);

// Outcome of one create-and-destroy probe. `attempted` means
// vkCreateInstance was actually called; blocked inputs and an
// unloadable loader are not attempts. `created` implies the
// instance was also destroyed before returning (`destroyed`)
// — this leg never leaks or keeps an instance.
struct VulkanInstanceProbe {
    bool attempted = false;
    bool created = false;
    bool destroyed = false;
    // VkResult from vkCreateInstance when attempted.
    bool result_reported = false;
    int32_t result = 0;
    uint32_t api_major = 0;
    uint32_t api_minor = 0;
    size_t instance_extension_count = 0;
    // Library name that was opened (or would have been).
    std::string loader_name;
    // Blockers that kept creation from being attempted.
    std::vector<std::string> blockers;
    // Why the loader/entry points were unusable, or empty.
    std::string reason;
};

// Creates and immediately destroys a VkInstance from ready
// inputs. Blocked inputs return unattempted with their
// blockers. `path` overrides the loader library name (the
// harness's honesty check); empty = vulkan-1.dll /
// libvulkan.so.1. RAII throughout: the instance (when created)
// is destroyed and the library closed on every path.
VulkanInstanceProbe probe_create_vulkan_instance(
    const VulkanInstanceInputs& inputs, const std::string& path = "");

// Plan + loader form: builds the inputs (evaluating the plan
// against the loader) and probes only when they are ready.
VulkanInstanceProbe probe_create_vulkan_instance(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path = "");

// One human line for the mirror status area / console, e.g.
// "Vulkan instance created and destroyed (probe): API 1.3, 2
// instance extensions", "Vulkan instance not attempted:
// <first blocker> (+N more)", or "Vulkan instance creation
// failed: VK_ERROR_INITIALIZATION_FAILED (-3)".
std::string vulkan_instance_summary(const VulkanInstanceProbe& probe);

}  // namespace lpoculus
