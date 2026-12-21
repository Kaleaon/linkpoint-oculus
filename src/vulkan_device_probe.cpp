#include "linkpoint_oculus/vulkan_device_probe.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <utility>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace lpoculus {
namespace {

constexpr int32_t kVkSuccess = 0;
constexpr int32_t kVkIncomplete = 5;

// Bounds, the M19.5/M19.7 pattern: a machine reporting more
// than this is malfunctioning, not generous. Devices past the
// bound are named via device_list_truncated, never silently
// dropped from the verdict.
constexpr uint32_t kMaxPhysicalDevices = 16;
constexpr uint32_t kMaxQueueFamilies = 64;
constexpr uint32_t kMaxDeviceExtensions = 1024;

// The plan blocker this probe exists to answer; matched by
// prefix so its parenthetical can grow without breaking the
// filter. Spelled in vulkan_session_plan.cpp.
constexpr const char* kQueueFamiliesNotReportedPrefix =
    "queue families not reported";

// VkQueueFamilyProperties, spelled locally so this file needs
// no Vulkan headers: queueFlags, queueCount,
// timestampValidBits, minImageTransferGranularity (VkExtent3D).
struct VkQueueFamilyPropertiesMirror {
    uint32_t queue_flags;
    uint32_t queue_count;
    uint32_t timestamp_valid_bits;
    uint32_t min_image_transfer_granularity[3];
};
static_assert(sizeof(VkQueueFamilyPropertiesMirror) == 24,
              "VkQueueFamilyProperties ABI is 6 x uint32_t");

// VkExtensionProperties, same spelling as
// vulkan_loader_probe.cpp: char[256] + uint32_t.
struct VkExtensionPropertiesMirror {
    char extension_name[256];
    uint32_t spec_version;
};
static_assert(sizeof(VkExtensionPropertiesMirror) == 260,
              "VkExtensionProperties ABI is 256 + 4 bytes");

// Head of VkPhysicalDeviceProperties — the only fields
// selection reads. The full struct (limits +
// sparseProperties) is ~824 bytes of fixed ABI; the probe
// hands the driver a zeroed 1024-byte buffer, larger than the
// struct it writes, and reads this head back out of it. The
// struct cannot grow (new properties arrive via pNext
// structs), so the buffer stays safely oversized.
struct VkPhysicalDevicePropertiesHeadMirror {
    uint32_t api_version;     // offset 0
    uint32_t driver_version;  // offset 4
    uint32_t vendor_id;       // offset 8
    uint32_t device_id;       // offset 12
    int32_t device_type;      // offset 16
    char device_name[256];    // offset 20
};
static_assert(offsetof(VkPhysicalDevicePropertiesHeadMirror,
                       api_version) == 0 &&
                  offsetof(VkPhysicalDevicePropertiesHeadMirror,
                           vendor_id) == 8 &&
                  offsetof(VkPhysicalDevicePropertiesHeadMirror,
                           device_type) == 16 &&
                  offsetof(VkPhysicalDevicePropertiesHeadMirror,
                           device_name) == 20 &&
                  sizeof(VkPhysicalDevicePropertiesHeadMirror) == 276,
              "VkPhysicalDeviceProperties head offsets per spec");
constexpr size_t kPhysicalDevicePropertiesBufferSize = 1024;

// Opaque handles; only ever passed back to the loader, never
// dereferenced here.
using VkInstanceHandle = void*;
using VkPhysicalDeviceHandle = void*;
using CreateInstanceFn = int32_t (*)(const VkInstanceCreateInfoMirror*,
                                     const void*, VkInstanceHandle*);
using DestroyInstanceFn = void (*)(VkInstanceHandle, const void*);
using EnumeratePhysicalDevicesFn =
    int32_t (*)(VkInstanceHandle, uint32_t*, VkPhysicalDeviceHandle*);
using GetPhysicalDevicePropertiesFn =
    void (*)(VkPhysicalDeviceHandle, void*);
using GetPhysicalDeviceQueueFamilyPropertiesFn =
    void (*)(VkPhysicalDeviceHandle, uint32_t*,
             VkQueueFamilyPropertiesMirror*);
using EnumerateDeviceExtensionPropertiesFn =
    int32_t (*)(VkPhysicalDeviceHandle, const char*, uint32_t*,
                VkExtensionPropertiesMirror*);
using VkDeviceHandle = void*;
using VkQueueHandle = void*;
using CreateDeviceFn = int32_t (*)(VkPhysicalDeviceHandle,
                                   const VkDeviceCreateInfoMirror*,
                                   const void*, VkDeviceHandle*);
using DestroyDeviceFn = void (*)(VkDeviceHandle, const void*);
using GetDeviceQueueFn = void (*)(VkDeviceHandle, uint32_t,
                                  uint32_t, VkQueueHandle*);

// Same dynamic-loading shape as vulkan_loader_probe.cpp /
// vulkan_instance.cpp (kept local to each module, the
// base_bridge pattern, so no probe owns another's handle
// lifetime).
void* open_library(const std::string& path, std::string* error) {
#if defined(_WIN32)
    const std::wstring wpath(path.begin(), path.end());
    HMODULE h = LoadLibraryW(wpath.c_str());
    if (!h && error) *error = "LoadLibrary(" + path + ") failed";
    return static_cast<void*>(h);
#else
    void* h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h && error) {
        const char* dl = dlerror();  // call once — a second returns NULL
        *error = dl ? dl : "dlopen(" + path + ") failed";
    }
    return h;
#endif
}

