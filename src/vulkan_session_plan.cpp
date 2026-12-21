// vulkan_session_plan.cpp — M19.6 pure session plan. See the
// header for the contract; nothing here touches Vulkan or
// OpenXR, and no runtime fact is invented: every number comes
// from the probe, the shell's stated additions, or the queue
// families the caller enumerated.
#include "linkpoint_oculus/vulkan_session_plan.h"

namespace lpoculus {
namespace {

uint32_t version_major(uint64_t packed) {
    return static_cast<uint32_t>((packed >> 48) & 0xffff);
}
uint32_t version_minor(uint64_t packed) {
    return static_cast<uint32_t>((packed >> 32) & 0xffff);
}
// Major.minor comparison key; patch never participates.
uint64_t version_key(uint32_t major, uint32_t minor) {
    return pack_xr_version(major, minor, 0);
}
std::string version_text(uint32_t major, uint32_t minor) {
    return std::to_string(major) + "." + std::to_string(minor);
}

bool valid_extension_name(const std::string& name) {
    if (name.empty()) return false;
    for (char c : name) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
            return false;
    }
    return true;
}

}  // namespace

bool choose_vulkan_api_version(const ProbeResult& probe,
                               uint32_t* major, uint32_t* minor,
                               std::string* blocker) {
    if (probe.kind != ProbeKind::kPresent ||
        !probe.vulkan_requirements_reported) {
        *blocker = "Vulkan graphics requirements not reported";
        return false;
    }
    const uint32_t min_major = version_major(probe.vulkan_min_api_version);
    const uint32_t min_minor = version_minor(probe.vulkan_min_api_version);
    const uint32_t max_major = version_major(probe.vulkan_max_api_version);
    const uint32_t max_minor = version_minor(probe.vulkan_max_api_version);
    const uint64_t range_low = version_key(min_major, min_minor);
    const uint64_t range_high = version_key(max_major, max_minor);
    const std::string range = version_text(min_major, min_minor) + "-" +
                              version_text(max_major, max_minor);
    if (range_low > range_high) {
        *blocker = "runtime reported an inverted Vulkan API range (" +
                   range + ")";
        return false;
    }
    if (range_high <
        version_key(kShellVulkanApiMinMajor, kShellVulkanApiMinMinor)) {
        *blocker = "runtime Vulkan API range " + range +
                   " ends below the shell's " +
                   version_text(kShellVulkanApiMinMajor,
                                kShellVulkanApiMinMinor) +
                   " floor";
        return false;
    }
    if (range_low >
        version_key(kShellVulkanApiMajor, kShellVulkanApiMinor)) {
        *blocker = "runtime requires Vulkan API " +
                   version_text(min_major, min_minor) +
                   " or newer, above the shell's targeted " +
                   version_text(kShellVulkanApiMajor,
                                kShellVulkanApiMinor);
        return false;
    }
    // Preferred 1.3, clamped down to the runtime maximum. The
    // clamp cannot land below the runtime minimum: the minimum
    // is at most 1.3 (checked above) and the maximum is at
    // least the minimum, so min(1.3, max) >= min always.
    uint32_t chosen_major = kShellVulkanApiMajor;
    uint32_t chosen_minor = kShellVulkanApiMinor;
    if (range_high < version_key(chosen_major, chosen_minor)) {
        chosen_major = max_major;
        chosen_minor = max_minor;
    }
    if (!probe_vulkan_api_supported(probe, chosen_major, chosen_minor)) {
        // Defensive: the arithmetic above should make this
        // unreachable, but a chosen version the probe's own
        // range check rejects must never reach VkApplicationInfo.
        *blocker = "chosen Vulkan API " +
                   version_text(chosen_major, chosen_minor) +
                   " is outside the runtime range " + range;
        return false;
    }
    *major = chosen_major;
    *minor = chosen_minor;
    return true;
}

std::vector<std::string> merge_vulkan_extensions(
    const std::vector<std::string>& required,
    const std::vector<std::string>& shell_additions,
    const char* list_name, std::vector<std::string>* blockers) {
    std::vector<std::string> merged;
    const std::vector<std::string>* lists[2] = {&required,
                                                &shell_additions};
    const char* origins[2] = {"runtime-required", "shell"};
    for (int side = 0; side < 2; ++side) {
        for (const std::string& name : *lists[side]) {
            if (!valid_extension_name(name)) {
                blockers->push_back(
                    std::string("invalid ") + origins[side] + " " +
                    list_name + " extension name " +
                    (name.empty() ? std::string("(empty)")
                                  : "\"" + name + "\""));
                continue;
            }
            if (!vulkan_extension_list_contains(merged, name.c_str()))
                merged.push_back(name);
        }
    }
    return merged;
}

