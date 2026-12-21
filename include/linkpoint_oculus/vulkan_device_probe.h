// vulkan_device_probe.h — M19.9/M19.10: which physical device
// would the M2 session leg run on, and can a logical device
// be created on it?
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
// then destroys the instance. M19.10 extends the same module
// one leg further: from the selected device + graphics queue
// family it builds the exact VkDeviceCreateInfo inputs (one
// queue, priority 1.0, exactly the plan's device extensions,
// no layers, no enabled features), creates the VkDevice,
// obtains queue 0 of that family, and destroys device then
// instance. Still a probe: no session, no swapchain, nothing
// kept alive; the selection (device + graphics queue family)
// is what the next leg feeds back into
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
#include <functional>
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


// VkStructureType values for the two structs spelled below.
constexpr int32_t kVkStructureTypeDeviceQueueCreateInfo = 2;
constexpr int32_t kVkStructureTypeDeviceCreateInfo = 3;

// VkDeviceQueueCreateInfo, spelled locally so this header
// needs no Vulkan headers. Field order/types mirror
// vulkan_core.h (sType, pNext, flags, queueFamilyIndex,
// queueCount, pQueuePriorities); the size assert pins the
// 64-bit ABI the driver reads through.
struct VkDeviceQueueCreateInfoMirror {
    int32_t s_type = kVkStructureTypeDeviceQueueCreateInfo;
    const void* p_next = nullptr;
    uint32_t flags = 0;
    uint32_t queue_family_index = 0;
    uint32_t queue_count = 0;
    const float* p_queue_priorities = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkDeviceQueueCreateInfoMirror) == 40,
              "VkDeviceQueueCreateInfo ABI is 40 bytes on 64-bit");

// VkDeviceCreateInfo, spelled locally the same way (sType,
// pNext, flags, queueCreateInfoCount, pQueueCreateInfos,
// enabledLayerCount, ppEnabledLayerNames,
// enabledExtensionCount, ppEnabledExtensionNames,
// pEnabledFeatures). No layers are ever enabled by this shell
// and no features are requested yet (p_enabled_features stays
// nullptr — features arrive with the leg that needs them, by
// name); extensions are exactly the plan's merged list.
struct VkDeviceCreateInfoMirror {
    int32_t s_type = kVkStructureTypeDeviceCreateInfo;
    const void* p_next = nullptr;
    uint32_t flags = 0;
    uint32_t queue_create_info_count = 0;
    const VkDeviceQueueCreateInfoMirror* p_queue_create_infos =
        nullptr;
    uint32_t enabled_layer_count = 0;
    const char* const* pp_enabled_layer_names = nullptr;
    uint32_t enabled_extension_count = 0;
    const char* const* pp_enabled_extension_names = nullptr;
    const void* p_enabled_features = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(VkDeviceCreateInfoMirror) == 72,
              "VkDeviceCreateInfo ABI is 72 bytes on 64-bit");