void* resolve(void* handle, const char* name) {
#if defined(_WIN32)
    return reinterpret_cast<void*>(
        GetProcAddress(static_cast<HMODULE>(handle), name));
#else
    return dlsym(handle, name);
#endif
}

void close_library(void* handle) {
#if defined(_WIN32)
    if (handle) FreeLibrary(static_cast<HMODULE>(handle));
#else
    if (handle) dlclose(handle);
#endif
}

// Owns the loader handle for the probe's duration; the
// instance guard below is declared after it so destruction
// order destroys the instance before closing the library.
struct LibraryGuard {
    void* handle = nullptr;
    ~LibraryGuard() { close_library(handle); }
};

struct InstanceGuard {
    DestroyInstanceFn destroy = nullptr;
    VkInstanceHandle instance = nullptr;
    ~InstanceGuard() {
        if (instance && destroy) destroy(instance, nullptr);
    }
};

// Declared after the instance guard at its use site so
// destruction order destroys the device before the instance.
struct DeviceGuard {
    DestroyDeviceFn destroy = nullptr;
    VkDeviceHandle device = nullptr;
    ~DeviceGuard() {
        if (device && destroy) destroy(device, nullptr);
    }
};

// Bounded NUL-terminated read out of a fixed Vulkan name
// array — a malformed name must not walk off the struct.
std::string bounded_name(const char* text, size_t capacity) {
    size_t len = 0;
    while (len < capacity && text[len] != '\0') ++len;
    return std::string(text, len);
}

// Preference rank among usable devices; lower wins. Unknown
// types rank with "other", last — reported exactly, preferred
// never.
int device_type_rank(int32_t device_type) {
    switch (device_type) {
        case kPhysicalDeviceTypeDiscreteGpu: return 0;
        case kPhysicalDeviceTypeIntegratedGpu: return 1;
        case kPhysicalDeviceTypeVirtualGpu: return 2;
        case kPhysicalDeviceTypeCpu: return 3;
        default: return 4;
    }
}


// Every entry point either probe needs, resolved up front:
// never create what cannot be destroyed or enumerated. The
// logical-device probe additionally requires the vkCreateDevice
// trio; the physical-device probe does not, so a loader
// missing only those still enumerates exactly as M19.9 did.
struct EntryPoints {
    CreateInstanceFn create_instance = nullptr;
    DestroyInstanceFn destroy_instance = nullptr;
    EnumeratePhysicalDevicesFn enumerate_devices = nullptr;
    GetPhysicalDevicePropertiesFn get_properties = nullptr;
    GetPhysicalDeviceQueueFamilyPropertiesFn get_queue_families =
        nullptr;
    EnumerateDeviceExtensionPropertiesFn
        enumerate_device_extensions = nullptr;
    CreateDeviceFn create_device = nullptr;
    DestroyDeviceFn destroy_device = nullptr;
    GetDeviceQueueFn get_device_queue = nullptr;
};

