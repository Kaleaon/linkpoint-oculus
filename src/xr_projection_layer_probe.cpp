// xr_projection_layer_probe.cpp — see
// xr_projection_layer_probe.h.
//
// Pure half shared by both builds; the live half rides the
// M19.14 locate-views probe's observer hook, so it needs no
// OpenXR calls of its own — the layer is built from handles
// the earlier legs already proved live, and not submitted.
#include "linkpoint_oculus/xr_projection_layer_probe.h"

#include <limits>

namespace lpoculus {

CompositionLayerProjectionMirror
XrProjectionLayerInputs::layer_for(
    const CompositionLayerProjectionViewMirror* views_array)
    const {
    CompositionLayerProjectionMirror layer;
    layer.layer_flags = layer_flags;
    layer.space = space;
    layer.view_count =
        static_cast<uint32_t>(views.size());
    layer.views = views_array;
    return layer;
}

XrProjectionLayerInputs build_xr_projection_layer_inputs(
    void* space, const std::vector<ViewMirror>& located_views,
    const std::vector<void*>& swapchains,
    const std::vector<SwapchainEyeInputs>& eyes) {
    XrProjectionLayerInputs inputs;
    inputs.space = space;
    if (space == nullptr)
        inputs.blockers.push_back(
            "no reference space for the projection layer");
    if (located_views.size() != 2) {
        inputs.blockers.push_back(
            "expected 2 located views for the projection "
            "layer, got " +
            std::to_string(located_views.size()));
    } else {
        // The located views must still pass M19.14's own
        // validation; a layer is never built on poses/FOVs
        // that leg would have rejected.
        const std::vector<std::string> problems =
            validate_located_views(
                2, located_views,
                kViewStateOrientationValidBit);
        for (const std::string& problem : problems)
            inputs.blockers.push_back(problem);
    }
    if (swapchains.size() != 2) {
        inputs.blockers.push_back(
            "expected 2 swapchains for the projection layer, "
            "got " +
            std::to_string(swapchains.size()));
    } else {
        for (size_t i = 0; i < swapchains.size(); ++i)
            if (swapchains[i] == nullptr)
                inputs.blockers.push_back(
                    "swapchain " + std::to_string(i) +
                    " handle is null");
        if (swapchains[0] != nullptr &&
            swapchains[0] == swapchains[1])
            inputs.blockers.push_back(
                "both eyes name the same swapchain");
    }
    if (eyes.size() != 2) {
        inputs.blockers.push_back(
            "expected 2 swapchain extents for the projection "
            "layer, got " +
            std::to_string(eyes.size()));
    } else {
        const uint32_t rect_max = static_cast<uint32_t>(
            std::numeric_limits<int32_t>::max());
        for (size_t i = 0; i < eyes.size(); ++i) {
            const std::string eye =
                "eye " + std::to_string(i) + " ";
            if (eyes[i].width == 0 || eyes[i].height == 0)
                inputs.blockers.push_back(
                    eye + "swapchain extent is zero");
            else if (eyes[i].width > rect_max ||
                     eyes[i].height > rect_max)
                inputs.blockers.push_back(
                    eye +
                    "swapchain extent exceeds XrRect2Di");
        }
    }
    if (!inputs.blockers.empty()) return inputs;

    inputs.views.resize(2);
    for (size_t i = 0; i < 2; ++i) {
        CompositionLayerProjectionViewMirror& view =
            inputs.views[i];
        view.pose = located_views[i].pose;
        view.fov = located_views[i].fov;
        view.sub_image.swapchain = swapchains[i];
        view.sub_image.image_rect.offset_x = 0;
        view.sub_image.image_rect.offset_y = 0;
        view.sub_image.image_rect.extent_width =
            static_cast<int32_t>(eyes[i].width);
        view.sub_image.image_rect.extent_height =
            static_cast<int32_t>(eyes[i].height);
        view.sub_image.image_array_index = 0;
    }
    return inputs;
}

std::string xr_projection_layer_summary(
    const XrProjectionLayerProbe& probe) {
    if (probe.layer_built) {
        std::string out =
            "OpenXR projection layer built (probe): " +
            std::to_string(probe.view_count) + " views";
        if (probe.eyes.size() == 2)
            out += ", " +
                   std::to_string(probe.eyes[0].width) + "x" +
                   std::to_string(probe.eyes[0].height) +
                   " / " +
                   std::to_string(probe.eyes[1].width) + "x" +
                   std::to_string(probe.eyes[1].height) +
                   " per eye";
        out +=
            ", not submitted by the standalone projection "
            "leg (submission is the M19.18 leg)";
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        return "OpenXR projection layer failed: " +
               (probe.reason.empty()
                    ? std::string("layer not built")
                    : probe.reason);
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR projection layer not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR projection layer not attempted: " +
               probe.reason;
    return "OpenXR projection layer not attempted: " +
           xr_locate_views_summary(probe.locate_probe);
}

XrProjectionLayerProbe probe_xr_projection_layer(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path) {
    XrProjectionLayerProbe out;
    XrLocatedViewsObserver observer =
        [&](const XrFrameLiveHandles& live, void* space,
            const std::vector<ViewMirror>& views) {
        out.attempted = true;
        const XrProjectionLayerInputs inputs =
            build_xr_projection_layer_inputs(
                space, views, live.swapchains, live.eyes);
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
        // Materialise the layer mirror at the views array's
        // final address and check it names what was built —
        // the exact struct xrEndFrame will take once the
        // clear leg makes submission honest.
        const CompositionLayerProjectionMirror layer =
            inputs.layer_for(inputs.views.data());
        if (layer.type != kXrTypeCompositionLayerProjection ||
            layer.space != space || layer.view_count != 2 ||
            layer.views != inputs.views.data() ||
            layer.layer_flags != kCompositionLayerFlagsNone) {
            out.reason =
                "projection layer mirror does not name the "
                "built views";
            return;
        }
        out.layer_built = true;
        out.view_count = layer.view_count;
        out.eyes = live.eyes;
    };
    out.locate_probe =
        probe_xr_locate_views(probe, loader, path, observer);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The locate leg stopped before the observer ran; its
        // blockers/reason are the honest layer line too.
        out.blockers = out.locate_probe.blockers;
        out.reason = out.locate_probe.reason;
    }
    return out;
}

}  // namespace lpoculus
