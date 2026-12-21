// xr_swapchain_probe.cpp — see xr_swapchain_probe.h.
//
// Pure half shared by both builds; live half only with
// LINKPOINT_OCULUS_HAVE_OPENXR (real loader, M19.2). The
// swapchain image type lives in openxr_platform.h behind
// XR_USE_GRAPHICS_API_VULKAN (Vulkan headers this shell does
// not carry), so — the M19.4/M19.11 pattern — its shape is
// spelled locally against the pinned 1.1.65 headers and the
// create info is handed over through the mirror.
#include "linkpoint_oculus/xr_swapchain_probe.h"

#include <cstddef>

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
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

}  // namespace

XrSwapchainInputs build_xr_swapchain_inputs(
    const ProbeResult& probe, const VulkanSessionPlan& plan,
    const std::vector<int64_t>& enumerated_formats,
    bool formats_reported, bool session_present) {
    XrSwapchainInputs inputs;
    for (const std::string& blocker : plan.blockers) {
        if (!is_queue_families_blocker(blocker))
            inputs.blockers.push_back(blocker);
    }
    if (!probe_ready_for_vulkan_session(probe) &&
        inputs.blockers.empty())
        inputs.blockers.push_back(
            "OpenXR probe does not pass the Vulkan session gate");
    if (!session_present)
        inputs.blockers.push_back("no XrSession created");
    if (!formats_reported) {
        inputs.blockers.push_back(
            "swapchain formats not reported "
            "(xrEnumerateSwapchainFormats not answered)");
    } else {
        inputs.format = choose_swapchain_format(
            enumerated_formats.data(), enumerated_formats.size(),
            kPreferredFormats, kPreferredFormatCount);
        if (inputs.format == kNoFormat)
            inputs.blockers.push_back(
                "no preferred swapchain format among the " +
                std::to_string(enumerated_formats.size()) +
                " enumerated formats");
    }
    if (plan.eye_extents.size() < 2 || probe.views.size() < 2) {
        inputs.blockers.push_back(
            "fewer than two eye extents/views planned (" +
            std::to_string(plan.eye_extents.size()) +
            " extents, " + std::to_string(probe.views.size()) +
            " views)");
        return inputs;
    }
    for (size_t eye = 0; eye < 2; ++eye) {
        SwapchainEyeInputs eye_inputs;
        eye_inputs.width = plan.eye_extents[eye].width;
        eye_inputs.height = plan.eye_extents[eye].height;
        if (!valid_extent(eye_inputs.width, eye_inputs.height))
            inputs.blockers.push_back(
                "eye " + std::to_string(eye) + " extent " +
                std::to_string(eye_inputs.width) + "x" +
                std::to_string(eye_inputs.height) +
                " outside the valid swapchain range");
        const ProbeViewInfo& view = probe.views[eye];
        eye_inputs.sample_count = view.recommended_sample_count;
        if (eye_inputs.sample_count == 0) {
            inputs.blockers.push_back(
                "eye " + std::to_string(eye) +
                " recommended sample count not reported");
        } else if (view.max_sample_count != 0 &&
                   eye_inputs.sample_count > view.max_sample_count) {
            eye_inputs.sample_count = view.max_sample_count;
        }
        inputs.eyes.push_back(eye_inputs);
    }
    return inputs;
}

std::string xr_swapchain_summary(const XrSwapchainProbe& probe) {
    if (probe.swapchains_created > 0 &&
        probe.swapchains_destroyed == probe.swapchains_created &&
        (probe.eyes.empty() ||
         probe.swapchains_created == probe.eyes.size())) {
        std::string out =
            "OpenXR swapchains created and destroyed (probe): " +
            std::to_string(probe.swapchains_created) +
            " eyes, format " + std::to_string(probe.chosen_format);
        for (size_t i = 0; i < probe.eyes.size(); ++i) {
            out += (i == 0 ? ", " : " + ") +
                   std::to_string(probe.eyes[i].width) + "x" +
                   std::to_string(probe.eyes[i].height) +
                   ", sample count " +
                   std::to_string(probe.eyes[i].sample_count);
        }
        if (!probe.images_per_eye.empty()) {
            out += ", images ";
            for (size_t i = 0; i < probe.images_per_eye.size();
                 ++i) {
                if (i > 0) out += "/";
                out += std::to_string(probe.images_per_eye[i]);
            }
        }
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted)
        return "OpenXR swapchain creation failed: "
               "xrCreateSwapchain result " +
               std::to_string(probe.xr_result) +
               (probe.reason.empty() ? "" : ": " + probe.reason);
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR swapchains not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR swapchains not attempted: " + probe.reason;
    return "OpenXR swapchains not attempted: " +
           xr_vulkan_session_summary(probe.session_probe);
}

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