// Resolves the required entry points; on the first missing
// one returns false and names it in *missing (resolution
// order is the M19.9 six, then the device trio).
bool resolve_entry_points(void* library, bool need_device,
                          EntryPoints* out, const char** missing) {
    out->create_instance = reinterpret_cast<CreateInstanceFn>(
        resolve(library, "vkCreateInstance"));
    out->destroy_instance = reinterpret_cast<DestroyInstanceFn>(
        resolve(library, "vkDestroyInstance"));
    out->enumerate_devices =
        reinterpret_cast<EnumeratePhysicalDevicesFn>(
            resolve(library, "vkEnumeratePhysicalDevices"));
    out->get_properties =
        reinterpret_cast<GetPhysicalDevicePropertiesFn>(
            resolve(library, "vkGetPhysicalDeviceProperties"));
    out->get_queue_families =
        reinterpret_cast<GetPhysicalDeviceQueueFamilyPropertiesFn>(
            resolve(library,
                    "vkGetPhysicalDeviceQueueFamilyProperties"));
    out->enumerate_device_extensions =
        reinterpret_cast<EnumerateDeviceExtensionPropertiesFn>(
            resolve(library,
                    "vkEnumerateDeviceExtensionProperties"));
    if (need_device) {
        out->create_device = reinterpret_cast<CreateDeviceFn>(
            resolve(library, "vkCreateDevice"));
        out->destroy_device = reinterpret_cast<DestroyDeviceFn>(
            resolve(library, "vkDestroyDevice"));
        out->get_device_queue = reinterpret_cast<GetDeviceQueueFn>(
            resolve(library, "vkGetDeviceQueue"));
    }
    const struct {
        const char* name;
        const void* fn;
    } required[] = {
        {"vkCreateInstance",
         reinterpret_cast<const void*>(out->create_instance)},
        {"vkDestroyInstance",
         reinterpret_cast<const void*>(out->destroy_instance)},
        {"vkEnumeratePhysicalDevices",
         reinterpret_cast<const void*>(out->enumerate_devices)},
        {"vkGetPhysicalDeviceProperties",
         reinterpret_cast<const void*>(out->get_properties)},
        {"vkGetPhysicalDeviceQueueFamilyProperties",
         reinterpret_cast<const void*>(out->get_queue_families)},
        {"vkEnumerateDeviceExtensionProperties",
         reinterpret_cast<const void*>(
             out->enumerate_device_extensions)},
        {"vkCreateDevice",
         reinterpret_cast<const void*>(out->create_device)},
        {"vkDestroyDevice",
         reinterpret_cast<const void*>(out->destroy_device)},
        {"vkGetDeviceQueue",
         reinterpret_cast<const void*>(out->get_device_queue)},
    };
    const size_t required_count = need_device ? 9 : 6;
    for (size_t i = 0; i < required_count; ++i) {
        if (!required[i].fn) {
            *missing = required[i].name;
            return false;
        }
    }
    return true;
}

// vkCreateInstance from ready inputs; the caller owns the
// handle (and its guard) either way.
int32_t create_instance_from_inputs(const VulkanInstanceInputs& inputs,
                                    CreateInstanceFn create_instance,
                                    VkInstanceHandle* instance) {
    VkApplicationInfoMirror app_info;
    app_info.p_application_name = inputs.application_name.c_str();
    app_info.application_version = inputs.application_version;
    app_info.p_engine_name = inputs.engine_name.c_str();
    app_info.engine_version = inputs.engine_version;
    app_info.api_version = inputs.api_version;

    std::vector<const char*> extension_names;
    extension_names.reserve(inputs.instance_extensions.size());
    for (const std::string& name : inputs.instance_extensions)
        extension_names.push_back(name.c_str());

    VkInstanceCreateInfoMirror create_info;
    create_info.p_application_info = &app_info;
    create_info.enabled_extension_count =
        static_cast<uint32_t>(extension_names.size());
    create_info.pp_enabled_extension_names =
        extension_names.empty() ? nullptr : extension_names.data();
    return create_instance(&create_info, nullptr, instance);
}

// One enumeration pass over a created instance: handles stay
// parallel to devices (the logical-device probe creates on
// the selected handle; the physical-device probe ignores
// them). Bounded everywhere, truncation named.
struct EnumeratedDevices {
    bool enumerated = false;
    bool truncated = false;
    std::vector<VkPhysicalDeviceHandle> handles;
    std::vector<PhysicalDeviceInfo> devices;
    std::string reason;
};

