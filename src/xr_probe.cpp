// xr_probe.cpp — see xr_probe.h. Two builds:
//
//  * LINKPOINT_OCULUS_HAVE_OPENXR: real probe against the OpenXR
//    loader (xrCreateInstance / xrGetSystem / xrGetSystemProperties,
//    plus the M19.3-M19.5 capability enumerations). Windows + Rift is
//    the target. First compiled against the real SDK (1.1.65)
//    Dec 20, 2026 (M19.2): locally on Linux and in CI on
//    windows-latest, where it links the Khronos loader and answers
//    honestly absent on a runner with no runtime.
//    UNVERIFIED-ON-HEADSET until it runs against a Rift runtime.
//  * otherwise: the honest no-runtime stub, same contract as the
//    base seam's lp_xr_probe_no_runtime.
//
// The selection helpers and the capability summary are pure and
// shared by both builds, so the harness pins them with no SDK.
#include "linkpoint_oculus/xr_probe.h"

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#include <cstring>
#endif

namespace lpoculus {

int32_t choose_view_configuration(const int32_t* offered, size_t count) {
    if (!offered) return kNoViewConfig;
    for (size_t i = 0; i < count; ++i) {
        if (offered[i] == kViewConfigPrimaryStereo)
            return kViewConfigPrimaryStereo;
    }
    return kNoViewConfig;
}

int32_t choose_blend_mode(const int32_t* offered, size_t count) {
    if (!offered) return kNoBlendMode;
    for (size_t i = 0; i < count; ++i) {
        if (offered[i] == kBlendModeOpaque) return kBlendModeOpaque;
    }
    return kNoBlendMode;
}

bool probe_supports_stereo(const ProbeResult& probe) {
    return probe.kind == ProbeKind::kPresent &&
           probe.selected_view_configuration == kViewConfigPrimaryStereo &&
           probe.views.size() >= 2;
}

std::string format_xr_version(uint64_t packed) {
    return std::to_string((packed >> 48) & 0xffff) + "." +
           std::to_string((packed >> 32) & 0xffff) + "." +
           std::to_string(packed & 0xffffffffULL);
}

bool probe_vulkan_api_supported(const ProbeResult& probe,
                                uint32_t major, uint32_t minor) {
    if (probe.kind != ProbeKind::kPresent ||
        !probe.vulkan_requirements_reported)
        return false;
    const uint64_t wanted = pack_xr_version(major, minor, 0);
    const uint64_t low = probe.vulkan_min_api_version &
                         ~0xffffffffULL;  // compare major.minor only
    const uint64_t high = probe.vulkan_max_api_version &
                          ~0xffffffffULL;
    return wanted >= low && wanted <= high;
}

std::vector<std::string> parse_vulkan_extension_list(
    const std::string& list) {
    std::vector<std::string> names;
    size_t i = 0;
    while (i < list.size()) {
        while (i < list.size() &&
               (list[i] == ' ' || list[i] == '\t' || list[i] == '\n' ||
                list[i] == '\r'))
            ++i;
        size_t start = i;
        while (i < list.size() && list[i] != ' ' && list[i] != '\t' &&
               list[i] != '\n' && list[i] != '\r')
            ++i;
        if (i > start) {
            std::string name = list.substr(start, i - start);
            if (!vulkan_extension_list_contains(names, name.c_str()))
                names.push_back(name);
        }
    }
    return names;
}

bool vulkan_extension_list_contains(
    const std::vector<std::string>& extensions, const char* name) {
    if (!name || !*name) return false;
    for (const std::string& ext : extensions) {
        if (ext == name) return true;
    }
    return false;
}

bool probe_vulkan_instance_extension_required(const ProbeResult& probe,
                                              const char* name) {
    return probe.kind == ProbeKind::kPresent &&
           probe.vulkan_instance_extensions_reported &&
           vulkan_extension_list_contains(
               probe.vulkan_instance_extensions, name);
}

bool probe_vulkan_device_extension_required(const ProbeResult& probe,
                                            const char* name) {
    return probe.kind == ProbeKind::kPresent &&
           probe.vulkan_device_extensions_reported &&
           vulkan_extension_list_contains(
               probe.vulkan_device_extensions, name);
}

bool probe_ready_for_vulkan_session(const ProbeResult& probe) {
    return probe_supports_stereo(probe) &&
           probe.selected_blend_mode == kBlendModeOpaque &&
           probe.vulkan_enable_supported &&
           probe.vulkan_requirements_reported &&
           probe.vulkan_instance_extensions_reported &&
           probe.vulkan_device_extensions_reported;
}

std::string probe_capability_summary(const ProbeResult& probe) {
    if (probe.kind != ProbeKind::kPresent)
        return "stereo capabilities not probed (no runtime)";
    std::string out;
    if (probe_supports_stereo(probe)) {
        const ProbeViewInfo& eye = probe.views.front();
        out = "stereo, " + std::to_string(probe.views.size()) +
              " views, recommended " +
              std::to_string(eye.recommended_width) + "x" +
              std::to_string(eye.recommended_height) + " per eye";
    } else if (probe.selected_view_configuration ==
               kViewConfigPrimaryStereo) {
        out = "primary-stereo offered but view sizes not reported";
    } else if (!probe.view_configuration_types.empty()) {
        out = "no primary-stereo view configuration offered";
    } else {
        out = "view configurations not reported";
    }
    out += probe.selected_blend_mode == kBlendModeOpaque
               ? ", opaque blend"
               : ", opaque blend not reported";
    out += probe.vulkan_enable_supported
               ? ", XR_KHR_vulkan_enable available"
               : ", XR_KHR_vulkan_enable not reported";
    if (probe.vulkan_requirements_reported) {
        out += ", Vulkan API " +
               format_xr_version(probe.vulkan_min_api_version) + "-" +
               format_xr_version(probe.vulkan_max_api_version);
    } else if (probe.vulkan_enable_supported) {
        out += ", Vulkan requirements not reported";
    }
    if (probe.vulkan_instance_extensions_reported ||
        probe.vulkan_device_extensions_reported) {
        out += ", Vulkan extensions: ";
        out += probe.vulkan_instance_extensions_reported
                   ? std::to_string(
                         probe.vulkan_instance_extensions.size()) +
                         " instance"
                   : "instance not reported";
        out += " / ";
        out += probe.vulkan_device_extensions_reported
                   ? std::to_string(
                         probe.vulkan_device_extensions.size()) +
                         " device"
                   : "device not reported";
        // Names only when short enough for a status line; the
        // full lists live in the probe result for M2 either way.
        std::string names;
        for (const std::string& ext :
             probe.vulkan_instance_extensions)
            names += (names.empty() ? "" : " ") + ext;
        for (const std::string& ext : probe.vulkan_device_extensions)
            names += (names.empty() ? "" : " ") + ext;
        if (!names.empty() && names.size() <= 96)
            out += " (" + names + ")";
    } else if (probe.vulkan_enable_supported) {
        out += ", Vulkan extensions not reported";
    }
    if (!probe.capability_reason.empty())
        out += " (" + probe.capability_reason + ")";
    return out;
}

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

namespace {

// Two-call enumeration helper: ask the count, size the vector,
// fill it. Returns false (leaving `out` empty) on any failure —
// capability reporting degrades, it never fakes a list.
template <typename T, typename Fn>
bool enumerate(Fn&& fn, std::vector<T>* out) {
    uint32_t count = 0;
    if (XR_FAILED(fn(0, &count, nullptr)) || count == 0) return false;
    out->assign(count, T{});
    uint32_t filled = 0;
    if (XR_FAILED(fn(count, &filled, out->data()))) {
        out->clear();
        return false;
    }
    out->resize(filled);
    return filled > 0;
}

// Whether the runtime offers XR_KHR_vulkan_enable, asked before
// instance creation: M19.4 enables it on the probe instance so
// the graphics-requirements call is legal. No runtime (or a
// failed enumeration) answers false — never assumed.
bool vulkan_extension_offered() {
    std::vector<XrExtensionProperties> extensions;
    if (!enumerate<XrExtensionProperties>(
            [](uint32_t capacity, uint32_t* count,
               XrExtensionProperties* props) {
                if (props) {
                    for (uint32_t i = 0; i < capacity; ++i)
                        props[i].type = XR_TYPE_EXTENSION_PROPERTIES;
                }
                return xrEnumerateInstanceExtensionProperties(
                    nullptr, capacity, count, props);
            },
            &extensions))
        return false;
    for (const XrExtensionProperties& ext : extensions) {
        if (std::strcmp(ext.extensionName, "XR_KHR_vulkan_enable") == 0)
            return true;
    }
    return false;
}

// XrGraphicsRequirementsVulkanKHR lives in openxr_platform.h
// behind XR_USE_GRAPHICS_API_VULKAN, which needs the Vulkan
// headers this shell does not carry yet (Filament seam, M2).
// The struct is two XrVersions behind the standard type/next
// header; spelling it here keeps the requirements call usable
// without inventing a Vulkan dependency. Layout verified
// against the pinned 1.1.65 headers (M19.4).
struct GraphicsRequirementsVulkan {
    XrStructureType type;
    void* next;
    XrVersion min_api_version_supported;
    XrVersion max_api_version_supported;
};
using PfnGetVulkanGraphicsRequirements =
    XrResult(XRAPI_PTR*)(XrInstance, XrSystemId,
                         GraphicsRequirementsVulkan*);

// The call the spec requires before a Vulkan session: which
// Vulkan API versions this runtime accepts. Best-effort like
// every capability step — failure names itself, fields stay
// unreported, the probe stays present.
void probe_vulkan_requirements(XrInstance instance,
                               XrSystemId system_id,
                               ProbeResult* out) {
    PfnGetVulkanGraphicsRequirements fn = nullptr;
    if (XR_FAILED(xrGetInstanceProcAddr(
            instance, "xrGetVulkanGraphicsRequirementsKHR",
            reinterpret_cast<PFN_xrVoidFunction*>(&fn))) ||
        !fn) {
        if (out->capability_reason.empty())
            out->capability_reason =
                "xrGetInstanceProcAddr(xrGetVulkanGraphicsRequirementsKHR) failed";
        return;
    }
    GraphicsRequirementsVulkan req{
        XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR, nullptr, 0, 0};
    if (XR_FAILED(fn(instance, system_id, &req))) {
        if (out->capability_reason.empty())
            out->capability_reason =
                "xrGetVulkanGraphicsRequirementsKHR failed";
        return;
    }
    out->vulkan_requirements_reported = true;
    out->vulkan_min_api_version = req.min_api_version_supported;
    out->vulkan_max_api_version = req.max_api_version_supported;
}

// xrGetVulkanInstanceExtensionsKHR /
// xrGetVulkanDeviceExtensionsKHR share one signature (verified
// against the pinned 1.1.65 openxr_platform.h + registry):
// (XrInstance, XrSystemId, uint32_t bufferCapacityInput,
// uint32_t* bufferCountOutput, char* buffer), returning a
// space-separated, NUL-terminated name list. The PFN typedefs
// live in openxr_platform.h behind XR_USE_GRAPHICS_API_VULKAN
// (Vulkan headers this shell does not carry yet), so the
// function-pointer type is spelled locally, like the
// requirements struct above.
using PfnGetVulkanExtensions =
    XrResult(XRAPI_PTR*)(XrInstance, XrSystemId, uint32_t,
                         uint32_t*, char*);

// One required-extension list, two-call pattern: ask the size,
// fill a bounded buffer (a runtime claiming more than 64 KiB of
// extension names is not believed), retry while the runtime
// reports XR_ERROR_SIZE_INSUFFICIENT with a growing size.
// Best-effort like every capability step: failure names itself
// and leaves the list unreported — never an empty list faked
// as "none required".
void probe_vulkan_extensions(XrInstance instance,
                             XrSystemId system_id,
                             const char* function_name,
                             bool* reported,
                             std::vector<std::string>* names,
                             ProbeResult* out) {
    constexpr uint32_t kMaxExtensionListBytes = 64 * 1024;
    PfnGetVulkanExtensions fn = nullptr;
    if (XR_FAILED(xrGetInstanceProcAddr(
            instance, function_name,
            reinterpret_cast<PFN_xrVoidFunction*>(&fn))) ||
        !fn) {
        if (out->capability_reason.empty())
            out->capability_reason =
                std::string("xrGetInstanceProcAddr(") + function_name +
                ") failed";
        return;
    }
    uint32_t capacity = 0;
    if (XR_FAILED(fn(instance, system_id, 0, &capacity, nullptr))) {
        if (out->capability_reason.empty())
            out->capability_reason =
                std::string(function_name) + " failed";
        return;
    }
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (capacity > kMaxExtensionListBytes) {
            if (out->capability_reason.empty())
                out->capability_reason =
                    std::string(function_name) +
                    " reported an implausibly large list";
            return;
        }
        if (capacity == 0) {  // answered: nothing required
            *reported = true;
            names->clear();
            return;
        }
        std::vector<char> buffer(capacity, '\0');
        uint32_t filled = 0;
        XrResult rc =
            fn(instance, system_id, capacity, &filled, buffer.data());
        if (rc == XR_ERROR_SIZE_INSUFFICIENT && filled > capacity) {
            capacity = filled;  // list grew between calls; retry
            continue;
        }
        if (XR_FAILED(rc)) {
            if (out->capability_reason.empty())
                out->capability_reason =
                    std::string(function_name) + " failed";
            return;
        }
        // Bounded read: bytes up to the first NUL within what the
        // runtime says it wrote, never past the buffer.
        size_t written = filled <= capacity ? filled : capacity;
        size_t length = 0;
        while (length < written && buffer[length] != '\0') ++length;
        *names = parse_vulkan_extension_list(
            std::string(buffer.data(), length));
        *reported = true;
        return;
    }
    if (out->capability_reason.empty())
        out->capability_reason =
            std::string(function_name) + " list kept growing";
}

// Fills the M19.3-M19.5 capability fields of a present probe.
// Every step is best-effort: a failed enumeration records why
// in capability_reason and leaves that field empty; the probe
// stays kPresent because the headset itself was found.
void probe_capabilities(XrInstance instance, XrSystemId system_id,
                        bool vulkan_enabled, ProbeResult* out) {
    if (vulkan_enabled) {
        probe_vulkan_requirements(instance, system_id, out);
        // Each list independently: one failing call must not
        // hide the other list the runtime did answer.
        probe_vulkan_extensions(
            instance, system_id, "xrGetVulkanInstanceExtensionsKHR",
            &out->vulkan_instance_extensions_reported,
            &out->vulkan_instance_extensions, out);
        probe_vulkan_extensions(
            instance, system_id, "xrGetVulkanDeviceExtensionsKHR",
            &out->vulkan_device_extensions_reported,
            &out->vulkan_device_extensions, out);
    }

    std::vector<XrViewConfigurationType> configs;
    if (!enumerate<XrViewConfigurationType>(
            [instance, system_id](uint32_t capacity, uint32_t* count,
                                  XrViewConfigurationType* types) {
                return xrEnumerateViewConfigurations(instance, system_id,
                                                     capacity, count,
                                                     types);
            },
            &configs)) {
        out->capability_reason = "xrEnumerateViewConfigurations failed";
        return;
    }
    for (XrViewConfigurationType type : configs)
        out->view_configuration_types.push_back(
            static_cast<int32_t>(type));
    out->selected_view_configuration = choose_view_configuration(
        out->view_configuration_types.data(),
        out->view_configuration_types.size());
    if (out->selected_view_configuration == kNoViewConfig) return;

    const XrViewConfigurationType selected =
        static_cast<XrViewConfigurationType>(
            out->selected_view_configuration);
    std::vector<XrViewConfigurationView> views;
    if (enumerate<XrViewConfigurationView>(
            [instance, system_id, selected](
                uint32_t capacity, uint32_t* count,
                XrViewConfigurationView* view_list) {
                if (view_list) {
                    for (uint32_t i = 0; i < capacity; ++i)
                        view_list[i].type =
                            XR_TYPE_VIEW_CONFIGURATION_VIEW;
                }
                return xrEnumerateViewConfigurationViews(
                    instance, system_id, selected, capacity, count,
                    view_list);
            },
            &views)) {
        for (const XrViewConfigurationView& view : views) {
            ProbeViewInfo info;
            info.recommended_width = view.recommendedImageRectWidth;
            info.recommended_height = view.recommendedImageRectHeight;
            info.max_width = view.maxImageRectWidth;
            info.max_height = view.maxImageRectHeight;
            info.recommended_sample_count =
                view.recommendedSwapchainSampleCount;
            info.max_sample_count = view.maxSwapchainSampleCount;
            out->views.push_back(info);
        }
    } else {
        out->capability_reason =
            "xrEnumerateViewConfigurationViews failed";
    }

    std::vector<XrEnvironmentBlendMode> blends;
    if (enumerate<XrEnvironmentBlendMode>(
            [instance, system_id, selected](
                uint32_t capacity, uint32_t* count,
                XrEnvironmentBlendMode* modes) {
                return xrEnumerateEnvironmentBlendModes(
                    instance, system_id, selected, capacity, count,
                    modes);
            },
            &blends)) {
        for (XrEnvironmentBlendMode mode : blends)
            out->blend_modes.push_back(static_cast<int32_t>(mode));
        out->selected_blend_mode =
            choose_blend_mode(out->blend_modes.data(),
                              out->blend_modes.size());
    } else if (out->capability_reason.empty()) {
        out->capability_reason =
            "xrEnumerateEnvironmentBlendModes failed";
    }
}

}  // namespace

