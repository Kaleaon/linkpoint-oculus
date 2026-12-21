// filament_seam_probe.cpp — see filament_seam_probe.h.
//
// Pure half shared by both builds. The live half rides the
// M19.17 clear probe: the plan is built from the live
// handles inside the begun frame, where the VkInstance /
// VkPhysicalDevice / VkDevice and both eyes' VkImage lists
// are all alive at once — the same moment the Filament
// Engine will later be created on the shared context.
#include "linkpoint_oculus/filament_seam_probe.h"

namespace lpoculus {

FilamentSeamPlan build_filament_seam_plan(
    void* vk_instance, void* vk_physical_device,
    void* vk_device, int32_t graphics_queue_family,
    uint32_t queue_count_in_family, int64_t format,
    uint64_t usage_flags,
    const std::vector<SwapchainEyeInputs>& eyes,
    const std::vector<std::vector<void*>>& images,
    bool filament_linked) {
    FilamentSeamPlan plan;
    plan.vk_instance = vk_instance;
    plan.vk_physical_device = vk_physical_device;
    plan.vk_device = vk_device;
    plan.graphics_queue_family = graphics_queue_family;
    plan.queue_count_in_family = queue_count_in_family;
    plan.format = format;
    plan.usage_flags = usage_flags;
    plan.eyes = eyes;
    plan.images = images;
    plan.filament_linked = filament_linked;
    // Filament gets its own queue index when the family has
    // one beyond the shell's queue 0; a single-queue family
    // shares queue 0 and submissions must serialize (the
    // VulkanSharedContext guidance in the 1.81 header).
    if (queue_count_in_family >= 2) {
        plan.filament_queue_index = 1;
        plan.filament_queue_shared = false;
    } else {
        plan.filament_queue_index = 0;
        plan.filament_queue_shared = true;
    }

    if (vk_instance == nullptr)
        plan.blockers.push_back(
            "no VkInstance for the Filament shared context");
    if (vk_physical_device == nullptr)
        plan.blockers.push_back(
            "no VkPhysicalDevice for the Filament shared "
            "context");
    if (vk_device == nullptr)
        plan.blockers.push_back(
            "no VkDevice for the Filament shared context");
    if (graphics_queue_family == kNoQueueFamily)
        plan.blockers.push_back(
            "no graphics queue family for the Filament "
            "shared context");
    if (queue_count_in_family == 0)
        plan.blockers.push_back(
            "graphics queue family reports zero queues for "
            "Filament");
    if (format == kNoFormat)
        plan.blockers.push_back(
            "no swapchain format chosen for the Filament "
            "bundle");
    if ((usage_flags & kSwapchainUsageColorAttachmentBit) ==
        0)
        plan.blockers.push_back(
            "swapchains created without colour-attachment "
            "usage (Filament renders into the bundle "
            "colours)");
    if (eyes.size() != 2) {
        plan.blockers.push_back(
            "expected 2 swapchain extents for the Filament "
            "bundles, got " +
            std::to_string(eyes.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye) {
            const std::string name =
                "eye " + std::to_string(eye) + " ";
            if (eyes[eye].width == 0 ||
                eyes[eye].height == 0)
                plan.blockers.push_back(
                    name + "swapchain extent is zero");
            if (eyes[eye].sample_count > 1)
                plan.blockers.push_back(
                    name + "swapchain sample count " +
                    std::to_string(eyes[eye].sample_count) +
                    " has no Filament bundle resolve path");
        }
    }
    if (images.size() != 2) {
        plan.blockers.push_back(
            "expected swapchain images for 2 eyes, got " +
            std::to_string(images.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye) {
            const std::string name =
                "eye " + std::to_string(eye) + " ";
            if (images[eye].empty())
                plan.blockers.push_back(
                    name + "swapchain has no image handles "
                           "for the Filament bundle");
            for (size_t i = 0; i < images[eye].size(); ++i) {
                if (images[eye][i] == nullptr) {
                    plan.blockers.push_back(
                        name + "image " + std::to_string(i) +
                        " handle is null");
                    continue;
                }
                // One VkImage in two bundle slots would
                // make Filament render both eyes (or two
                // frames) into the same image; name it.
                for (size_t other_eye = 0; other_eye < 2;
                     ++other_eye)
                    for (size_t j = 0;
                         j < images[other_eye].size(); ++j)
                        if ((other_eye != eye || j != i) &&
                            images[other_eye][j] ==
                                images[eye][i]) {
                            plan.blockers.push_back(
                                name + "image " +
                                std::to_string(i) +
                                " handle is repeated");
                            other_eye = 2;
                            break;
                        }
            }
        }
    }
    if (!filament_linked)
        plan.blockers.push_back(
            "Filament is not linked into this build yet "
            "(seam plan only, no Engine created)");
    return plan;
}

FilamentEyeBundle build_filament_eye_bundle(
    const FilamentSeamPlan& plan, size_t eye_index) {
    FilamentEyeBundle bundle;
    if (!plan.ready()) {
        bundle.blockers = plan.blockers;
        return bundle;
    }
    if (eye_index >= plan.images.size() ||
        eye_index >= plan.eyes.size()) {
        bundle.blockers.push_back(
            "eye index " + std::to_string(eye_index) +
            " is outside the seam plan's " +
            std::to_string(plan.images.size()) + " eyes");
        return bundle;
    }
    bundle.colors = plan.images[eye_index];
    bundle.color_format = plan.format;
    bundle.width = plan.eyes[eye_index].width;
    bundle.height = plan.eyes[eye_index].height;
    return bundle;
}

FilamentAcquireDecision evaluate_filament_acquire(
    const FilamentEyeBundle& bundle,
    uint32_t acquired_index) {
    FilamentAcquireDecision decision;
    decision.image_index = acquired_index;
    if (!bundle.ready()) {
        decision.blockers = bundle.blockers;
        return decision;
    }
    if (acquired_index >= bundle.colors.size())
        decision.blockers.push_back(
            "acquired image index " +
            std::to_string(acquired_index) +
            " is outside the Filament bundle's " +
            std::to_string(bundle.colors.size()) +
            " colours");
    return decision;
}

std::string filament_seam_summary(
    const FilamentSeamProbe& probe) {
    if (probe.attempted && probe.plan_ready) {
        std::string out =
            "Filament seam plan ready (probe): shared "
            "VkDevice, queue family " +
            std::to_string(probe.graphics_queue_family) +
            " (Filament queue " +
            std::to_string(probe.filament_queue_index) +
            (probe.filament_queue_shared
                 ? ", shared with the shell, serialized"
                 : "") +
            "), format " + std::to_string(probe.format);
        if (probe.eyes.size() == 2)
            out += ", " +
                   std::to_string(probe.eyes[0].width) +
                   "x" +
                   std::to_string(probe.eyes[0].height);
        if (probe.images_per_eye.size() == 2)
            out += ", images " +
                   std::to_string(probe.images_per_eye[0]) +
                   "/" +
                   std::to_string(probe.images_per_eye[1]);
        out += ", platform-owned depth";
        return out;
    }
    if (probe.attempted) {
        std::string out = "Filament seam plan blocked (probe): ";
        out += probe.blockers.empty()
                   ? std::string("plan not ready")
                   : probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "Filament seam not attempted: " + probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "Filament seam not attempted: " + probe.reason;
    return "Filament seam not attempted: " +
           xr_swapchain_clear_summary(probe.clear_probe);
}

FilamentSeamProbe probe_filament_seam(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path) {
    FilamentSeamProbe out;
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
    out.filament_linked = true;
#endif
    XrLocatedViewsObserver observer =
        [&](const XrFrameLiveHandles& live, void* /*space*/,
            const std::vector<ViewMirror>& /*views*/) {
        out.attempted = true;
        const FilamentSeamPlan plan = build_filament_seam_plan(
            live.vk_instance, live.vk_physical_device,
            live.vk_device, live.graphics_queue_family,
            live.graphics_queue_count, live.format,
            live.usage_flags, live.eyes, live.images,
            out.filament_linked);
        out.plan_ready = plan.ready();
        out.filament_queue_shared = plan.filament_queue_shared;
        out.filament_queue_index = plan.filament_queue_index;
        out.graphics_queue_family =
            plan.graphics_queue_family;
        out.format = plan.format;
        out.eyes = plan.eyes;
        for (const std::vector<void*>& eye : plan.images)
            out.images_per_eye.push_back(
                static_cast<uint32_t>(eye.size()));
        out.blockers = plan.blockers;
        if (!plan.blockers.empty())
            out.reason = plan.blockers[0];
    };
    out.clear_probe = probe_xr_swapchain_clear(
        probe, loader, path, observer);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The clear leg stopped before the observer ran; its
        // blockers/reason are the honest seam line too.
        out.blockers = out.clear_probe.blockers;
        out.reason = out.clear_probe.reason;
    }
    return out;
}

}  // namespace lpoculus