EnumeratedDevices enumerate_physical_devices(
    VkInstanceHandle instance, const EntryPoints& entry) {
    EnumeratedDevices out;
    // Enumerate devices, two-call with a bounded retry (the
    // count can grow between calls: VK_INCOMPLETE).
    std::vector<VkPhysicalDeviceHandle> handles;
    for (int attempt = 0; attempt < 4; ++attempt) {
        uint32_t count = 0;
        const int32_t count_rc =
            entry.enumerate_devices(instance, &count, nullptr);
        if (count_rc != kVkSuccess) {
            out.reason = "vkEnumeratePhysicalDevices failed: " +
                         vk_result_name(count_rc) + " (" +
                         std::to_string(count_rc) + ")";
            break;
        }
        out.truncated = count > kMaxPhysicalDevices;
        if (out.truncated) count = kMaxPhysicalDevices;
        handles.assign(count, nullptr);
        uint32_t filled = count;
        const int32_t rc = entry.enumerate_devices(
            instance, &filled,
            handles.empty() ? nullptr : handles.data());
        if (rc == kVkIncomplete && attempt < 3 && !out.truncated)
            continue;
        if (rc != kVkSuccess && rc != kVkIncomplete) {
            out.reason = "vkEnumeratePhysicalDevices failed: " +
                         vk_result_name(rc) + " (" +
                         std::to_string(rc) + ")";
            handles.clear();
            break;
        }
        if (filled > count) filled = count;
        handles.resize(filled);
        out.enumerated = true;
        break;
    }
    if (!out.enumerated) return out;
    out.handles = handles;

    for (VkPhysicalDeviceHandle handle : handles) {
        PhysicalDeviceInfo device;
        alignas(8) unsigned char buffer
            [kPhysicalDevicePropertiesBufferSize] = {};
        entry.get_properties(handle, buffer);
        VkPhysicalDevicePropertiesHeadMirror head;
        std::memcpy(&head, buffer, sizeof(head));
        // VK_API_VERSION packing, as the loader probe unpacks
        // it: variant(3) | major(7) | minor(10) | patch(12).
        device.api_major = (head.api_version >> 22) & 0x7F;
        device.api_minor = (head.api_version >> 12) & 0x3FF;
        device.vendor_id = head.vendor_id;
        device.device_id = head.device_id;
        device.device_type = head.device_type;
        device.name = bounded_name(head.device_name, 256);

        uint32_t family_count = 0;
        entry.get_queue_families(handle, &family_count, nullptr);
        if (family_count > kMaxQueueFamilies)
            family_count = kMaxQueueFamilies;
        std::vector<VkQueueFamilyPropertiesMirror> families(
            family_count);
        uint32_t families_filled = family_count;
        entry.get_queue_families(
            handle, &families_filled,
            families.empty() ? nullptr : families.data());
        if (families_filled > family_count)
            families_filled = family_count;
        for (uint32_t i = 0; i < families_filled; ++i)
            device.queue_families.push_back(
                {families[i].queue_flags, families[i].queue_count});

        for (int attempt = 0; attempt < 4; ++attempt) {
            uint32_t count = 0;
            if (entry.enumerate_device_extensions(
                    handle, nullptr, &count, nullptr) != kVkSuccess)
                break;
            if (count > kMaxDeviceExtensions)
                count = kMaxDeviceExtensions;
            std::vector<VkExtensionPropertiesMirror> props(count);
            uint32_t filled = count;
            const int32_t rc = entry.enumerate_device_extensions(
                handle, nullptr, &filled,
                props.empty() ? nullptr : props.data());
            if (rc == kVkIncomplete && attempt < 3) continue;
            if (rc != kVkSuccess && rc != kVkIncomplete) break;
            if (filled > count) filled = count;
            device.device_extensions.clear();
            for (uint32_t i = 0; i < filled; ++i) {
                const std::string name =
                    bounded_name(props[i].extension_name, 256);
                if (!name.empty())
                    device.device_extensions.push_back(name);
            }
            device.extensions_reported = true;
            break;
        }
        out.devices.push_back(std::move(device));
    }
    return out;
}

// The API-version and device-extension rejection reasons
// selection and the create-inputs builder share verbatim, so
// the two legs can never disagree about why a device is
// unusable. Queue reasons differ (selection chooses a family;
// the builder validates the chosen one) and stay with their
// callers.
void append_api_reasons(const VulkanSessionPlan& plan,
                        const PhysicalDeviceInfo& device,
                        std::vector<std::string>* reasons) {
    if (plan.api_major == 0) {
        reasons->push_back(
            "session plan chose no Vulkan API version (0.0)");
    } else if (device.api_major < plan.api_major ||
               (device.api_major == plan.api_major &&
                device.api_minor < plan.api_minor)) {
        reasons->push_back(
            "device API " + std::to_string(device.api_major) + "." +
            std::to_string(device.api_minor) +
            " is below the plan's requested " +
            std::to_string(plan.api_major) + "." +
            std::to_string(plan.api_minor));
    }
}

void append_extension_reasons(
    const VulkanSessionPlan& plan, const PhysicalDeviceInfo& device,
    std::vector<std::string>* reasons) {
    if (!device.extensions_reported) {
        // Unreported cannot verify a required extension; with
        // none required there is nothing to verify.
        if (!plan.device_extensions.empty())
            reasons->push_back(
                "device extensions unreported (cannot verify " +
                std::to_string(plan.device_extensions.size()) +
                " required)");
    } else {
        for (const std::string& name : plan.device_extensions) {
            if (std::find(device.device_extensions.begin(),
                          device.device_extensions.end(),
                          name) == device.device_extensions.end())
                reasons->push_back("missing device extension " +
                                   name);
        }
    }
}

}  // namespace

std::string vulkan_physical_device_type_name(int32_t device_type) {
    switch (device_type) {
        case kPhysicalDeviceTypeOther: return "other";
        case kPhysicalDeviceTypeIntegratedGpu: return "integrated GPU";
        case kPhysicalDeviceTypeDiscreteGpu: return "discrete GPU";
        case kPhysicalDeviceTypeVirtualGpu: return "virtual GPU";
        case kPhysicalDeviceTypeCpu: return "CPU";
        default: return "type " + std::to_string(device_type);
    }
}