namespace {

// Bounded enumeration caps: a runtime reporting more formats or
// images than these is named truncated, never allocated blind.
constexpr uint32_t kMaxEnumeratedFormats = 256;
constexpr uint32_t kMaxEnumeratedImages = 64;

}  // namespace

XrSwapchainProbe probe_create_xr_swapchains(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrSwapchainObserver& swapchain_observer) {
    XrSwapchainProbe out;
    XrSessionObserver observer =
        [&](const XrSessionLiveHandles& live) {
        const XrSession session =
            static_cast<XrSession>(live.session);
        // Bounded two-call format enumeration.
        uint32_t format_count = 0;
        XrResult rc = xrEnumerateSwapchainFormats(
            session, 0, &format_count, nullptr);
        if (XR_FAILED(rc)) {
            out.xr_result_reported = true;
            out.xr_result = static_cast<int32_t>(rc);
            out.reason = "xrEnumerateSwapchainFormats failed";
            return;
        }
        if (format_count > kMaxEnumeratedFormats) {
            out.reason =
                "runtime reported " +
                std::to_string(format_count) +
                " swapchain formats, over the bounded cap of " +
                std::to_string(kMaxEnumeratedFormats) +
                " — enumeration truncated, creation not attempted";
            return;
        }
        std::vector<int64_t> formats(format_count);
        uint32_t filled = 0;
        rc = xrEnumerateSwapchainFormats(session, format_count,
                                         &filled, formats.data());
        if (XR_FAILED(rc) || filled > format_count) {
            out.xr_result_reported = true;
            out.xr_result = static_cast<int32_t>(rc);
            out.reason = XR_FAILED(rc)
                             ? "xrEnumerateSwapchainFormats failed"
                             : "xrEnumerateSwapchainFormats count "
                               "grew between calls";
            return;
        }
        formats.resize(filled);
        out.formats_reported = true;
        out.formats_enumerated = filled;

        const VulkanSessionPlan empty_plan;
        const ProbeResult empty_probe;
        const XrSwapchainInputs inputs = build_xr_swapchain_inputs(
            live.probe ? *live.probe : empty_probe,
            live.plan ? *live.plan : empty_plan, formats, true,
            session != XR_NULL_HANDLE);
        out.chosen_format = inputs.format;
        out.eyes = inputs.eyes;
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            return;
        }

        std::vector<XrSwapchain> swapchains;
        for (const SwapchainEyeInputs& eye : inputs.eyes) {
            SwapchainCreateInfoMirror info;
            info.usage_flags = inputs.usage_flags;
            info.format = inputs.format;
            info.sample_count = eye.sample_count;
            info.width = eye.width;
            info.height = eye.height;
            XrSwapchain swapchain = XR_NULL_HANDLE;
            out.attempted = true;
            rc = xrCreateSwapchain(
                session,
                reinterpret_cast<const XrSwapchainCreateInfo*>(
                    &info),
                &swapchain);
            out.xr_result_reported = true;
            out.xr_result = static_cast<int32_t>(rc);
            if (XR_FAILED(rc) || swapchain == XR_NULL_HANDLE) {
                if (XR_SUCCEEDED(rc))
                    out.reason =
                        "xrCreateSwapchain returned success with "
                        "a null swapchain handle";
                break;
            }
            swapchains.push_back(swapchain);
            ++out.swapchains_created;
        }

        // Image counts only when both eyes were created; a
        // partial creation is already a named failure above.
        if (swapchains.size() == inputs.eyes.size()) {
            for (XrSwapchain swapchain : swapchains) {
                uint32_t image_count = 0;
                rc = xrEnumerateSwapchainImages(
                    swapchain, 0, &image_count, nullptr);
                if (XR_FAILED(rc) ||
                    image_count > kMaxEnumeratedImages) {
                    out.reason =
                        XR_FAILED(rc)
                            ? "xrEnumerateSwapchainImages failed "
                              "(result " +
                                  std::to_string(
                                      static_cast<int32_t>(rc)) +
                                  ")"
                            : "runtime reported " +
                                  std::to_string(image_count) +
                                  " swapchain images, over the "
                                  "bounded cap of " +
                                  std::to_string(
                                      kMaxEnumeratedImages);
                    out.images_per_eye.clear();
                    out.image_handles_per_eye.clear();
                    break;
                }
                std::vector<SwapchainImageVulkanMirror> images(
                    image_count);
                uint32_t image_filled = 0;
                rc = xrEnumerateSwapchainImages(
                    swapchain, image_count, &image_filled,
                    reinterpret_cast<XrSwapchainImageBaseHeader*>(
                        images.data()));
                if (XR_FAILED(rc) || image_filled > image_count) {
                    out.reason =
                        "xrEnumerateSwapchainImages failed "
                        "(result " +
                        std::to_string(static_cast<int32_t>(rc)) +
                        ")";
                    out.images_per_eye.clear();
                    out.image_handles_per_eye.clear();
                    break;
                }
                out.images_per_eye.push_back(image_filled);
                // Keep the VkImage handles themselves (M19.16
                // clear leg), not just the count; a null or
                // repeated handle is the clear builder's to
                // name, never silently dropped here.
                std::vector<void*> handles;
                for (uint32_t i = 0; i < image_filled; ++i)
                    handles.push_back(images[i].image);
                out.image_handles_per_eye.push_back(handles);
            }
        }

        if (swapchain_observer &&
            swapchains.size() == inputs.eyes.size()) {
            XrSwapchainLiveHandles live_swapchains;
            live_swapchains.instance = live.instance;
            live_swapchains.session = live.session;
            live_swapchains.vk_device = live.vk_device;
            live_swapchains.vk_queue = live.vk_queue;
            live_swapchains.vk_instance = live.vk_instance;
            live_swapchains.vk_physical_device =
                live.vk_physical_device;
            live_swapchains.graphics_queue_count =
                live.graphics_queue_count;
            live_swapchains.graphics_queue_family =
                live.graphics_queue_family;
            live_swapchains.usage_flags = inputs.usage_flags;
            live_swapchains.format = inputs.format;
            for (XrSwapchain swapchain : swapchains)
                live_swapchains.swapchains.push_back(swapchain);
            live_swapchains.images_per_eye = out.images_per_eye;
            live_swapchains.images =
                out.image_handles_per_eye;
            live_swapchains.eyes = out.eyes;
            live_swapchains.plan = live.plan;
            live_swapchains.probe = live.probe;
            swapchain_observer(live_swapchains);
        }

        // Reverse-order teardown while the session is alive.
        for (auto it = swapchains.rbegin(); it != swapchains.rend();
             ++it) {
            if (XR_SUCCEEDED(xrDestroySwapchain(*it)))
                ++out.swapchains_destroyed;
        }
        if (out.swapchains_destroyed != out.swapchains_created &&
            out.reason.empty())
            out.reason = "xrDestroySwapchain failed for " +
                         std::to_string(out.swapchains_created -
                                        out.swapchains_destroyed) +
                         " swapchain(s)";
    };
    out.session_probe = probe_create_xr_vulkan_session(
        probe, loader, path, observer);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The session leg stopped before the observer ran; its
        // blockers/reason are the honest swapchain line too.
        out.blockers = out.session_probe.blockers;
        out.reason = out.session_probe.reason;
    }
    return out;
}

#else  // no OpenXR SDK at build time

XrSwapchainProbe probe_create_xr_swapchains(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrSwapchainObserver& swapchain_observer) {
    (void)path;
    (void)swapchain_observer;
    XrSwapchainProbe out;
    out.session_probe =
        probe_create_xr_vulkan_session(probe, loader);
    out.blockers = out.session_probe.blockers;
    out.reason = out.session_probe.reason;
    if (out.blockers.empty() && out.reason.empty())
        out.reason =
            "built without the OpenXR SDK — no swapchains attempted";
    return out;
}

#endif

}  // namespace lpoculus
