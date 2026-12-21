// xr_vulkan_session_probe.cpp — see xr_vulkan_session_probe.h.
//
// Pure half shared by both builds; live half only with
// LINKPOINT_OCULUS_HAVE_OPENXR (real loader, M19.2). The
// graphics-binding / requirements / graphics-device types
// live in openxr_platform.h behind XR_USE_GRAPHICS_API_VULKAN
// (Vulkan headers this shell does not carry), so — the
// M19.4/M19.5 pattern — their shapes are spelled locally
// against the pinned 1.1.65 headers and resolved through
// xrGetInstanceProcAddr.
#include "linkpoint_oculus/xr_vulkan_session_probe.h"

#include <cstddef>

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <cstring>

#include <openxr/openxr.h>
#endif

namespace lpoculus {
namespace {

// The plan blocker enumeration answers; matched by prefix,
// spelled in vulkan_session_plan.cpp (the M19.9 filter).
constexpr const char* kQueueFamiliesNotReportedPrefix =
    "queue families not reported";

bool is_queue_families_blocker(const std::string& blocker) {
    const std::string prefix = kQueueFamiliesNotReportedPrefix;
    return blocker.compare(0, prefix.size(), prefix) == 0;
}

std::string device_label(const std::vector<PhysicalDeviceInfo>& devices,
                         int32_t index) {
    if (index < 0 ||
        static_cast<size_t>(index) >= devices.size())
        return "device " + std::to_string(index);
    const std::string& name = devices[index].name;
    return name.empty() ? "(unnamed)" : name;
}

}  // namespace

std::vector<std::string> evaluate_graphics_device_crosscheck(
    const std::vector<PhysicalDeviceInfo>& devices,
    int32_t selected_index, int32_t runtime_index, bool reported) {
    std::vector<std::string> blockers;
    if (!reported) {
        blockers.push_back(
            "runtime graphics device not reported "
            "(xrGetVulkanGraphicsDeviceKHR not answered)");
        return blockers;
    }
    if (selected_index < 0)
        blockers.push_back("no physical device selected");
    if (runtime_index < 0) {
        blockers.push_back(
            "runtime graphics device is not among the " +
            std::to_string(devices.size()) +
            " enumerated physical devices");
    } else if (selected_index >= 0 &&
               runtime_index != selected_index) {
        blockers.push_back(
            "runtime graphics device " +
            device_label(devices, runtime_index) +
            " does not match selected device " +
            device_label(devices, selected_index));
    }
    return blockers;
}

XrVulkanSessionInputs build_xr_vulkan_session_inputs(
    const ProbeResult& probe, const VulkanSessionPlan& plan,
    const PhysicalDeviceInfo* selected,
    int32_t graphics_queue_family, uint32_t queue_index,
    bool vk_instance_present, bool physical_device_present,
    bool device_present, bool queue_obtained,
    const std::vector<std::string>& crosscheck_blockers) {
    XrVulkanSessionInputs inputs;
    inputs.graphics_queue_family = graphics_queue_family;
    inputs.queue_index = queue_index;
    for (const std::string& blocker : plan.blockers) {
        if (!is_queue_families_blocker(blocker))
            inputs.blockers.push_back(blocker);
    }
    if (!probe_ready_for_vulkan_session(probe) &&
        inputs.blockers.empty())
        inputs.blockers.push_back(
            "OpenXR probe does not pass the Vulkan session gate");
    if (!selected) {
        inputs.blockers.push_back("no physical device selected");
    } else if (graphics_queue_family == kNoQueueFamily) {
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
        if (queue_index >= family.queue_count)
            inputs.blockers.push_back(
                "queue index " + std::to_string(queue_index) +
                " out of range for family " +
                std::to_string(graphics_queue_family) + " with " +
                std::to_string(family.queue_count) + " queues");
    }
    if (!vk_instance_present)
        inputs.blockers.push_back("no VkInstance created");
    if (!physical_device_present)
        inputs.blockers.push_back("no VkPhysicalDevice handle");
    if (!device_present)
        inputs.blockers.push_back("no VkDevice created");
    if (!queue_obtained)
        inputs.blockers.push_back(
            "graphics queue not obtained (vkGetDeviceQueue)");
    for (const std::string& blocker : crosscheck_blockers)
        inputs.blockers.push_back(blocker);
    return inputs;
}

std::string xr_vulkan_session_summary(
    const XrVulkanSessionProbe& probe) {
    if (probe.session_created) {
        return "OpenXR Vulkan session created" +
               std::string(probe.session_destroyed
                               ? " and destroyed"
                               : " but not destroyed") +
               " (probe): " +
               (probe.selected_device_name.empty()
                    ? std::string("(unnamed)")
                    : probe.selected_device_name) +
               " (graphics queue family " +
               std::to_string(probe.graphics_queue_family) +
               ", queue 0" +
               (probe.graphics_device_matches
                    ? ", runtime graphics device matches)"
                    : ", runtime graphics device not confirmed)");
    }
    if (probe.attempted)
        return "OpenXR Vulkan session creation failed: "
               "xrCreateSession result " +
               std::to_string(probe.xr_result) +
               (probe.reason.empty() ? "" : ": " + probe.reason);
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR Vulkan session not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR Vulkan session not attempted: " +
               probe.reason;
    return "OpenXR Vulkan session not attempted: " +
           vulkan_device_create_summary(probe.device_probe);
}

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

namespace {

// XrGraphicsRequirementsVulkanKHR shape (M19.4 spelling).
struct GraphicsRequirementsVulkan {
    XrStructureType type;
    void* next;
    XrVersion min_api_version_supported;
    XrVersion max_api_version_supported;
};
using PfnGetVulkanGraphicsRequirements =
    XrResult(XRAPI_PTR*)(XrInstance, XrSystemId,
                         GraphicsRequirementsVulkan*);
using PfnGetVulkanGraphicsDevice =
    XrResult(XRAPI_PTR*)(XrInstance, XrSystemId, void*, void**);

}  // namespace

XrVulkanSessionProbe probe_create_xr_vulkan_session(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path, const XrSessionObserver& session_observer) {
    XrVulkanSessionProbe out;
    const VulkanSessionPlan plan =
        build_vulkan_session_plan(probe, {}, {}, {});
    // Gate first: no XrInstance is created for a probe/plan
    // that cannot host a session (today: no runtime, so the
    // plan's gate blockers are the honest startup line).
    for (const std::string& blocker : plan.blockers) {
        if (!is_queue_families_blocker(blocker))
            out.blockers.push_back(blocker);
    }
    if (!probe_ready_for_vulkan_session(probe) &&
        out.blockers.empty())
        out.blockers.push_back(
            "OpenXR probe does not pass the Vulkan session gate");
    if (!out.blockers.empty()) return out;

    XrInstanceCreateInfo create_info{};
    create_info.type = XR_TYPE_INSTANCE_CREATE_INFO;
    std::strncpy(create_info.applicationInfo.applicationName,
                 "Linkpoint Oculus",
                 XR_MAX_APPLICATION_NAME_SIZE - 1);
    create_info.applicationInfo.applicationVersion = 1;
    std::strncpy(create_info.applicationInfo.engineName,
                 "linkpoint-base", XR_MAX_ENGINE_NAME_SIZE - 1);
    create_info.applicationInfo.engineVersion = 1;
    create_info.applicationInfo.apiVersion = XR_CURRENT_API_VERSION;
    const char* extensions[] = {"XR_KHR_vulkan_enable"};
    create_info.enabledExtensionCount = 1;
    create_info.enabledExtensionNames = extensions;
    XrInstance instance = XR_NULL_HANDLE;
    XrResult rc = xrCreateInstance(&create_info, &instance);
    if (XR_FAILED(rc) || instance == XR_NULL_HANDLE) {
        out.xr_result_reported = true;
        out.xr_result = static_cast<int32_t>(rc);
        out.reason = XR_FAILED(rc)
                         ? "xrCreateInstance failed"
                         : "xrCreateInstance returned success with "
                           "a null instance handle";
        if (instance != XR_NULL_HANDLE) xrDestroyInstance(instance);
        return out;
    }
    // Every path past here destroys the XrInstance last, after
    // the Vulkan leg has destroyed device and VkInstance.
    const auto finish = [&]() {
        xrDestroyInstance(instance);
        return out;
    };

    XrSystemGetInfo get_info{};
    get_info.type = XR_TYPE_SYSTEM_GET_INFO;
    get_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XrSystemId system_id = XR_NULL_SYSTEM_ID;
    rc = xrGetSystem(instance, &get_info, &system_id);
    if (XR_FAILED(rc) || system_id == XR_NULL_SYSTEM_ID) {
        out.xr_result_reported = true;
        out.xr_result = static_cast<int32_t>(rc);
        out.reason = "no head-mounted display system found "
                     "(xrGetSystem)";
        return finish();
    }

    // The spec-required call before a Vulkan session, on this
    // instance (the M19.4 probe instance is long destroyed).
    PfnGetVulkanGraphicsRequirements get_requirements = nullptr;
    PfnGetVulkanGraphicsDevice get_graphics_device = nullptr;
    if (XR_FAILED(xrGetInstanceProcAddr(
            instance, "xrGetVulkanGraphicsRequirementsKHR",
            reinterpret_cast<PFN_xrVoidFunction*>(
                &get_requirements))) ||
        !get_requirements ||
        XR_FAILED(xrGetInstanceProcAddr(
            instance, "xrGetVulkanGraphicsDeviceKHR",
            reinterpret_cast<PFN_xrVoidFunction*>(
                &get_graphics_device))) ||
        !get_graphics_device) {
        out.reason =
            "xrGetInstanceProcAddr for the Vulkan session calls "
            "failed";
        return finish();
    }
    GraphicsRequirementsVulkan requirements{
        XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR, nullptr, 0, 0};
    rc = get_requirements(instance, system_id, &requirements);
    if (XR_FAILED(rc)) {
        out.xr_result_reported = true;
        out.xr_result = static_cast<int32_t>(rc);
        out.reason = "xrGetVulkanGraphicsRequirementsKHR failed";
        return finish();
    }

    std::vector<std::string> crosscheck_blockers;
    VulkanDeviceObserver observer;
    observer.before_device_create =
        [&](const VulkanDeviceLiveHandles& handles) -> std::string {
        out.selected_device_name =
            handles.devices &&
                    handles.selected_index >= 0 &&
                    static_cast<size_t>(handles.selected_index) <
                        handles.devices->size()
                ? (*handles.devices)[handles.selected_index].name
                : "";
        out.graphics_queue_family = handles.graphics_queue_family;
        void* runtime_device = nullptr;
        const XrResult device_rc = get_graphics_device(
            instance, system_id, handles.vk_instance,
            &runtime_device);
        if (XR_FAILED(device_rc)) {
            out.xr_result_reported = true;
            out.xr_result = static_cast<int32_t>(device_rc);
            crosscheck_blockers = evaluate_graphics_device_crosscheck(
                handles.devices ? *handles.devices
                                : std::vector<PhysicalDeviceInfo>{},
                handles.selected_index, -1, false);
            out.blockers = crosscheck_blockers;
            return "xrGetVulkanGraphicsDeviceKHR failed (result " +
                   std::to_string(static_cast<int32_t>(device_rc)) +
                   ")";
        }
        out.graphics_device_reported = true;
        int32_t runtime_index = -1;
        if (handles.physical_device_handles && runtime_device) {
            const auto& physical = *handles.physical_device_handles;
            for (size_t i = 0; i < physical.size(); ++i) {
                if (physical[i] == runtime_device) {
                    runtime_index = static_cast<int32_t>(i);
                    break;
                }
            }
        }
        crosscheck_blockers = evaluate_graphics_device_crosscheck(
            handles.devices ? *handles.devices
                            : std::vector<PhysicalDeviceInfo>{},
            handles.selected_index, runtime_index, true);
        out.graphics_device_matches = crosscheck_blockers.empty();
        if (!crosscheck_blockers.empty()) {
            out.blockers = crosscheck_blockers;
            std::string joined;
            for (const std::string& blocker : crosscheck_blockers)
                joined += (joined.empty() ? "" : "; ") + blocker;
            return joined;
        }
        return "";
    };
    observer.after_device_create =
        [&](const VulkanDeviceLiveHandles& handles) {
        const PhysicalDeviceInfo* selected =
            handles.devices && handles.selected_index >= 0 &&
                    static_cast<size_t>(handles.selected_index) <
                        handles.devices->size()
                ? &(*handles.devices)[handles.selected_index]
                : nullptr;
        const XrVulkanSessionInputs inputs =
            build_xr_vulkan_session_inputs(
                probe, plan, selected,
                handles.graphics_queue_family, handles.queue_index,
                handles.vk_instance != nullptr,
                handles.physical_device != nullptr,
                handles.device != nullptr, handles.queue_obtained,
                crosscheck_blockers);
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            return;
        }
        GraphicsBindingVulkanMirror binding;
        binding.instance = handles.vk_instance;
        binding.physical_device = handles.physical_device;
        binding.device = handles.device;
        binding.queue_family_index =
            static_cast<uint32_t>(handles.graphics_queue_family);
        binding.queue_index = handles.queue_index;
        SessionCreateInfoMirror session_info;
        session_info.next = &binding;
        session_info.system_id =
            static_cast<uint64_t>(system_id);
        XrSession session = XR_NULL_HANDLE;
        out.attempted = true;
        const XrResult session_rc = xrCreateSession(
            instance,
            reinterpret_cast<const XrSessionCreateInfo*>(
                &session_info),
            &session);
        out.xr_result_reported = true;
        out.xr_result = static_cast<int32_t>(session_rc);
        if (XR_FAILED(session_rc) || session == XR_NULL_HANDLE) {
            if (XR_SUCCEEDED(session_rc))
                out.reason =
                    "xrCreateSession returned success with a null "
                    "session handle";
            if (session != XR_NULL_HANDLE) {
                xrDestroySession(session);
                out.session_destroyed = true;
            }
            return;
        }
        out.session_created = true;
        if (session_observer) {
            XrSessionLiveHandles live;
            live.instance = instance;
            live.session = session;
            live.vk_device = handles.device;
            live.vk_queue = handles.queue;
            live.graphics_queue_family =
                handles.graphics_queue_family;
            live.vk_instance = handles.vk_instance;
            live.vk_physical_device =
                handles.physical_device;
            if (selected &&
                handles.graphics_queue_family >= 0 &&
                static_cast<size_t>(
                    handles.graphics_queue_family) <
                    selected->queue_families.size())
                live.graphics_queue_count =
                    selected
                        ->queue_families[static_cast<size_t>(
                            handles.graphics_queue_family)]
                        .queue_count;
            live.plan = &plan;
            live.probe = &probe;
            session_observer(live);
        }
        const XrResult destroy_rc = xrDestroySession(session);
        out.session_destroyed = XR_SUCCEEDED(destroy_rc);
        if (!out.session_destroyed)
            out.reason = "xrDestroySession failed (result " +
                         std::to_string(
                             static_cast<int32_t>(destroy_rc)) +
                         ")";
    };

    out.device_probe = probe_create_vulkan_device_observed(
        plan, loader, path, observer);
    if (!out.session_created && out.blockers.empty() &&
        out.reason.empty() && !out.device_probe.reason.empty())
        out.reason = out.device_probe.reason;
    return finish();
}

#else  // no OpenXR SDK at build time

XrVulkanSessionProbe probe_create_xr_vulkan_session(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path, const XrSessionObserver& session_observer) {
    (void)loader;
    (void)path;
    (void)session_observer;
    XrVulkanSessionProbe out;
    const VulkanSessionPlan plan =
        build_vulkan_session_plan(probe, {}, {}, {});
    for (const std::string& blocker : plan.blockers) {
        if (!is_queue_families_blocker(blocker))
            out.blockers.push_back(blocker);
    }
    if (!probe_ready_for_vulkan_session(probe) &&
        out.blockers.empty())
        out.blockers.push_back(
            "OpenXR probe does not pass the Vulkan session gate");
    if (out.blockers.empty())
        out.reason =
            "built without the OpenXR SDK — no session attempted";
    return out;
}

#endif

}  // namespace lpoculus