VulkanDeviceSelection select_vulkan_physical_device(
    const VulkanSessionPlan& plan,
    const std::vector<PhysicalDeviceInfo>& devices) {
    VulkanDeviceSelection selection;
    selection.rejection_reasons.assign(devices.size(), {});
    int best_rank = 0;
    for (size_t i = 0; i < devices.size(); ++i) {
        const PhysicalDeviceInfo& device = devices[i];
        std::vector<std::string>& reasons =
            selection.rejection_reasons[i];
        append_api_reasons(plan, device, &reasons);
        const int32_t queue_family =
            choose_graphics_queue_family(device.queue_families);
        if (queue_family == kNoQueueFamily) {
            reasons.push_back(
                device.queue_families.empty()
                    ? "no queue families reported"
                    : "no graphics queue family among " +
                          std::to_string(device.queue_families.size()) +
                          " reported families");
        }
        append_extension_reasons(plan, device, &reasons);
        if (!reasons.empty()) continue;
        const int rank = device_type_rank(device.device_type);
        if (selection.selected_index < 0 || rank < best_rank) {
            selection.selected_index = static_cast<int32_t>(i);
            selection.graphics_queue_family = queue_family;
            best_rank = rank;
        }
    }
    return selection;
}

VulkanInstanceInputs build_vulkan_instance_inputs_for_device_probe(
    const VulkanSessionPlan& plan,
    const std::vector<std::string>& loader_blockers) {
    VulkanSessionPlan filtered = plan;
    const std::string prefix = kQueueFamiliesNotReportedPrefix;
    filtered.blockers.erase(
        std::remove_if(filtered.blockers.begin(),
                       filtered.blockers.end(),
                       [&prefix](const std::string& blocker) {
                           return blocker.compare(0, prefix.size(),
                                                  prefix) == 0;
                       }),
        filtered.blockers.end());
    return build_vulkan_instance_inputs(filtered, loader_blockers);
}

VulkanInstanceInputs build_vulkan_instance_inputs_for_device_probe(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader) {
    return build_vulkan_instance_inputs_for_device_probe(
        plan, evaluate_plan_against_loader(plan, loader));
}

VulkanDeviceProbe probe_vulkan_physical_devices(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path) {
    VulkanDeviceProbe probe;
#if defined(_WIN32)
    probe.loader_name = path.empty() ? "vulkan-1.dll" : path;
#else
    probe.loader_name = path.empty() ? "libvulkan.so.1" : path;
#endif
    const VulkanInstanceInputs inputs =
        build_vulkan_instance_inputs_for_device_probe(plan, loader);
    if (!inputs.ready()) {
        probe.blockers = inputs.blockers;
        return probe;
    }

    LibraryGuard library;
    std::string error;
    library.handle = open_library(probe.loader_name, &error);
    if (!library.handle) {
        probe.reason = error;
        return probe;
    }
    // Resolve everything before creating anything: never
    // create an instance we cannot destroy or enumerate.
    EntryPoints entry;
    const char* missing = nullptr;
    if (!resolve_entry_points(library.handle, false, &entry,
                              &missing)) {
        probe.reason =
            probe.loader_name + " does not export " + missing;
        return probe;
    }

    InstanceGuard guard;
    guard.destroy = entry.destroy_instance;
    probe.attempted = true;
    probe.result = create_instance_from_inputs(
        inputs, entry.create_instance, &guard.instance);
    probe.result_reported = true;
    if (probe.result != kVkSuccess || !guard.instance) {
        if (probe.result == kVkSuccess)
            probe.reason =
                "vkCreateInstance returned VK_SUCCESS with a null "
                "instance handle";
        // A non-null handle alongside a failure code is still
        // destroyed by the guard at scope exit; created stays
        // false — the result code is the verdict.
        return probe;
    }
    probe.instance_created = true;

    EnumeratedDevices enumerated =
        enumerate_physical_devices(guard.instance, entry);
    probe.devices_enumerated = enumerated.enumerated;
    probe.device_list_truncated = enumerated.truncated;
    probe.reason = enumerated.reason;
    if (enumerated.enumerated) {
        probe.devices = std::move(enumerated.devices);
        const VulkanDeviceSelection selection =
            select_vulkan_physical_device(plan, probe.devices);
        probe.selected_index = selection.selected_index;
        probe.graphics_queue_family = selection.graphics_queue_family;
        probe.rejection_reasons = selection.rejection_reasons;
        if (probe.devices.empty())
            probe.reason =
                "vkEnumeratePhysicalDevices reported zero physical "
                "devices";
    }

    // Probe leg: destroy now, explicitly, so
    // instance_destroyed is observed rather than inferred from
    // scope exit. The guard then sees a null instance.
    entry.destroy_instance(guard.instance, nullptr);
    guard.instance = nullptr;
    probe.instance_destroyed = true;
    return probe;
}