// The pure inputs vkCreateDevice will take, built from a plan
// and its selected physical device. One queue (index 0 of the
// graphics family) at priority 1.0 — the only queue the M2
// session leg has named a use for. `blockers` is every reason
// creation must not be attempted; empty = ready.
struct VulkanDeviceCreateInputs {
    int32_t graphics_queue_family = kNoQueueFamily;
    uint32_t queue_count = 1;
    float queue_priority = 1.0f;
    std::vector<std::string> device_extensions;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the inputs from a plan, the selected device (nullptr
// = none selected), and the chosen graphics queue family.
// Every fault blocks by name, never guessed past: no selected
// device, no/out-of-range queue family, a chosen family
// without the graphics bit or with zero queues, a plan that
// chose no API version (0.0), a device API below the plan's,
// each missing device extension by name, and an unreported
// extension list while the plan requires some. Fields are
// filled even when blocked, so the caller can log what would
// have been asked; ready() is the only go signal.
VulkanDeviceCreateInputs build_vulkan_device_create_inputs(
    const VulkanSessionPlan& plan,
    const PhysicalDeviceInfo* selected,
    int32_t graphics_queue_family);

// Outcome of one create-and-destroy logical-device probe.
// `attempted` means vkCreateDevice was actually called;
// blocked inputs, an unloadable loader, a failed instance
// creation, and no usable physical device are not attempts
// (each named in blockers/reason). A created device is always
// destroyed before returning (`device_destroyed`), and the
// instance after it — this leg never keeps either.
struct VulkanDeviceCreateProbe {
    bool attempted = false;
    bool device_created = false;
    bool device_destroyed = false;
    // vkGetDeviceQueue(family, 0) answered a non-null queue.
    bool queue_obtained = false;
    // VkResult from vkCreateDevice when attempted.
    bool result_reported = false;
    int32_t result = 0;
    bool instance_created = false;
    bool instance_destroyed = false;
    bool devices_enumerated = false;
    size_t enumerated_device_count = 0;
    // The device selection fed to vkCreateDevice (or that
    // would have been, when create inputs blocked).
    bool device_selected = false;
    std::string selected_device_name;
    int32_t selected_device_type = kPhysicalDeviceTypeOther;
    int32_t graphics_queue_family = kNoQueueFamily;
    // Enabled device extensions (the plan's list) count.
    size_t device_extension_count = 0;
    // Library name that was opened (or would have been).
    std::string loader_name;
    // Blockers that kept creation from being attempted.
    std::vector<std::string> blockers;
    // An observer (below) aborted creation before
    // vkCreateDevice; reason carries its named verdict.
    bool creation_aborted = false;
    // Why the loader/entry points/instance/selection/queue
    // were unusable, or empty.
    std::string reason;
};

// Creates a VkInstance from the plan (tolerating only the
// queue-families blocker, as the M19.9 probe does),
// enumerates and selects a physical device, and — only when
// a device is selected and the create inputs are ready —
// creates a VkDevice on it, obtains queue 0 of the graphics
// family, then destroys device and instance. All entry points
// (the M19.9 six plus vkCreateDevice / vkDestroyDevice /
// vkGetDeviceQueue) resolve before anything is created.
// Blocked inputs return unattempted with their blockers; no
// usable device and a bogus loader are named, not attempted.
// `path` overrides the loader library name (the harness's
// honesty check); empty = vulkan-1.dll / libvulkan.so.1. RAII
// throughout: device dies before instance before library
// close on every path.
VulkanDeviceCreateProbe probe_create_vulkan_device(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path = "");

// Live handles handed to an observer while they exist
// (M19.11: the xrCreateSession leg needs VkInstance +
// VkPhysicalDevice + VkDevice alive together, and the
// runtime graphics-device cross-check needs the VkInstance
// before the VkDevice is created). Handles are opaque void*
// — pass them to the runtime/Vulkan, never dereference.
// `device` is set only in the after-create call.
struct VulkanDeviceLiveHandles {
    void* vk_instance = nullptr;
    void* physical_device = nullptr;
    void* device = nullptr;
    // VkQueue (queue 0 of the graphics family), set only in
    // the after-create call; null when vkGetDeviceQueue
    // answered null (queue_obtained false). M19.16 clear leg
    // submits on it.
    void* queue = nullptr;
    const std::vector<PhysicalDeviceInfo>* devices = nullptr;
    const std::vector<void*>* physical_device_handles = nullptr;
    int32_t selected_index = -1;
    int32_t graphics_queue_family = kNoQueueFamily;
    uint32_t queue_index = 0;
    bool queue_obtained = false;
};

// Observer hooks into probe_create_vulkan_device_observed.
// before_device_create runs after selection + ready create
// inputs, before vkCreateDevice: return empty to proceed, or
// a named reason to abort creation (recorded, not attempted).
// after_device_create runs with the VkDevice alive and queue
// 0 obtained-or-named, before destruction.
struct VulkanDeviceObserver {
    std::function<std::string(const VulkanDeviceLiveHandles&)>
        before_device_create;
    std::function<void(const VulkanDeviceLiveHandles&)>
        after_device_create;
};

// probe_create_vulkan_device with observer hooks (above).
// With an empty observer this is exactly the M19.10 probe.
VulkanDeviceCreateProbe probe_create_vulkan_device_observed(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path, const VulkanDeviceObserver& observer);

// One human line for the mirror status area / console, e.g.
// "Vulkan logical device created and destroyed (probe):
// <name> (discrete GPU, graphics queue family 0, 2 device
// extensions, queue obtained)", "Vulkan logical device not
// attempted: <first blocker> (+N more)", "Vulkan logical
// device creation failed: vkCreateDevice
// VK_ERROR_DEVICE_LOST (-4)", or "Vulkan logical device:
// none of 1 device usable: <first rejection reason>".
std::string vulkan_device_create_summary(
    const VulkanDeviceCreateProbe& probe);

}  // namespace lpoculus