int32_t choose_graphics_queue_family(
    const std::vector<QueueFamilyInfo>& families) {
    int32_t first_universal = kNoQueueFamily;
    for (size_t i = 0; i < families.size(); ++i) {
        const QueueFamilyInfo& family = families[i];
        if ((family.queue_flags & kQueueGraphicsBit) == 0 ||
            family.queue_count == 0)
            continue;
        if ((family.queue_flags & kQueueComputeBit) == 0)
            return static_cast<int32_t>(i);  // dedicated graphics
        if (first_universal == kNoQueueFamily)
            first_universal = static_cast<int32_t>(i);
    }
    return first_universal;
}

bool plan_swapchain_extent(const ProbeViewInfo& view,
                           SwapchainExtent* extent,
                           std::string* blocker) {
    if (view.recommended_width == 0 || view.recommended_height == 0) {
        *blocker = "recommended view size not reported (" +
                   std::to_string(view.recommended_width) + "x" +
                   std::to_string(view.recommended_height) + ")";
        return false;
    }
    extent->width = view.recommended_width;
    extent->height = view.recommended_height;
    if (view.max_width != 0 && extent->width > view.max_width)
        extent->width = view.max_width;
    if (view.max_height != 0 && extent->height > view.max_height)
        extent->height = view.max_height;
    return true;
}

VulkanSessionPlan build_vulkan_session_plan(
    const ProbeResult& probe,
    const std::vector<std::string>& shell_instance_extensions,
    const std::vector<std::string>& shell_device_extensions,
    const std::vector<QueueFamilyInfo>& queue_families) {
    VulkanSessionPlan plan;
    // Gate legs, named individually. An absent/error probe
    // stops here: its capability fields are stale by definition
    // and naming them would mislead.
    if (probe.kind != ProbeKind::kPresent) {
        std::string blocker = "no OpenXR runtime present";
        if (!probe.reason.empty()) blocker += " (" + probe.reason + ")";
        plan.blockers.push_back(blocker);
        return plan;
    }
    if (probe.selected_view_configuration != kViewConfigPrimaryStereo)
        plan.blockers.push_back(
            "primary-stereo view configuration not selected");
    else if (probe.views.size() < 2)
        plan.blockers.push_back(
            "primary-stereo selected but fewer than two views "
            "reported (" +
            std::to_string(probe.views.size()) + ")");
    if (probe.selected_blend_mode != kBlendModeOpaque)
        plan.blockers.push_back("opaque blend mode not selected");
    if (!probe.vulkan_enable_supported)
        plan.blockers.push_back("XR_KHR_vulkan_enable not offered");
    if (!probe.vulkan_requirements_reported)
        plan.blockers.push_back(
            "Vulkan graphics requirements not reported");
    if (!probe.vulkan_instance_extensions_reported)
        plan.blockers.push_back(
            "required Vulkan instance extensions not reported");
    if (!probe.vulkan_device_extensions_reported)
        plan.blockers.push_back(
            "required Vulkan device extensions not reported");
    if (!plan.blockers.empty()) return plan;

    std::string blocker;
    if (!choose_vulkan_api_version(probe, &plan.api_major,
                                   &plan.api_minor, &blocker))
        plan.blockers.push_back(blocker);
    plan.instance_extensions = merge_vulkan_extensions(
        probe.vulkan_instance_extensions, shell_instance_extensions,
        "instance", &plan.blockers);
    plan.device_extensions = merge_vulkan_extensions(
        probe.vulkan_device_extensions, shell_device_extensions,
        "device", &plan.blockers);
    if (queue_families.empty()) {
        plan.blockers.push_back(
            "queue families not reported (no physical device "
            "enumerated yet)");
    } else {
        plan.graphics_queue_family =
            choose_graphics_queue_family(queue_families);
        if (plan.graphics_queue_family == kNoQueueFamily)
            plan.blockers.push_back(
                "no graphics queue family among " +
                std::to_string(queue_families.size()) +
                " reported families");
    }
    for (size_t i = 0; i < probe.views.size(); ++i) {
        SwapchainExtent extent;
        if (plan_swapchain_extent(probe.views[i], &extent, &blocker)) {
            plan.eye_extents.push_back(extent);
        } else {
            plan.eye_extents.push_back(SwapchainExtent{});
            plan.blockers.push_back("view " + std::to_string(i) +
                                    ": " + blocker);
        }
    }
    return plan;
}

std::string vulkan_session_plan_summary(const VulkanSessionPlan& plan) {
    if (!plan.ready()) {
        std::string out =
            "Vulkan session plan blocked: " + plan.blockers.front();
        if (plan.blockers.size() > 1)
            out += " (+" +
                   std::to_string(plan.blockers.size() - 1) + " more)";
        return out;
    }
    std::string out = "Vulkan session plan ready: API " +
                      version_text(plan.api_major, plan.api_minor) +
                      ", " +
                      std::to_string(plan.instance_extensions.size()) +
                      " instance / " +
                      std::to_string(plan.device_extensions.size()) +
                      " device extensions, graphics queue family " +
                      std::to_string(plan.graphics_queue_family);
    if (!plan.eye_extents.empty())
        out += ", " + std::to_string(plan.eye_extents.front().width) +
               "x" + std::to_string(plan.eye_extents.front().height) +
               " per eye";
    return out;
}

}  // namespace lpoculus
