// vulkan_device_probe.h — M19.9: which physical device would
// the M2 session leg run on?
//
// M19.6's plan blocks on "queue families not reported (no
// physical device enumerated yet)" until a device is
// enumerated, but enumerating devices needs a VkInstance, and
// M19.8 refuses to create one from a blocked plan — a
// chicken-and-egg the M19.8 sequencing note named. This module
// breaks it: instance creation does not need a queue family,
// so the device probe builds its instance inputs tolerating
// ONLY that one blocker (every other plan/loader blocker still
// blocks, named), creates the instance, enumerates physical
// devices, reads each one's properties / queue families /
// device extensions, selects the best device for the plan,
// then destroys the instance. Still a probe: no VkDevice, no
// session, no swapchain; the selection (device + graphics
// queue family) is what the next leg feeds back into
// build_vulkan_session_plan to make a fully ready plan.
//
// Selection is pure (plain structs, no Vulkan headers) so the
// harness pins it without a GPU: a device must offer a
// graphics queue family, an API version at least the plan's,
// and every device extension the plan requires (an unreported
// extension list cannot verify required extensions and rejects
// the device by name). Among usable devices a discrete GPU
// wins over integrated, then virtual, then CPU, then
// other/unknown; ties keep the earliest enumerated. Every
// rejected device carries its named reasons — missing
// extensions by name, never a bare "unsuitable".
//
// The live half dynamically loads the loader (vulkan-1.dll /
// libvulkan.so.1, no Vulkan headers, no link-time dependency,
// the base_bridge / loader-probe pattern) and resolves the
// enumeration entry points before creating anything. Absence
// is honest: no loader, a missing entry point, a
// vkCreateInstance failure, and zero physical devices are each
// named. UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// until a Rift PC enumerates its real GPU through this.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_instance.h"
#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/vulkan_session_plan.h"

