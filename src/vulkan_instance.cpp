#include "linkpoint_oculus/vulkan_instance.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace lpoculus {
namespace {

constexpr int32_t kVkSuccess = 0;

// Opaque VkInstance handle; only ever passed back to
// vkDestroyInstance, never dereferenced here.
using VkInstanceHandle = void*;
using CreateInstanceFn = int32_t (*)(const VkInstanceCreateInfoMirror*,
                                     const void*, VkInstanceHandle*);
using DestroyInstanceFn = void (*)(VkInstanceHandle, const void*);

// Same dynamic-loading shape as vulkan_loader_probe.cpp (kept
// local to each module, the base_bridge pattern, so neither
// probe owns the other's handle lifetime).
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
    bool destroyed = false;
    ~InstanceGuard() {
        if (instance && destroy) {
            destroy(instance, nullptr);
            destroyed = true;
        }
    }
};

}  // namespace

std::string vk_result_name(int32_t result) {
    switch (result) {
        case 0: return "VK_SUCCESS";
        case 1: return "VK_NOT_READY";
        case 2: return "VK_TIMEOUT";
        case 3: return "VK_EVENT_SET";
        case 4: return "VK_EVENT_RESET";
        case 5: return "VK_INCOMPLETE";
        case -1: return "VK_ERROR_OUT_OF_HOST_MEMORY";
        case -2: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
        case -3: return "VK_ERROR_INITIALIZATION_FAILED";
        case -4: return "VK_ERROR_DEVICE_LOST";
        case -5: return "VK_ERROR_MEMORY_MAP_FAILED";
        case -6: return "VK_ERROR_LAYER_NOT_PRESENT";
        case -7: return "VK_ERROR_EXTENSION_NOT_PRESENT";
        case -8: return "VK_ERROR_FEATURE_NOT_PRESENT";
        case -9: return "VK_ERROR_INCOMPATIBLE_DRIVER";
        case -10: return "VK_ERROR_TOO_MANY_OBJECTS";
        case -11: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
        case -12: return "VK_ERROR_FRAGMENTED_POOL";
        case -13: return "VK_ERROR_UNKNOWN";
        default: return "VK_RESULT_" + std::to_string(result);
    }
}

VulkanInstanceInputs build_vulkan_instance_inputs(
    const VulkanSessionPlan& plan,
    const std::vector<std::string>& loader_blockers) {
    VulkanInstanceInputs inputs;
    inputs.application_name = kVulkanApplicationName;
    inputs.application_version = pack_vulkan_api_version(0, 1, 0);
    inputs.engine_name = kVulkanEngineName;
    inputs.engine_version = pack_vulkan_api_version(0, 1, 0);
    inputs.api_major = plan.api_major;
    inputs.api_minor = plan.api_minor;
    inputs.api_version =
        pack_vulkan_api_version(plan.api_major, plan.api_minor);
    inputs.instance_extensions = plan.instance_extensions;
    for (const std::string& blocker : plan.blockers)
        inputs.blockers.push_back("session plan blocked: " + blocker);
    if (plan.api_major == 0)
        inputs.blockers.push_back(
            "session plan chose no Vulkan API version (0.0)");
    for (const std::string& blocker : loader_blockers)
        inputs.blockers.push_back(blocker);
    return inputs;
}

VulkanInstanceInputs build_vulkan_instance_inputs(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader) {
    return build_vulkan_instance_inputs(
        plan, evaluate_plan_against_loader(plan, loader));
}

VulkanInstanceProbe probe_create_vulkan_instance(
    const VulkanInstanceInputs& inputs, const std::string& path) {
    VulkanInstanceProbe probe;
#if defined(_WIN32)
    probe.loader_name = path.empty() ? "vulkan-1.dll" : path;
#else
    probe.loader_name = path.empty() ? "libvulkan.so.1" : path;
#endif
    probe.api_major = inputs.api_major;
    probe.api_minor = inputs.api_minor;
    probe.instance_extension_count = inputs.instance_extensions.size();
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
    const auto create_instance = reinterpret_cast<CreateInstanceFn>(
        resolve(library.handle, "vkCreateInstance"));
    if (!create_instance) {
        probe.reason = probe.loader_name +
                       " does not export vkCreateInstance";
        return probe;
    }
    const auto destroy_instance = reinterpret_cast<DestroyInstanceFn>(
        resolve(library.handle, "vkDestroyInstance"));
    if (!destroy_instance) {
        // Never create what we cannot destroy.
        probe.reason = probe.loader_name +
                       " does not export vkDestroyInstance";
        return probe;
    }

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

    InstanceGuard guard;
    guard.destroy = destroy_instance;
    probe.attempted = true;
    probe.result = create_instance(&create_info, nullptr,
                                   &guard.instance);
    probe.result_reported = true;
    if (probe.result == kVkSuccess && guard.instance) {
        probe.created = true;
        // Probe leg: destroy now, explicitly, so `destroyed`
        // is observed rather than inferred from scope exit.
        // The guard then sees a null instance and stays out.
        destroy_instance(guard.instance, nullptr);
        guard.instance = nullptr;
        probe.destroyed = true;
    } else if (guard.instance) {
        // A loader that hands back a handle alongside a
        // failure code still gets it destroyed by the guard
        // at scope exit; created stays false — the result
        // code is the verdict.
        probe.reason = "vkCreateInstance returned " +
                       vk_result_name(probe.result) + " (" +
                       std::to_string(probe.result) +
                       ") with a non-null instance handle";
    }
    return probe;
}

VulkanInstanceProbe probe_create_vulkan_instance(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader,
    const std::string& path) {
    return probe_create_vulkan_instance(
        build_vulkan_instance_inputs(plan, loader), path);
}

std::string vulkan_instance_summary(const VulkanInstanceProbe& probe) {
    if (probe.created && probe.destroyed)
        return "Vulkan instance created and destroyed (probe): API " +
               std::to_string(probe.api_major) + "." +
               std::to_string(probe.api_minor) + ", " +
               std::to_string(probe.instance_extension_count) +
               " instance extensions";
    if (probe.attempted)
        return "Vulkan instance creation failed: " +
               vk_result_name(probe.result) + " (" +
               std::to_string(probe.result) + ")";
    if (!probe.blockers.empty()) {
        std::string out =
            "Vulkan instance not attempted: " + probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    return "Vulkan instance not attempted: " +
           (probe.reason.empty() ? probe.loader_name + " unavailable"
                                 : probe.reason);
}

}  // namespace lpoculus