ProbeResult probe_openxr_runtime() {
    ProbeResult out;
    XrInstance instance = XR_NULL_HANDLE;
    XrInstanceCreateInfo create_info{XR_TYPE_INSTANCE_CREATE_INFO};
    create_info.applicationInfo = {"Linkpoint Oculus", 1, "linkpoint-base", 1,
                                   XR_CURRENT_API_VERSION};
    std::strncpy(create_info.applicationInfo.applicationName, "Linkpoint Oculus",
                 XR_MAX_APPLICATION_NAME_SIZE - 1);
    std::strncpy(create_info.applicationInfo.engineName, "linkpoint-base",
                 XR_MAX_ENGINE_NAME_SIZE - 1);
    // M19.4: enable XR_KHR_vulkan_enable when offered so the
    // graphics-requirements call is legal. If enabling fails
    // despite the offer, retry without it — the probe must still
    // answer present/absent honestly, with the failure named.
    const bool vulkan_offered = vulkan_extension_offered();
    const char* extensions[] = {"XR_KHR_vulkan_enable"};
    bool vulkan_enabled = false;
    bool vulkan_enable_failed = false;
    if (vulkan_offered) {
        create_info.enabledExtensionCount = 1;
        create_info.enabledExtensionNames = extensions;
        vulkan_enabled = true;
    }
    XrResult rc = xrCreateInstance(&create_info, &instance);
    if (XR_FAILED(rc) && vulkan_enabled &&
        rc == XR_ERROR_EXTENSION_NOT_PRESENT) {
        create_info.enabledExtensionCount = 0;
        create_info.enabledExtensionNames = nullptr;
        vulkan_enabled = false;
        vulkan_enable_failed = true;
        rc = xrCreateInstance(&create_info, &instance);
    }
    if (XR_FAILED(rc)) {
        out.kind = (rc == XR_ERROR_RUNTIME_UNAVAILABLE ||
                    rc == XR_ERROR_RUNTIME_FAILURE)
                       ? ProbeKind::kAbsent
                       : ProbeKind::kError;
        out.reason = "xrCreateInstance failed";
        out.has_xr_result = true;
        out.xr_result = static_cast<int32_t>(rc);
        return out;
    }
    XrSystemGetInfo get_info{XR_TYPE_SYSTEM_GET_INFO};
    get_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XrSystemId system_id = XR_NULL_SYSTEM_ID;
    rc = xrGetSystem(instance, &get_info, &system_id);
    if (XR_SUCCEEDED(rc)) {
        XrSystemProperties props{XR_TYPE_SYSTEM_PROPERTIES};
        if (XR_SUCCEEDED(xrGetSystemProperties(instance, system_id, &props))) {
            out.system_name = props.systemName;
        }
        XrInstanceProperties instance_props{XR_TYPE_INSTANCE_PROPERTIES};
        if (XR_SUCCEEDED(xrGetInstanceProperties(instance, &instance_props))) {
            out.runtime_name = instance_props.runtimeName;
        }
        out.kind = ProbeKind::kPresent;
        out.has_xr_result = true;
        out.xr_result = static_cast<int32_t>(XR_SUCCESS);
        out.vulkan_enable_supported = vulkan_offered;
        if (vulkan_enable_failed)
            out.capability_reason =
                "XR_KHR_vulkan_enable offered but enabling it failed";
        probe_capabilities(instance, system_id, vulkan_enabled, &out);
    } else {
        out.kind = ProbeKind::kAbsent;
        out.reason = "No head-mounted display system found";
        out.has_xr_result = true;
        out.xr_result = static_cast<int32_t>(rc);
    }
    xrDestroyInstance(instance);
    return out;
}

#else  // no OpenXR SDK at build time

ProbeResult probe_openxr_runtime() {
    ProbeResult out;
    out.kind = ProbeKind::kAbsent;
    out.reason = "No XR runtime found on this device";
    out.has_xr_result = false;  // no native probe ran — no code invented
    return out;
}

#endif

}  // namespace lpoculus
