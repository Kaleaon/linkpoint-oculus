// xr_swapchain_clear_probe.cpp — see
// xr_swapchain_clear_probe.h.
//
// Pure half shared by both builds; the live half rides the
// M19.14 locate-views probe's observer hook, so it needs no
// OpenXR/Vulkan calls of its own — the inputs are built from
// handles the earlier legs already proved live, and nothing
// is cleared before acquire.
#include "linkpoint_oculus/xr_swapchain_clear_probe.h"

#include <cmath>

namespace lpoculus {

XrSwapchainClearInputs build_xr_swapchain_clear_inputs(
    void* vk_device, void* vk_queue,
    int32_t graphics_queue_family, uint64_t usage_flags,
    int64_t format,
    const std::vector<std::vector<void*>>& images,
    const std::vector<SwapchainEyeInputs>& eyes,
    const float clear_color[4]) {
    XrSwapchainClearInputs inputs;
    inputs.vk_device = vk_device;
    inputs.vk_queue = vk_queue;
    inputs.graphics_queue_family = graphics_queue_family;
    inputs.usage_flags = usage_flags;
    inputs.format = format;
    inputs.images = images;
    for (int channel = 0; channel < 4; ++channel)
        inputs.clear_color[channel] = clear_color[channel];

    if (vk_device == nullptr)
        inputs.blockers.push_back(
            "no VkDevice for the swapchain clear");
    if (vk_queue == nullptr)
        inputs.blockers.push_back(
            "no VkQueue for the swapchain clear");
    if (graphics_queue_family == kNoQueueFamily)
        inputs.blockers.push_back(
            "no graphics queue family for the clear command "
            "pool");
    if ((usage_flags & kSwapchainUsageColorAttachmentBit) == 0)
        inputs.blockers.push_back(
            "swapchains created without colour-attachment "
            "usage");
    if ((usage_flags & kSwapchainUsageTransferDstBit) == 0)
        inputs.blockers.push_back(
            "swapchains created without transfer-dst usage "
            "(vkCmdClearColorImage is a transfer write)");
    if (format == kNoFormat)
        inputs.blockers.push_back(
            "no swapchain format chosen for the clear");
    if (images.size() != 2) {
        inputs.blockers.push_back(
            "expected swapchain images for 2 eyes, got " +
            std::to_string(images.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye) {
            const std::string name =
                "eye " + std::to_string(eye) + " ";
            if (images[eye].empty())
                inputs.blockers.push_back(
                    name + "swapchain has no image handles");
            for (size_t i = 0; i < images[eye].size(); ++i) {
                if (images[eye][i] == nullptr) {
                    inputs.blockers.push_back(
                        name + "image " + std::to_string(i) +
                        " handle is null");
                    continue;
                }
                // One VkImage in two slots would clear the
                // same image twice and leave another
                // unwritten; name it instead.
                for (size_t other_eye = 0; other_eye < 2;
                     ++other_eye)
                    for (size_t j = 0;
                         j < images[other_eye].size(); ++j)
                        if ((other_eye != eye || j != i) &&
                            images[other_eye][j] ==
                                images[eye][i]) {
                            inputs.blockers.push_back(
                                name + "image " +
                                std::to_string(i) +
                                " handle is repeated");
                            other_eye = 2;
                            break;
                        }
            }
        }
    }
    if (eyes.size() != 2) {
        inputs.blockers.push_back(
            "expected 2 swapchain extents for the clear, got " +
            std::to_string(eyes.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye)
            if (eyes[eye].width == 0 || eyes[eye].height == 0)
                inputs.blockers.push_back(
                    "eye " + std::to_string(eye) +
                    " swapchain extent is zero");
    }
    for (int channel = 0; channel < 4; ++channel) {
        const float value = clear_color[channel];
        if (!std::isfinite(value) || value < 0.0f ||
            value > 1.0f) {
            inputs.blockers.push_back(
                "clear colour channel " +
                std::to_string(channel) +
                " is not finite in [0,1]");
            break;
        }
    }
    return inputs;
}

std::string xr_swapchain_clear_summary(
    const XrSwapchainClearProbe& probe) {
    if (probe.inputs_ready) {
        std::string out =
            "OpenXR swapchain clear inputs ready (probe): "
            "VkDevice + queue family " +
            std::to_string(probe.graphics_queue_family);
        if (probe.images_per_eye.size() == 2)
            out += ", images " +
                   std::to_string(probe.images_per_eye[0]) +
                   "/" +
                   std::to_string(probe.images_per_eye[1]);
        out +=
            ", transfer-dst usage, not cleared (acquire-order "
            "leg next)";
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        return "OpenXR swapchain clear failed: " +
               (probe.reason.empty()
                    ? std::string("clear inputs not ready")
                    : probe.reason);
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR swapchain clear not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR swapchain clear not attempted: " +
               probe.reason;
    return "OpenXR swapchain clear not attempted: " +
           xr_locate_views_summary(probe.locate_probe);
}

XrSwapchainClearProbe probe_xr_swapchain_clear(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path) {
    XrSwapchainClearProbe out;
    XrLocatedViewsObserver observer =
        [&](const XrFrameLiveHandles& live, void* /*space*/,
            const std::vector<ViewMirror>& /*views*/) {
        out.attempted = true;
        const XrSwapchainClearInputs inputs =
            build_xr_swapchain_clear_inputs(
                live.vk_device, live.vk_queue,
                live.graphics_queue_family, live.usage_flags,
                live.format, live.images, live.eyes,
                kSwapchainClearColor);
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            out.reason = inputs.blockers[0];
            if (inputs.blockers.size() > 1)
                out.reason +=
                    " (+" +
                    std::to_string(
                        inputs.blockers.size() - 1) +
                    " more)";
            return;
        }
        out.inputs_ready = true;
        out.graphics_queue_family =
            inputs.graphics_queue_family;
        for (const std::vector<void*>& eye : inputs.images)
            out.images_per_eye.push_back(
                static_cast<uint32_t>(eye.size()));
    };
    out.locate_probe =
        probe_xr_locate_views(probe, loader, path, observer);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The locate leg stopped before the observer ran; its
        // blockers/reason are the honest clear line too.
        out.blockers = out.locate_probe.blockers;
        out.reason = out.locate_probe.reason;
    }
    return out;
}

}  // namespace lpoculus
