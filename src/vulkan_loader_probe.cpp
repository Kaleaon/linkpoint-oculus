#include "linkpoint_oculus/vulkan_loader_probe.h"

#include <algorithm>
#include <cstring>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace lpoculus {
namespace {

// VkExtensionProperties, spelled locally so this file needs no
// Vulkan headers: char extensionName[VK_MAX_EXTENSION_NAME_SIZE
// = 256]; uint32_t specVersion. The size assert pins the ABI
// the loader writes through.
struct VkExtensionPropertiesMirror {
    char extension_name[256];
    uint32_t spec_version;
};
static_assert(sizeof(VkExtensionPropertiesMirror) == 260,
              "VkExtensionProperties ABI is 256 + 4 bytes");

// VkResult values this probe reads.
constexpr int32_t kVkSuccess = 0;
constexpr int32_t kVkIncomplete = 5;

// A loader reporting more instance extensions than this is
// malfunctioning, not generous; bound the enumeration the way
// M19.5 bounds the runtime's lists.
constexpr uint32_t kMaxInstanceExtensions = 1024;

using EnumerateInstanceVersionFn = int32_t (*)(uint32_t*);
using EnumerateInstanceExtensionPropertiesFn =
    int32_t (*)(const char*, uint32_t*, VkExtensionPropertiesMirror*);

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

}  // namespace

VulkanLoaderProbe probe_vulkan_loader(const std::string& path) {
    VulkanLoaderProbe probe;
#if defined(_WIN32)
    probe.loader_name = path.empty() ? "vulkan-1.dll" : path;
#else
    probe.loader_name = path.empty() ? "libvulkan.so.1" : path;
#endif
    std::string error;
    void* handle = open_library(probe.loader_name, &error);
    if (!handle) {
        probe.reason = error;
        return probe;
    }
    const auto enumerate_extensions =
        reinterpret_cast<EnumerateInstanceExtensionPropertiesFn>(
            resolve(handle, "vkEnumerateInstanceExtensionProperties"));
    if (!enumerate_extensions) {
        probe.reason = probe.loader_name +
                       " does not export "
                       "vkEnumerateInstanceExtensionProperties";
        close_library(handle);
        return probe;
    }
    probe.loader_present = true;

    // Version: absent entry point = pre-1.1 loader = 1.0 by
    // spec, flagged unreported so the distinction survives.
    const auto enumerate_version =
        reinterpret_cast<EnumerateInstanceVersionFn>(
            resolve(handle, "vkEnumerateInstanceVersion"));
    uint32_t packed = 0;
    if (enumerate_version &&
        enumerate_version(&packed) == kVkSuccess && packed != 0) {
        // VK_API_VERSION packing: variant(3) | major(7) |
        // minor(10) | patch(12). Variant is 0 for desktop
        // Vulkan; major/minor/patch are what the plan asks in.
        probe.version_reported = true;
        probe.api_major = (packed >> 22) & 0x7F;
        probe.api_minor = (packed >> 12) & 0x3FF;
        probe.api_patch = packed & 0xFFF;
    } else {
        probe.api_major = 1;
        probe.api_minor = 0;
        probe.api_patch = 0;
    }

    // Instance extensions, two-call with a bounded retry: the
    // count can grow between calls (VK_INCOMPLETE), never
    // shrink the answer into a lie.
    for (int attempt = 0; attempt < 4; ++attempt) {
        uint32_t count = 0;
        if (enumerate_extensions(nullptr, &count, nullptr) !=
            kVkSuccess) {
            break;
        }
        if (count > kMaxInstanceExtensions)
            count = kMaxInstanceExtensions;
        std::vector<VkExtensionPropertiesMirror> props(count);
        uint32_t filled = count;
        const int32_t rc = enumerate_extensions(
            nullptr, &filled, props.empty() ? nullptr : props.data());
        if (rc == kVkIncomplete && attempt < 3) continue;
        if (rc != kVkSuccess && rc != kVkIncomplete) break;
        if (filled > count) filled = count;
        probe.instance_extensions.clear();
        for (uint32_t i = 0; i < filled; ++i) {
            // The loader NUL-terminates within the 256 bytes;
            // bound the read anyway — a malformed name must
            // not walk off the struct.
            size_t len = 0;
            while (len < 256 && props[i].extension_name[len] != '\0')
                ++len;
            if (len > 0)
                probe.instance_extensions.emplace_back(
                    props[i].extension_name, len);
        }
        probe.instance_extensions_reported = true;
        break;
    }
    if (!probe.instance_extensions_reported)
        probe.reason = probe.loader_name +
                       " failed vkEnumerateInstanceExtensionProperties";
    close_library(handle);
    return probe;
}

std::vector<std::string> missing_instance_extensions(
    const VulkanLoaderProbe& loader,
    const std::vector<std::string>& required) {
    std::vector<std::string> missing;
    for (const std::string& name : required) {
        const bool offered =
            loader.instance_extensions_reported &&
            std::find(loader.instance_extensions.begin(),
                      loader.instance_extensions.end(),
                      name) != loader.instance_extensions.end();
        if (!offered) missing.push_back(name);
    }
    return missing;
}

std::vector<std::string> evaluate_plan_against_loader(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader) {
    std::vector<std::string> blockers;
    if (!loader.loader_present) {
        blockers.push_back("no Vulkan loader: " +
                           (loader.reason.empty()
                                ? loader.loader_name + " not found"
                                : loader.reason));
        return blockers;
    }
    if (plan.api_major != 0 &&
        (loader.api_major < plan.api_major ||
         (loader.api_major == plan.api_major &&
          loader.api_minor < plan.api_minor))) {
        blockers.push_back(
            "Vulkan loader API " + std::to_string(loader.api_major) +
            "." + std::to_string(loader.api_minor) +
            " is below the plan's requested " +
            std::to_string(plan.api_major) + "." +
            std::to_string(plan.api_minor));
    }
    if (!loader.instance_extensions_reported) {
        blockers.push_back(
            "Vulkan loader instance extensions unreported: " +
            (loader.reason.empty() ? std::string("enumeration failed")
                                   : loader.reason));
        return blockers;
    }
    for (const std::string& name :
         missing_instance_extensions(loader, plan.instance_extensions))
        blockers.push_back("Vulkan loader does not offer instance "
                           "extension " +
                           name);
    return blockers;
}

std::string vulkan_loader_summary(const VulkanLoaderProbe& loader) {
    if (!loader.loader_present)
        return "Vulkan loader absent: " +
               (loader.reason.empty() ? loader.loader_name + " not found"
                                      : loader.reason);
    std::string out = "Vulkan loader " +
                      std::to_string(loader.api_major) + "." +
                      std::to_string(loader.api_minor) + "." +
                      std::to_string(loader.api_patch);
    if (!loader.version_reported) out += " (pre-1.1, assumed)";
    if (loader.instance_extensions_reported)
        out += ", " +
               std::to_string(loader.instance_extensions.size()) +
               " instance extensions";
    else
        out += ", instance extensions unreported";
    return out;
}

}  // namespace lpoculus