std::string vulkan_device_summary(const VulkanDeviceProbe& probe) {
    if (probe.selected_index >= 0 &&
        static_cast<size_t>(probe.selected_index) <
            probe.devices.size()) {
        const PhysicalDeviceInfo& device =
            probe.devices[probe.selected_index];
        return "Vulkan physical device selected: " +
               (device.name.empty() ? std::string("(unnamed)")
                                    : device.name) +
               " (" +
               vulkan_physical_device_type_name(device.device_type) +
               ", API " + std::to_string(device.api_major) + "." +
               std::to_string(device.api_minor) +
               ", graphics queue family " +
               std::to_string(probe.graphics_queue_family) +
               ") among " + std::to_string(probe.devices.size()) +
               (probe.devices.size() == 1 ? " device" : " devices");
    }
    if (probe.devices_enumerated && !probe.devices.empty()) {
        std::string out = "Vulkan physical device: none of " +
                          std::to_string(probe.devices.size()) +
                          (probe.devices.size() == 1 ? " device"
                                                     : " devices") +
                          " usable";
        for (const std::vector<std::string>& reasons :
             probe.rejection_reasons) {
            if (!reasons.empty()) {
                out += ": " + reasons[0];
                break;
            }
        }
        return out;
    }
    if (probe.devices_enumerated)
        return "Vulkan physical device: none found (" +
               (probe.reason.empty()
                    ? std::string("zero physical devices reported")
                    : probe.reason) +
               ")";
    if (probe.attempted && probe.instance_created)
        return "Vulkan physical device probe failed: " +
               (probe.reason.empty()
                    ? std::string("device enumeration failed")
                    : probe.reason);
    if (probe.attempted)
        return "Vulkan physical device probe failed: "
               "vkCreateInstance " +
               vk_result_name(probe.result) + " (" +
               std::to_string(probe.result) + ")" +
               (probe.reason.empty() ? "" : ": " + probe.reason);
    if (!probe.blockers.empty()) {
        std::string out =
            "Vulkan physical device not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    return "Vulkan physical device not attempted: " +
           (probe.reason.empty() ? probe.loader_name + " unavailable"
                                 : probe.reason);
}


VulkanDeviceCreateInputs build_vulkan_device_create_inputs(
    const VulkanSessionPlan& plan,
    const PhysicalDeviceInfo* selected,
    int32_t graphics_queue_family) {
    VulkanDeviceCreateInputs inputs;
    inputs.graphics_queue_family = graphics_queue_family;
    inputs.device_extensions = plan.device_extensions;
    if (!selected) {
        if (plan.api_major == 0)
            inputs.blockers.push_back(
                "session plan chose no Vulkan API version (0.0)");
        inputs.blockers.push_back("no physical device selected");
        if (graphics_queue_family == kNoQueueFamily)
            inputs.blockers.push_back(
                "no graphics queue family selected");
        return inputs;
    }
    append_api_reasons(plan, *selected, &inputs.blockers);
    if (graphics_queue_family == kNoQueueFamily) {
        inputs.blockers.push_back(
            "no graphics queue family selected");
    } else if (graphics_queue_family < 0 ||
               static_cast<size_t>(graphics_queue_family) >=
                   selected->queue_families.size()) {
        inputs.blockers.push_back(
            "graphics queue family " +
            std::to_string(graphics_queue_family) +
            " out of range for " +
            std::to_string(selected->queue_families.size()) +
            " reported families");
    } else {
        const QueueFamilyInfo& family =
            selected->queue_families[graphics_queue_family];
        if ((family.queue_flags & kQueueGraphicsBit) == 0)
            inputs.blockers.push_back(
                "queue family " +
                std::to_string(graphics_queue_family) +
                " lacks VK_QUEUE_GRAPHICS_BIT");
        if (family.queue_count == 0)
            inputs.blockers.push_back(
                "queue family " +
                std::to_string(graphics_queue_family) +
                " reports zero queues");
    }
    append_extension_reasons(plan, *selected, &inputs.blockers);
    return inputs;
}

VulkanDeviceCreateProbe probe_create_vulkan_device(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path) {
    return probe_create_vulkan_device_observed(plan, loader, path,
                                               VulkanDeviceObserver{});
}

VulkanDeviceCreateProbe probe_create_vulkan_device_observed(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path, const VulkanDeviceObserver& observer) {
    VulkanDeviceCreateProbe probe;
#if defined(_WIN32)
    probe.loader_name = path.empty() ? "vulkan-1.dll" : path;
#else
    probe.loader_name = path.empty() ? "libvulkan.so.1" : path;
#endif
    const VulkanInstanceInputs inputs =
        build_vulkan_instance_inputs_for_device_probe(plan, loader);
    if (!inputs.ready()) {
        probe.blockers = inputs.blockers;
        return probe;
    }

    LibraryGuard library;
    std::string error;
    library.handle = open_library(probe.loader_name, &error);
    if (!library.handle) {
        probe.reason = error;
        return probe;
    }
    // Resolve everything — the M19.9 six plus the device trio —
    // before creating anything: never create a device (or an
    // instance) we cannot destroy, nor one whose queue we
    // cannot obtain.
    EntryPoints entry;
    const char* missing = nullptr;
    if (!resolve_entry_points(library.handle, true, &entry,
                              &missing)) {
        probe.reason =
            probe.loader_name + " does not export " + missing;
        return probe;
    }

    InstanceGuard instance_guard;
    instance_guard.destroy = entry.destroy_instance;
    const int32_t instance_result = create_instance_from_inputs(
        inputs, entry.create_instance, &instance_guard.instance);
    if (instance_result != kVkSuccess || !instance_guard.instance) {
        probe.reason =
            instance_result == kVkSuccess
                ? "vkCreateInstance returned VK_SUCCESS with a null "
                  "instance handle"
                : "vkCreateInstance " +
                      vk_result_name(instance_result) + " (" +
                      std::to_string(instance_result) + ")";
        // A non-null handle alongside a failure code is still
        // destroyed by the guard at scope exit; created stays
        // false — the result code is the verdict.
        return probe;
    }
    probe.instance_created = true;
    // Every path past here destroys the instance explicitly so
    // instance_destroyed is observed, not inferred; the guard
    // is the backstop and then sees a null instance.
    const auto destroy_instance = [&]() {
        entry.destroy_instance(instance_guard.instance, nullptr);
        instance_guard.instance = nullptr;
        probe.instance_destroyed = true;
    };

    EnumeratedDevices enumerated =
        enumerate_physical_devices(instance_guard.instance, entry);
    probe.devices_enumerated = enumerated.enumerated;
    probe.enumerated_device_count = enumerated.devices.size();
    if (!enumerated.enumerated) {
        probe.reason = enumerated.reason;
        destroy_instance();
        return probe;
    }
    const VulkanDeviceSelection selection =
        select_vulkan_physical_device(plan, enumerated.devices);
    if (selection.selected_index < 0) {
        if (enumerated.devices.empty()) {
            probe.reason =
                "vkEnumeratePhysicalDevices reported zero physical "
                "devices";
        } else {
            for (const std::vector<std::string>& reasons :
                 selection.rejection_reasons) {
                if (!reasons.empty()) {
                    probe.reason = reasons[0];
                    break;
                }
            }
        }
        destroy_instance();
        return probe;
    }
    const PhysicalDeviceInfo& device =
        enumerated.devices[selection.selected_index];
    probe.device_selected = true;
    probe.selected_device_name = device.name;
    probe.selected_device_type = device.device_type;
    probe.graphics_queue_family = selection.graphics_queue_family;
    probe.device_extension_count = plan.device_extensions.size();

    const VulkanDeviceCreateInputs create_inputs =
        build_vulkan_device_create_inputs(
            plan, &device, selection.graphics_queue_family);
    if (!create_inputs.ready()) {
        probe.blockers = create_inputs.blockers;
        destroy_instance();
        return probe;
    }
    VkPhysicalDeviceHandle physical_device =
        enumerated.handles[selection.selected_index];
    if (!physical_device) {
        probe.reason =
            "selected physical device handle is null "
            "(malformed enumeration)";
        destroy_instance();
        return probe;
    }

    // M19.11 observer: cross-checks that need the VkInstance
    // (xrGetVulkanGraphicsDeviceKHR) run here, before any
    // VkDevice exists on a possibly wrong physical device.
    if (observer.before_device_create) {
        VulkanDeviceLiveHandles handles;
        handles.vk_instance = instance_guard.instance;
        handles.physical_device = physical_device;
        handles.devices = &enumerated.devices;
        handles.physical_device_handles = &enumerated.handles;
        handles.selected_index = selection.selected_index;
        handles.graphics_queue_family =
            selection.graphics_queue_family;
        const std::string abort_reason =
            observer.before_device_create(handles);
        if (!abort_reason.empty()) {
            probe.creation_aborted = true;
            probe.reason = abort_reason;
            destroy_instance();
            return probe;
        }
    }

    const float queue_priority = create_inputs.queue_priority;
    VkDeviceQueueCreateInfoMirror queue_info;
    queue_info.queue_family_index =
        static_cast<uint32_t>(create_inputs.graphics_queue_family);
    queue_info.queue_count = create_inputs.queue_count;
    queue_info.p_queue_priorities = &queue_priority;

    std::vector<const char*> extension_names;
    extension_names.reserve(create_inputs.device_extensions.size());
    for (const std::string& name : create_inputs.device_extensions)
        extension_names.push_back(name.c_str());

    VkDeviceCreateInfoMirror create_info;
    create_info.queue_create_info_count = 1;
    create_info.p_queue_create_infos = &queue_info;
    create_info.enabled_extension_count =
        static_cast<uint32_t>(extension_names.size());
    create_info.pp_enabled_extension_names =
        extension_names.empty() ? nullptr : extension_names.data();
    // enabled_layer_count / pp_enabled_layer_names /
    // p_enabled_features stay at their mirror defaults: no
    // layers, no features requested.

    DeviceGuard device_guard;
    device_guard.destroy = entry.destroy_device;
    probe.attempted = true;
    probe.result = entry.create_device(physical_device, &create_info,
                                       nullptr, &device_guard.device);
    probe.result_reported = true;
    if (probe.result != kVkSuccess || !device_guard.device) {
        if (probe.result == kVkSuccess)
            probe.reason =
                "vkCreateDevice returned VK_SUCCESS with a null "
                "device handle";
        // A non-null handle alongside a failure code is
        // destroyed here, before the instance; created stays
        // false — the result code is the verdict.
        if (device_guard.device) {
            entry.destroy_device(device_guard.device, nullptr);
            device_guard.device = nullptr;
            probe.device_destroyed = true;
        }
        destroy_instance();
        return probe;
    }
    probe.device_created = true;

    VkQueueHandle queue = nullptr;
    entry.get_device_queue(
        device_guard.device,
        static_cast<uint32_t>(create_inputs.graphics_queue_family), 0,
        &queue);
    probe.queue_obtained = queue != nullptr;
    if (!probe.queue_obtained)
        probe.reason =
            "vkGetDeviceQueue returned a null queue handle for "
            "family " +
            std::to_string(create_inputs.graphics_queue_family) +
            " queue 0";

    // M19.11 observer: the session leg creates+destroys its
    // XrSession here, while instance/physical/device are all
    // alive; teardown order stays session, device, instance.
    if (observer.after_device_create) {
        VulkanDeviceLiveHandles handles;
        handles.vk_instance = instance_guard.instance;
        handles.physical_device = physical_device;
        handles.device = device_guard.device;
        handles.queue = queue;
        handles.devices = &enumerated.devices;
        handles.physical_device_handles = &enumerated.handles;
        handles.selected_index = selection.selected_index;
        handles.graphics_queue_family =
            selection.graphics_queue_family;
        handles.queue_obtained = probe.queue_obtained;
        observer.after_device_create(handles);
    }

    // Probe leg: destroy device, then instance, explicitly so
    // both destroyed flags are observed. Guards then see nulls.
    entry.destroy_device(device_guard.device, nullptr);
    device_guard.device = nullptr;
    probe.device_destroyed = true;
    destroy_instance();
    return probe;
}

std::string vulkan_device_create_summary(
    const VulkanDeviceCreateProbe& probe) {
    if (probe.device_created) {
        return "Vulkan logical device created" +
               std::string(probe.device_destroyed
                               ? " and destroyed"
                               : " but not destroyed") +
               " (probe): " +
               (probe.selected_device_name.empty()
                    ? std::string("(unnamed)")
                    : probe.selected_device_name) +
               " (" +
               vulkan_physical_device_type_name(
                   probe.selected_device_type) +
               ", graphics queue family " +
               std::to_string(probe.graphics_queue_family) + ", " +
               std::to_string(probe.device_extension_count) +
               (probe.device_extension_count == 1
                    ? " device extension"
                    : " device extensions") +
               (probe.queue_obtained ? ", queue obtained)"
                                     : ", queue not obtained)");
    }
    if (probe.attempted)
        return "Vulkan logical device creation failed: "
               "vkCreateDevice " +
               vk_result_name(probe.result) + " (" +
               std::to_string(probe.result) + ")" +
               (probe.reason.empty() ? "" : ": " + probe.reason);
    if (!probe.blockers.empty()) {
        std::string out =
            "Vulkan logical device not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (probe.creation_aborted)
        return "Vulkan logical device not attempted: " +
               (probe.reason.empty()
                    ? std::string("observer aborted creation")
                    : probe.reason);
    if (probe.devices_enumerated &&
        probe.enumerated_device_count > 0)
        return "Vulkan logical device: none of " +
               std::to_string(probe.enumerated_device_count) +
               (probe.enumerated_device_count == 1 ? " device"
                                                   : " devices") +
               " usable" +
               (probe.reason.empty() ? "" : ": " + probe.reason);
    if (probe.devices_enumerated)
        return "Vulkan logical device: none found (" +
               (probe.reason.empty()
                    ? std::string("zero physical devices reported")
                    : probe.reason) +
               ")";
    return "Vulkan logical device not attempted: " +
           (probe.reason.empty() ? probe.loader_name + " unavailable"
                                 : probe.reason);
}

}  // namespace lpoculus