namespace lpoculus {

// VkPhysicalDeviceType values, spelled as plain numbers so
// this header needs no Vulkan headers.
constexpr int32_t kPhysicalDeviceTypeOther = 0;
constexpr int32_t kPhysicalDeviceTypeIntegratedGpu = 1;
constexpr int32_t kPhysicalDeviceTypeDiscreteGpu = 2;
constexpr int32_t kPhysicalDeviceTypeVirtualGpu = 3;
constexpr int32_t kPhysicalDeviceTypeCpu = 4;

// "discrete GPU" / "integrated GPU" / "virtual GPU" / "CPU" /
// "other" for the values above; an unrecognised value reads
// "type <n>" so it is reported exactly, never guessed at.
std::string vulkan_physical_device_type_name(int32_t device_type);

// The physical-device fields selection reads, mirroring
// VkPhysicalDeviceProperties (name/type/apiVersion/vendorID/
// deviceID), VkQueueFamilyProperties, and
// vkEnumerateDeviceExtensionProperties. Zeroes/empties are
// "not reported", never a guessed capability;
// extensions_reported distinguishes "answered: none" from
// "never answered" the way the loader probe does.
struct PhysicalDeviceInfo {
    std::string name;
    int32_t device_type = kPhysicalDeviceTypeOther;
    // Unpacked from apiVersion (major/minor; patch is not a
    // selection input, matching the plan's major.minor ask).
    uint32_t api_major = 0;
    uint32_t api_minor = 0;
    uint32_t vendor_id = 0;
    uint32_t device_id = 0;
    std::vector<QueueFamilyInfo> queue_families;
    std::vector<std::string> device_extensions;
    bool extensions_reported = false;
};

// Outcome of pure selection over an enumerated list.
// selected_index is into the caller's device list, or -1 when
// no device is usable; graphics_queue_family is the chosen
// family on the selected device (choose_graphics_queue_family's
// pick), or kNoQueueFamily. rejection_reasons is parallel to
// the device list: empty for a usable device, otherwise every
// named reason that device was rejected, in API, queue,
// extension order.
struct VulkanDeviceSelection {
    int32_t selected_index = -1;
    int32_t graphics_queue_family = kNoQueueFamily;
    std::vector<std::vector<std::string>> rejection_reasons;
};

// Selects the best physical device for a plan. A device is
// usable only with a graphics queue family, an API version at
// least the plan's requested major.minor, and every plan
// device extension present (unreported extensions reject when
// the plan requires any). A plan that chose no API version
// (0.0) rejects every device — there is nothing to select
// against. Preference among usable devices: discrete GPU,
// then integrated, then virtual, then CPU, then other/unknown;
// ties keep the earliest enumerated.
VulkanDeviceSelection select_vulkan_physical_device(
    const VulkanSessionPlan& plan,
    const std::vector<PhysicalDeviceInfo>& devices);

// Instance inputs for the device probe: exactly
// build_vulkan_instance_inputs, except the plan's
// "queue families not reported" blocker is filtered out —
// creating an instance to enumerate devices is how that
// blocker gets answered, and instance creation itself needs
// no queue family. Every other plan blocker (gate legs,
// version, extension names, extents) and every loader blocker
// still blocks, named. M19.8's build_vulkan_instance_inputs
// is unchanged for its existing callers.
VulkanInstanceInputs build_vulkan_instance_inputs_for_device_probe(
    const VulkanSessionPlan& plan,
    const std::vector<std::string>& loader_blockers);

// Convenience form: evaluates the plan against the loader
// probe, then builds as above.
VulkanInstanceInputs build_vulkan_instance_inputs_for_device_probe(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader);

// Outcome of one enumerate-and-select probe. `attempted`
// means vkCreateInstance was actually called; blocked inputs
// and an unloadable loader are not attempts. A created
// instance is always destroyed before returning (`destroyed`)
// — this leg never keeps one. `devices` holds every
// enumerated device (bounded; device_list_truncated says the
// machine reported more than the bound and the tail was not
// considered), selected_index/graphics_queue_family/
// rejection_reasons are select_vulkan_physical_device's
// verdict over them.
struct VulkanDeviceProbe {
    bool attempted = false;
    bool instance_created = false;
    bool instance_destroyed = false;
    // VkResult from vkCreateInstance when attempted.
    bool result_reported = false;
    int32_t result = 0;
    // vkEnumeratePhysicalDevices answered (zero devices is an
    // answer; unenumerated is not).
    bool devices_enumerated = false;
    bool device_list_truncated = false;
    std::vector<PhysicalDeviceInfo> devices;
    int32_t selected_index = -1;
    int32_t graphics_queue_family = kNoQueueFamily;
    std::vector<std::vector<std::string>> rejection_reasons;
    // Library name that was opened (or would have been).
    std::string loader_name;
    // Blockers that kept the probe from being attempted.
    std::vector<std::string> blockers;
    // Why the loader/entry points/enumeration were unusable,
    // or empty.
    std::string reason;
};

// Creates a VkInstance from the plan (tolerating only the
// queue-families blocker, above), enumerates physical devices
// with their properties/queue families/device extensions,
// selects the best for the plan, and destroys the instance.
// Blocked inputs return unattempted with their blockers.
// `path` overrides the loader library name (the harness's
// honesty check); empty = vulkan-1.dll / libvulkan.so.1. RAII
// throughout: the instance (when created) is destroyed and the
// library closed on every path.
VulkanDeviceProbe probe_vulkan_physical_devices(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path = "");

// One human line for the mirror status area / console, e.g.
// "Vulkan physical device selected: <name> (discrete GPU, API
// 1.3, graphics queue family 0) among 2 devices", "Vulkan
// physical device: none of 1 device usable: <first rejection
// reason>", "Vulkan physical device not attempted: <first
// blocker> (+N more)", or "Vulkan physical device probe
// failed: vkCreateInstance VK_ERROR_INCOMPATIBLE_DRIVER (-9)".
std::string vulkan_device_summary(const VulkanDeviceProbe& probe);

}  // namespace lpoculus
