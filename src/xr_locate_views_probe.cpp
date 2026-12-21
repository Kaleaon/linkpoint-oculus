// xr_locate_views_probe.cpp — see xr_locate_views_probe.h.
//
// Pure half shared by both builds; live half only with
// LINKPOINT_OCULUS_HAVE_OPENXR (real loader, M19.2). All
// info/state structs are handed over through the local mirrors
// (the M19.11-M19.13 pattern), verified against the pinned
// 1.1.65 headers.
#include "linkpoint_oculus/xr_locate_views_probe.h"

#include <algorithm>
#include <cmath>

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#endif

namespace lpoculus {

std::string reference_space_type_name(int32_t type) {
    switch (type) {
        case kReferenceSpaceView: return "VIEW";
        case kReferenceSpaceLocal: return "LOCAL";
        case kReferenceSpaceStage: return "STAGE";
        default:
            return "reference space " + std::to_string(type);
    }
}

XrLocateViewsInputs build_xr_locate_views_inputs(
    const std::vector<int32_t>& enumerated_spaces,
    bool spaces_reported, bool session_present,
    int32_t view_configuration_type, int64_t display_time) {
    XrLocateViewsInputs inputs;
    inputs.view_configuration_type = view_configuration_type;
    inputs.display_time = display_time;
    if (!session_present)
        inputs.blockers.push_back("no XrSession created");
    if (view_configuration_type != kViewConfigPrimaryStereo)
        inputs.blockers.push_back(
            "primary-stereo view configuration not selected");
    if (display_time == 0)
        inputs.blockers.push_back(
            "predicted display time not reported");
    if (!spaces_reported) {
        inputs.blockers.push_back(
            "reference spaces not enumerated");
        return inputs;
    }
    const auto has = [&](int32_t type) {
        return std::find(enumerated_spaces.begin(),
                         enumerated_spaces.end(),
                         type) != enumerated_spaces.end();
    };
    if (has(kReferenceSpaceLocal)) {
        inputs.reference_space_type = kReferenceSpaceLocal;
    } else if (has(kReferenceSpaceView)) {
        inputs.reference_space_type = kReferenceSpaceView;
    } else {
        std::string listed;
        for (size_t i = 0; i < enumerated_spaces.size(); ++i) {
            if (i) listed += ", ";
            listed +=
                reference_space_type_name(enumerated_spaces[i]);
        }
        inputs.blockers.push_back(
            "neither LOCAL nor VIEW reference space enumerated"
            " (runtime offered: " +
            (listed.empty() ? std::string("none") : listed) +
            ")");
    }
    return inputs;
}

std::vector<std::string> validate_located_views(
    uint32_t reported_view_count,
    const std::vector<ViewMirror>& views,
    uint64_t view_state_flags) {
    std::vector<std::string> problems;
    if (reported_view_count != 2)
        problems.push_back(
            "expected 2 located views, runtime reported " +
            std::to_string(reported_view_count));
    if (views.size() != reported_view_count)
        problems.push_back(
            "located view count mismatch: reported " +
            std::to_string(reported_view_count) + ", returned " +
            std::to_string(views.size()));
    if ((view_state_flags & kViewStateOrientationValidBit) == 0)
        problems.push_back(
            "view orientation not flagged valid");
    for (size_t i = 0; i < views.size(); ++i) {
        const std::string eye =
            "view " + std::to_string(i) + " ";
        const PoseMirror& pose = views[i].pose;
        const QuaternionMirror& q = pose.orientation;
        if (!std::isfinite(q.x) || !std::isfinite(q.y) ||
            !std::isfinite(q.z) || !std::isfinite(q.w)) {
            problems.push_back(eye +
                               "orientation not finite");
        } else {
            const double norm = std::sqrt(
                static_cast<double>(q.x) * q.x +
                static_cast<double>(q.y) * q.y +
                static_cast<double>(q.z) * q.z +
                static_cast<double>(q.w) * q.w);
            if (std::fabs(norm - 1.0) > 1e-3)
                problems.push_back(
                    eye + "orientation not normalized");
        }
        if (!std::isfinite(pose.position.x) ||
            !std::isfinite(pose.position.y) ||
            !std::isfinite(pose.position.z))
            problems.push_back(eye + "position not finite");
        const FovMirror& fov = views[i].fov;
        if (!std::isfinite(fov.angle_left) ||
            !std::isfinite(fov.angle_right) ||
            !std::isfinite(fov.angle_up) ||
            !std::isfinite(fov.angle_down)) {
            problems.push_back(eye + "FOV not finite");
        } else {
            if (!(fov.angle_left < fov.angle_right))
                problems.push_back(
                    eye + "FOV left angle not below right");
            if (!(fov.angle_down < fov.angle_up))
                problems.push_back(
                    eye + "FOV down angle not below up");
        }
    }
    return problems;
}

std::string xr_locate_views_summary(
    const XrLocateViewsProbe& probe) {
    if (probe.views_validated) {
        std::string out =
            "OpenXR located views (probe): " +
            reference_space_type_name(probe.chosen_space_type) +
            " reference space created and " +
            (probe.reference_space_kept_alive
                 ? "kept alive for frame-end layer submission, "
                 : "destroyed, ") +
            std::to_string(probe.views.size()) +
            " views located and validated" +
            (probe.reference_space_kept_alive
                 ? ""
                 : ", zero layers submitted (nothing "
                   "rendered)");
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        std::string out = "OpenXR locate views failed: " +
                          (probe.reason.empty()
                               ? std::string("views not validated")
                               : probe.reason);
        if (probe.xr_result_reported)
            out += " (result " +
                   std::to_string(probe.xr_result) + ")";
        return out;
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR locate views not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR locate views not attempted: " +
               probe.reason;
    return "OpenXR locate views not attempted: " +
           xr_frame_summary(probe.frame_probe);
}

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

namespace {

bool fail(XrLocateViewsProbe* out, XrResult rc,
          const char* what) {
    out->xr_result_reported = true;
    out->xr_result = static_cast<int32_t>(rc);
    out->reason = what;
    return false;
}

}  // namespace

XrLocateViewsProbe probe_xr_locate_views(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrLocatedViewsObserver& located_observer,
    const XrAcquiredImagesObserver& acquired_observer,
    const XrFrameEndLayerProvider& frame_end_provider,
    bool keep_reference_space_alive, uint32_t max_frames,
    const XrFrameSessionHooks& session_hooks) {
    XrLocateViewsProbe out;
    XrFrameObserver observer =
        [&](const XrFrameLiveHandles& live) {
        const XrSession session =
            static_cast<XrSession>(live.session);
        // M19.19 loop: per-frame truth resets, so a later
        // frame can never inherit an earlier frame's
        // validated views or kept-alive space.
        out.views_validated = false;
        out.reference_space = nullptr;
        out.reference_space_kept_alive = false;
        out.reference_space_destroyed = false;

        // Bounded two-call enumeration.
        std::vector<int32_t> enumerated;
        uint32_t count = 0;
        XrResult rc = xrEnumerateReferenceSpaces(
            session, 0, &count, nullptr);
        if (XR_FAILED(rc)) {
            fail(&out, rc,
                 "xrEnumerateReferenceSpaces failed");
            return;
        }
        if (count > kLocateViewsMaxReferenceSpaces) {
            out.reason =
                "runtime reported " + std::to_string(count) +
                " reference spaces, above the bounded cap " +
                std::to_string(kLocateViewsMaxReferenceSpaces);
            return;
        }
        enumerated.resize(count);
        uint32_t written = 0;
        rc = xrEnumerateReferenceSpaces(
            session, count, &written,
            reinterpret_cast<XrReferenceSpaceType*>(
                enumerated.data()));
        if (XR_FAILED(rc)) {
            fail(&out, rc,
                 "xrEnumerateReferenceSpaces failed");
            return;
        }
        enumerated.resize(written);
        out.spaces_reported = true;
        out.spaces_enumerated = written;

        const XrLocateViewsInputs inputs =
            build_xr_locate_views_inputs(
                enumerated, true,
                session != XR_NULL_HANDLE,
                live.view_configuration_type,
                live.predicted_display_time);
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            return;
        }
        out.chosen_space_type = inputs.reference_space_type;

        ReferenceSpaceCreateInfoMirror create_info;
        create_info.reference_space_type =
            inputs.reference_space_type;
        XrSpace space = XR_NULL_HANDLE;
        out.attempted = true;
        rc = xrCreateReferenceSpace(
            session,
            reinterpret_cast<const XrReferenceSpaceCreateInfo*>(
                &create_info),
            &space);
        if (XR_FAILED(rc) || space == XR_NULL_HANDLE) {
            if (XR_SUCCEEDED(rc)) rc = XR_ERROR_RUNTIME_FAILURE;
            fail(&out, rc, "xrCreateReferenceSpace failed");
            return;
        }
        out.reference_space_created = true;

        // Locate, then destroy the space on every path before
        // returning (before xrEndFrame / session teardown).
        ViewLocateInfoMirror locate_info;
        locate_info.view_configuration_type =
            inputs.view_configuration_type;
        locate_info.display_time = inputs.display_time;
        locate_info.space = space;
        ViewStateMirror view_state;
        std::vector<ViewMirror> views(kLocateViewsCapacity);
        uint32_t view_count = 0;
        out.locate_attempted = true;
        rc = xrLocateViews(
            session,
            reinterpret_cast<const XrViewLocateInfo*>(
                &locate_info),
            reinterpret_cast<XrViewState*>(&view_state),
            kLocateViewsCapacity, &view_count,
            reinterpret_cast<XrView*>(views.data()));
        if (XR_FAILED(rc)) {
            fail(&out, rc, "xrLocateViews failed");
        } else {
            out.views_reported = view_count;
            out.view_state_flags = view_state.view_state_flags;
            const uint32_t returned =
                std::min(view_count, kLocateViewsCapacity);
            views.resize(returned);
            out.views = views;
            const std::vector<std::string> problems =
                validate_located_views(
                    view_count, views, out.view_state_flags);
            if (problems.empty()) {
                out.views_validated = true;
            } else {
                out.reason = problems[0];
                if (problems.size() > 1)
                    out.reason +=
                        " (+" +
                        std::to_string(problems.size() - 1) +
                        " more)";
            }
        }
        if (out.views_validated && located_observer)
            located_observer(live, space, out.views);
        // M19.18: a validated space the caller was handed may
        // outlive this observer so a projection layer naming
        // it can reach xrEndFrame; the frame-end cleanup
        // destroys it. Every other path destroys here.
        if (keep_reference_space_alive && out.views_validated &&
            located_observer) {
            out.reference_space = space;
            out.reference_space_kept_alive = true;
            return;
        }
        const XrResult destroy_rc = xrDestroySpace(space);
        if (XR_SUCCEEDED(destroy_rc)) {
            out.reference_space_destroyed = true;
        } else if (out.reason.empty()) {
            fail(&out, destroy_rc, "xrDestroySpace failed");
            out.views_validated = false;
        }
    };
    out.frame_probe = probe_xr_frame_cycle(
        probe, loader, path, observer, acquired_observer,
        frame_end_provider, max_frames, session_hooks);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The frame leg stopped before the observer ran; its
        // blockers/reason are the honest locate line too.
        out.blockers = out.frame_probe.blockers;
        out.reason = out.frame_probe.reason;
    }
    return out;
}

#else  // no OpenXR SDK at build time

XrLocateViewsProbe probe_xr_locate_views(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrLocatedViewsObserver& located_observer,
    const XrAcquiredImagesObserver& acquired_observer,
    const XrFrameEndLayerProvider& frame_end_provider,
    bool keep_reference_space_alive, uint32_t max_frames,
    const XrFrameSessionHooks&) {
    (void)located_observer;  // no SDK: never any live views
    (void)acquired_observer;  // no SDK: never any live images
    (void)frame_end_provider;  // no SDK: never a begun frame
    (void)keep_reference_space_alive;  // no SDK: no space
    XrLocateViewsProbe out;
    out.frame_probe = probe_xr_frame_cycle(
        probe, loader, path, XrFrameObserver{},
        XrAcquiredImagesObserver{},
        XrFrameEndLayerProvider{}, max_frames);
    out.blockers = out.frame_probe.blockers;
    out.reason = out.frame_probe.reason;
    if (out.blockers.empty() && out.reason.empty())
        out.reason =
            "built without the OpenXR SDK — no views located";
    return out;
}

#endif

}  // namespace lpoculus
