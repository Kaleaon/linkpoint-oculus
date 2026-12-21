// xr_layer_submit_probe.cpp — see xr_layer_submit_probe.h.
//
// Pure half shared by both builds. The live half rides the
// M19.17 clear probe's hooks: the layer is built in the
// located-views observer, the reference space is kept alive
// for the frame-end provider, and the provider submits only
// on a clear decision and destroys the space in cleanup.
#include "linkpoint_oculus/xr_layer_submit_probe.h"

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#endif

namespace lpoculus {

XrLayerSubmitDecision build_xr_layer_submit_decision(
    bool layer_built, bool reference_space_alive,
    bool should_render, uint32_t images_cleared,
    bool fence_signalled, uint32_t images_released) {
    XrLayerSubmitDecision decision;
    if (!layer_built)
        decision.blockers.push_back(
            "projection layer not built");
    if (!reference_space_alive)
        decision.blockers.push_back(
            "reference space not kept alive for submission");
    if (!should_render)
        decision.blockers.push_back(
            "runtime reported shouldRender false");
    if (images_cleared != 2)
        decision.blockers.push_back(
            "expected 2 cleared swapchain images, got " +
            std::to_string(images_cleared));
    if (!fence_signalled)
        decision.blockers.push_back(
            "clear fence not signalled");
    if (images_released != 2)
        decision.blockers.push_back(
            "expected 2 released swapchain images, got " +
            std::to_string(images_released));
    return decision;
}

std::string xr_layer_submit_summary(
    const XrLayerSubmitProbe& probe) {
    if (probe.layer_submitted && probe.frames_target > 1) {
        std::string out =
            "OpenXR projection layer submitted (probe): " +
            std::to_string(probe.layers_submitted) +
            (probe.layers_submitted == 1 ? " layer" : " layers") +
            " over " +
            std::to_string(probe.clear_probe.locate_probe
                               .frame_probe.frames_ended) +
            " of " + std::to_string(probe.frames_target) +
            " frames, " + std::to_string(probe.view_count) +
            " views, " +
            std::to_string(probe.reference_spaces_destroyed) +
            " reference spaces destroyed after xrEndFrame";
        const std::string& stop = probe.clear_probe.locate_probe
                                      .frame_probe
                                      .loop_stop_reason;
        if (!stop.empty()) out += "; stopped early: " + stop;
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.layer_submitted) {
        std::string out =
            "OpenXR projection layer submitted (probe): " +
            std::to_string(probe.layers_submitted) +
            (probe.layers_submitted == 1 ? " layer, "
                                         : " layers, ") +
            std::to_string(probe.view_count) + " views, " +
            std::to_string(probe.images_cleared) +
            " images cleared, fence signalled, reference "
            "space " +
            (probe.reference_space_destroyed
                 ? "destroyed after xrEndFrame"
                 : "not destroyed");
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        if (!probe.decision_blockers.empty()) {
            std::string out =
                "OpenXR projection layer not submitted "
                "(probe): " +
                probe.decision_blockers[0];
            if (probe.decision_blockers.size() > 1)
                out += " (+" +
                       std::to_string(
                           probe.decision_blockers.size() - 1) +
                       " more)";
            if (!probe.reason.empty())
                out += "; " + probe.reason;
            return out;
        }
        return "OpenXR layer submission failed: " +
               (probe.reason.empty()
                    ? std::string("layer not submitted")
                    : probe.reason);
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR layer submission not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR layer submission not attempted: " +
               probe.reason;
    return "OpenXR layer submission not attempted: " +
           xr_swapchain_clear_summary(probe.clear_probe);
}

XrLayerSubmitProbe probe_xr_layer_submit(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path, uint32_t max_frames) {
    XrLayerSubmitProbe out;
    out.frames_target = max_frames;
    // Layer state captured across the observers. `inputs` and
    // `layer` never move after the layer is materialised, so
    // layer.views keeps naming inputs.views at its final
    // address until the frame-end cleanup has run.
    XrProjectionLayerInputs inputs;
    CompositionLayerProjectionMirror layer;
    void* space = nullptr;
    XrSwapchainClearLiveState clear_state;

    XrLocatedViewsObserver located_observer =
        [&](const XrFrameLiveHandles& live, void* live_space,
            const std::vector<ViewMirror>& views) {
        out.attempted = true;
        // M19.19 loop: per-frame truth resets — a frame
        // whose layer fails to build must not submit the
        // previous frame's layer or name its dead space.
        out.layer_built = false;
        out.decision_ready = false;
        out.decision_blockers.clear();
        out.reference_space_destroyed = false;
        space = live_space;
        out.reference_space_kept_alive = live_space != nullptr;
        inputs = build_xr_projection_layer_inputs(
            live_space, views, live.swapchains, live.eyes);
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            out.reason = inputs.blockers[0];
            if (inputs.blockers.size() > 1)
                out.reason +=
                    " (+" +
                    std::to_string(inputs.blockers.size() - 1) +
                    " more)";
            return;
        }
        layer = inputs.layer_for(inputs.views.data());
        if (layer.type != kXrTypeCompositionLayerProjection ||
            layer.space != live_space || layer.view_count != 2 ||
            layer.views != inputs.views.data() ||
            layer.layer_flags != kCompositionLayerFlagsNone) {
            out.reason =
                "projection layer mirror does not name the "
                "built views";
            return;
        }
        out.layer_built = true;
        ++out.frames_layer_built;
        out.view_count = layer.view_count;
        out.eyes = live.eyes;
    };

    XrFrameEndLayerProvider frame_end_provider =
        [&](const XrFrameLiveHandles& live,
            const std::vector<uint32_t>& /*acquired_indices*/,
            uint32_t images_released) {
        out.images_cleared = clear_state.images_cleared;
        out.fence_signalled = clear_state.fence_signalled;
        out.images_released = images_released;
        const XrLayerSubmitDecision decision =
            build_xr_layer_submit_decision(
                out.layer_built, space != nullptr,
                live.should_render, clear_state.images_cleared,
                clear_state.fence_signalled, images_released);
        out.decision_ready = decision.submit();
        if (out.decision_ready) ++out.frames_decision_ready;
        out.decision_blockers = decision.blockers;
        XrFrameEndSubmission submission;
        if (decision.submit())
            submission.layers.push_back(&layer);
        // The kept-alive space dies here, after xrEndFrame,
        // whether the layer went out or the decision blocked
        // it. Captured by value: cleanup must not read state
        // the probe could have moved on from.
        void* space_to_destroy = space;
        space = nullptr;  // consumed by this frame's cleanup
        submission.cleanup = [&out, space_to_destroy]() {
            if (space_to_destroy == nullptr) return;
#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
            const XrResult rc = xrDestroySpace(
                static_cast<XrSpace>(space_to_destroy));
            if (XR_SUCCEEDED(rc)) {
                out.reference_space_destroyed = true;
                ++out.reference_spaces_destroyed;
            } else if (out.reason.empty()) {
                out.reason = "xrDestroySpace failed after "
                             "xrEndFrame (result " +
                             std::to_string(
                                 static_cast<int32_t>(rc)) +
                             ")";
            }
#else
            // No SDK: the provider never runs, so no space was
            // ever kept alive to destroy.
            out.reason =
                "reference space kept alive without the "
                "OpenXR SDK to destroy it";
#endif
        };
        return submission;
    };

    out.clear_probe = probe_xr_swapchain_clear(
        probe, loader, path, located_observer,
        frame_end_provider, /*keep_reference_space_alive=*/true,
        &clear_state, max_frames);
    // The frame leg's own count is the submission truth.
    const XrFrameProbe& frame =
        out.clear_probe.locate_probe.frame_probe;
    out.layers_submitted = frame.layers_submitted;
    out.layer_submitted = frame.layers_submitted > 0 &&
                          out.frames_decision_ready > 0;
    if (out.frames_decision_ready > 0 && !out.layer_submitted &&
        out.reason.empty())
        out.reason = frame.reason.empty()
                         ? "xrEndFrame did not submit the layer"
                         : frame.reason;
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The clear leg stopped before the located observer
        // ran; its blockers/reason are the honest line too.
        out.blockers = out.clear_probe.blockers;
        out.reason = out.clear_probe.reason;
    }
    return out;
}

}  // namespace lpoculus
