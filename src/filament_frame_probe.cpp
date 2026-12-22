// filament_frame_probe.cpp — see filament_frame_probe.h.
//
// Rides the M19.17 clear probe: session hooks create /
// destroy the Engine around the frame loop, the located
// observer builds the layer and (once) the scene, the
// extra acquired-images observer runs the coordinator's
// Filament sequence in the write window and suppresses
// the clear only on a proven write, and the frame-end
// provider submits on the coordinator's decision.
// Without Filament linked the coordinator blocks by name
// every frame and the clear fallback is exactly the
// M19.18/M19.19 submitted clear. M19.30: the same hooks
// attach/tear down an XrTouchSession in this session
// and the located observer syncs it per begun frame,
// so sustained --vr reads Touch where it renders.
// M19.31: the located observer applies each converted
// frame's locomotion intent to the camera offset
// state; the acquired observer's plan composes it.
// M19.32: a fired teleport's aim is built there from
// the firing hand + this frame's located views.
// M19.35: each converted frame's aim-ray plan is built
// there too and fed to the scene in the acquired
// observer before the eyes render. M19.36: the panel
// interaction updates there from the same rays +
// triggers; its colour state feeds the scene beside
// the rays. M19.39: the teleport landing marker is
// built there too, against the pre-frame locomotion
// snapshot, and fed to the scene the same way.
// M19.40: the ground grid is static scene content;
// the probe only records its creation. M19.41: the
// controller grip proxies are built there too, from
// the original ray plan (not the rays-toggle-hidden
// scene copy), and fed to the scene beside the rays.
// M19.43: the origin / north marker is static scene
// content like the grid; the probe only records its
// creation. M19.44: same for the distance rings.
// M19.45: same for the cardinal pillars.
// M19.46: same for the compass letters.
// M19.47: same for the corner posts.
// M19.48: same for the edge rails.
// M19.49: same for the floor strips.
// M19.50: same for the corner caps.
// M19.51: same for the teleport range ring.
// M19.52: same for the distance labels.
// M19.53: same for the height ruler.
// M19.54: same for the height labels.
#include "linkpoint_oculus/filament_frame_probe.h"

#include "linkpoint_oculus/filament_controller_plan.h"
#include "linkpoint_oculus/filament_panel_plan.h"
#include "linkpoint_oculus/filament_ray_plan.h"
#include "linkpoint_oculus/filament_teleport_marker_plan.h"

#include <cstdio>
#include <memory>
#include <utility>

#if defined(_WIN32)
// NOMINMAX: windows.h's min/max macros break Filament's
// headers (utils/bitset.h numeric_limits::max) when this
// TU includes them below — CI filament-windows caught it.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#endif

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
#include "linkpoint_oculus/filament_engine.h"
#include "linkpoint_oculus/filament_scene.h"
#endif

namespace lpoculus {
namespace {

std::string loader_path_for(const VulkanLoaderProbe& loader,
                            const std::string& path) {
    return !path.empty() ? path
           : !loader.loader_name.empty()
               ? loader.loader_name
#if defined(_WIN32)
               : "vulkan-1.dll";
#else
               : "libvulkan.so.1";
#endif
}

std::string join_first(const std::vector<std::string>& blockers) {
    if (blockers.empty()) return "";
    std::string out = blockers[0];
    if (blockers.size() > 1)
        out += " (+" +
               std::to_string(blockers.size() - 1) + " more)";
    return out;
}

// vkWaitSemaphores through the dynamically loaded Vulkan
// loader (the clear leg's pattern; no Vulkan headers in
// the shell). Bounded; false names why in `error`.
bool wait_semaphores(void* vk_device,
                     const std::vector<void*>& semaphores,
                     const std::string& loader_path,
                     std::string* error) {
    if (semaphores.empty()) return true;
#if defined(_WIN32)
    const std::wstring wpath(loader_path.begin(),
                             loader_path.end());
    HMODULE library = LoadLibraryW(wpath.c_str());
    if (!library) {
        *error = "LoadLibrary(" + loader_path + ") failed";
        return false;
    }
    const auto wait = reinterpret_cast<int32_t (*)(
        void*, uint32_t, void* const*, uint32_t, uint64_t)>(
        GetProcAddress(library, "vkWaitSemaphores"));
#else
    void* library =
        dlopen(loader_path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        const char* dl = dlerror();  // once — second is NULL
        *error = dl ? dl : "dlopen(" + loader_path + ") failed";
        return false;
    }
    const auto wait = reinterpret_cast<int32_t (*)(
        void*, uint32_t, void* const*, uint32_t, uint64_t)>(
        dlsym(library, "vkWaitSemaphores"));
#endif
    if (!wait) {
        *error =
            "Vulkan loader does not export vkWaitSemaphores";
#if defined(_WIN32)
        FreeLibrary(library);
#else
        dlclose(library);
#endif
        return false;
    }
    const int32_t rc = wait(
        vk_device, static_cast<uint32_t>(semaphores.size()),
        semaphores.data(), 1,
        kFilamentFrameSemaphoreTimeoutNs);
#if defined(_WIN32)
    FreeLibrary(library);
#else
    dlclose(library);
#endif
    if (rc != 0) {
        *error = "vkWaitSemaphores failed (VkResult " +
                 std::to_string(rc) + ")";
        return false;
    }
    return true;
}

}  // namespace

// Fixed 2-decimal formatting for summary offsets;
// -0.00 normalises to 0.00.
static std::string format_fixed2(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    std::string out = buffer;
    if (out == "-0.00") out = "0.00";
    return out;
}

// M19.31: the locomotion-application segment, appended
// after the Touch segment in every summary shape. When
// Touch attached, it names applied frames and the final
// offset/yaw; M19.32 adds fired teleports landed vs
// stripped, the last strip's blocker named. When
// nothing applied it says so plainly — never an
// implied camera move.
static std::string locomotion_segment(
    const FilamentFrameProbe& probe) {
    if (!probe.touch.attached &&
        probe.locomotion_frames_applied == 0 &&
        probe.locomotion_frames_refused == 0 &&
        probe.locomotion_recenter_frames == 0)
        return ", locomotion not applied";
    std::string out =
        ", locomotion applied " +
        std::to_string(probe.locomotion_frames_applied) +
        " frame(s), offset (" +
        format_fixed2(probe.locomotion_offset[0]) + ", " +
        format_fixed2(probe.locomotion_offset[2]) +
        ") m yaw " +
        format_fixed2(probe.locomotion_yaw_degrees) +
        " deg, teleport applied " +
        std::to_string(
            probe.locomotion_teleport_applied_frames) +
        " frame(s), not applied " +
        std::to_string(
            probe.locomotion_teleport_not_applied_frames) +
        " frame(s)";
    if (probe.locomotion_teleport_not_applied_frames > 0 &&
        !probe.locomotion_last_teleport_blocker.empty())
        out += " (last: " +
               probe.locomotion_last_teleport_blocker + ")";
    if (probe.locomotion_frames_refused > 0)
        out += ", locomotion refused " +
               std::to_string(
                   probe.locomotion_frames_refused) +
               " frame(s)";
    if (probe.locomotion_recenter_frames > 0)
        out += ", recentered " +
               std::to_string(
                   probe.locomotion_recenter_frames) +
               " frame(s)";
    return out;
}

// M19.35: the aim-ray segment, appended after the
// locomotion segment in every summary shape. Counts
// cover rendered frames only; when no rendered frame
// carried a ray decision it says not shown plainly,
// naming the last hidden blocker when a converted
// frame recorded one.
static std::string aim_ray_segment(
    const FilamentFrameProbe& probe) {
    const uint32_t shown = probe.aim_ray_left_shown_frames +
                           probe.aim_ray_right_shown_frames;
    const uint32_t hidden =
        probe.aim_ray_left_hidden_frames +
        probe.aim_ray_right_hidden_frames;
    if (shown == 0 && hidden == 0) {
        std::string out = ", aim rays not shown";
        if (!probe.aim_ray_last_blocker.empty())
            out += " (last: " + probe.aim_ray_last_blocker +
                   ")";
        return out;
    }
    std::string out =
        ", aim rays shown left " +
        std::to_string(probe.aim_ray_left_shown_frames) +
        " frame(s), right " +
        std::to_string(probe.aim_ray_right_shown_frames) +
        " frame(s), hidden left " +
        std::to_string(probe.aim_ray_left_hidden_frames) +
        " frame(s), right " +
        std::to_string(probe.aim_ray_right_hidden_frames) +
        " frame(s)";
    if (hidden > 0 && !probe.aim_ray_last_blocker.empty())
        out += " (last: " + probe.aim_ray_last_blocker + ")";
    return out;
}

// M19.36: the panel segment, appended after the
// aim-ray segment in every summary shape. Counts
// cover rendered frames only; no rendered hover or
// click says not hovered plainly.
static std::string panel_segment(
    const FilamentFrameProbe& probe) {
    if (probe.panel_left_hover_frames == 0 &&
        probe.panel_right_hover_frames == 0 &&
        probe.panel_presses == 0 &&
        probe.panel_clicks == 0)
        return ", panel not hovered";
    std::string out =
        ", panel hover left " +
        std::to_string(probe.panel_left_hover_frames) +
        " frame(s), right " +
        std::to_string(probe.panel_right_hover_frames) +
        " frame(s), " +
        std::to_string(probe.panel_presses) +
        " press(es), " +
        std::to_string(probe.panel_clicks) + " click(s)";
    // M19.37: button clicks + final toggles, named
    // whenever the panel was touched at all.
    out += ", buttons spin " +
           std::to_string(probe.panel_button_clicks[0]) +
           "/rays " +
           std::to_string(probe.panel_button_clicks[1]) +
           "/cube " +
           std::to_string(probe.panel_button_clicks[2]) +
           " click(s), spin " +
           (probe.panel_toggles[0] ? "on" : "off") +
           ", rays " +
           (probe.panel_toggles[1] ? "on" : "off") +
           ", cube " +
           (probe.panel_toggles[2] ? "on" : "off");
    return out;
}

// M19.39: the teleport-marker segment, appended
// after the panel segment in every summary shape.
// Counts cover rendered frames only; when no rendered
// frame carried a marker decision it says not shown
// plainly, naming the last armed-but-unshown blocker
// when a converted frame recorded one.
static std::string teleport_marker_segment(
    const FilamentFrameProbe& probe) {
    if (probe.teleport_marker_shown_frames == 0 &&
        probe.teleport_marker_hidden_frames == 0) {
        std::string out = ", teleport marker not shown";
        if (!probe.teleport_marker_last_blocker.empty())
            out += " (last: " +
                   probe.teleport_marker_last_blocker + ")";
        return out;
    }
    std::string out =
        ", teleport marker shown " +
        std::to_string(probe.teleport_marker_shown_frames) +
        " frame(s), hidden " +
        std::to_string(
            probe.teleport_marker_hidden_frames) +
        " frame(s)";
    if (probe.teleport_marker_hidden_frames > 0 &&
        !probe.teleport_marker_last_blocker.empty())
        out += " (last: " +
               probe.teleport_marker_last_blocker + ")";
    return out;
}

// M19.40: the ground-grid segment, appended after
// the teleport-marker segment in every summary
// shape. The grid is static and in the scene from
// creation, so there is no per-frame count: created
// says in scene, otherwise not created plainly.
static std::string ground_grid_segment(
    const FilamentFrameProbe& probe) {
    return probe.ground_grid_created
               ? ", ground grid in scene"
               : ", ground grid not created";
}

// M19.41: the controller-grip segment, appended
// after the ground-grid segment in every summary
// shape. Counts cover rendered frames only; when no
// rendered frame carried a grip decision it says
// not shown plainly, naming the last hidden blocker
// when a converted frame recorded one.
static std::string controller_grip_segment(
    const FilamentFrameProbe& probe) {
    const uint32_t shown =
        probe.controller_grip_left_shown_frames +
        probe.controller_grip_right_shown_frames;
    const uint32_t hidden =
        probe.controller_grip_left_hidden_frames +
        probe.controller_grip_right_hidden_frames;
    if (shown == 0 && hidden == 0) {
        std::string out = ", controller grips not shown";
        if (!probe.controller_grip_last_blocker.empty())
            out += " (last: " +
                   probe.controller_grip_last_blocker +
                   ")";
        return out;
    }
    std::string out =
        ", controller grips shown left " +
        std::to_string(
            probe.controller_grip_left_shown_frames) +
        " frame(s), right " +
        std::to_string(
            probe.controller_grip_right_shown_frames) +
        " frame(s), hidden left " +
        std::to_string(
            probe.controller_grip_left_hidden_frames) +
        " frame(s), right " +
        std::to_string(
            probe.controller_grip_right_hidden_frames) +
        " frame(s)";
    if (hidden > 0 &&
        !probe.controller_grip_last_blocker.empty())
        out += " (last: " +
               probe.controller_grip_last_blocker + ")";
    return out;
}

// M19.43: the origin-marker segment, appended after
// the controller-grip segment in every summary
// shape. The arrow is static and in the scene from
// creation, so there is no per-frame count: created
// says in scene, otherwise not created plainly.
static std::string origin_marker_segment(
    const FilamentFrameProbe& probe) {
    return probe.origin_marker_created
               ? ", origin marker in scene"
               : ", origin marker not created";
}

// M19.44: the distance-rings segment, appended
// after the origin-marker segment in every summary
// shape. The rings are static and in the scene from
// creation, so there is no per-frame count: created
// says in scene, otherwise not created plainly.
static std::string distance_rings_segment(
    const FilamentFrameProbe& probe) {
    return probe.distance_rings_created
               ? ", distance rings in scene"
               : ", distance rings not created";
}

// M19.45: the cardinal-pillars segment, appended
// after the distance-rings segment in every summary
// shape. The pillars are static and in the scene
// from creation, so there is no per-frame count:
// created says in scene, otherwise not created
// plainly.
static std::string cardinal_pillars_segment(
    const FilamentFrameProbe& probe) {
    return probe.cardinal_pillars_created
               ? ", cardinal pillars in scene"
               : ", cardinal pillars not created";
}

// M19.46: the compass-letters segment, appended
// after the cardinal-pillars segment in every
// summary shape. The letters are static and in
// the scene from creation, so there is no
// per-frame count: created says in scene,
// otherwise not created plainly.
static std::string compass_letters_segment(
    const FilamentFrameProbe& probe) {
    return probe.compass_letters_created
               ? ", compass letters in scene"
               : ", compass letters not created";
}

// M19.47: the corner-posts segment, appended
// after the compass-letters segment in every
// summary shape. The posts are static and in the
// scene from creation, so there is no per-frame
// count: created says in scene, otherwise not
// created plainly.
static std::string corner_posts_segment(
    const FilamentFrameProbe& probe) {
    return probe.corner_posts_created
               ? ", corner posts in scene"
               : ", corner posts not created";
}

// M19.48: the edge-rails segment, appended
// after the corner-posts segment in every
// summary shape. The rails are static and in the
// scene from creation, so there is no per-frame
// count: created says in scene, otherwise not
// created plainly.
static std::string edge_rails_segment(
    const FilamentFrameProbe& probe) {
    return probe.edge_rails_created
               ? ", edge rails in scene"
               : ", edge rails not created";
}

// M19.49: the floor-strips segment, appended
// after the edge-rails segment in every
// summary shape. The strips are static and in
// the scene from creation, so there is no
// per-frame count: created says in scene,
// otherwise not created plainly.
static std::string floor_strips_segment(
    const FilamentFrameProbe& probe) {
    return probe.floor_strips_created
               ? ", floor strips in scene"
               : ", floor strips not created";
}

// M19.50: the corner-caps segment, appended
// after the floor-strips segment in every
// summary shape. The caps are static and in
// the scene from creation, so there is no
// per-frame count: created says in scene,
// otherwise not created plainly.
static std::string corner_caps_segment(
    const FilamentFrameProbe& probe) {
    return probe.corner_caps_created
               ? ", corner caps in scene"
               : ", corner caps not created";
}

// M19.51: the teleport-range-ring segment,
// appended after the corner-caps segment in
// every summary shape. The ring is static and
// in the scene from creation, so there is no
// per-frame count: created says in scene,
// otherwise not created plainly.
static std::string teleport_range_ring_segment(
    const FilamentFrameProbe& probe) {
    return probe.teleport_range_ring_created
               ? ", teleport range ring in scene"
               : ", teleport range ring not created";
}

// M19.52: the distance-labels segment, appended
// after the teleport-range-ring segment in every
// summary shape. The labels are static and in
// the scene from creation, so there is no
// per-frame count: created says in scene,
// otherwise not created plainly.
static std::string distance_labels_segment(
    const FilamentFrameProbe& probe) {
    return probe.distance_labels_created
               ? ", distance labels in scene"
               : ", distance labels not created";
}

// M19.53: the height-ruler segment, appended
// after the distance-labels segment in every
// summary shape. The pole is static and in the
// scene from creation, so there is no per-frame
// count: created says in scene, otherwise not
// created plainly.
static std::string height_ruler_segment(
    const FilamentFrameProbe& probe) {
    return probe.height_ruler_created
               ? ", height ruler in scene"
               : ", height ruler not created";
}

// M19.54: the height-labels segment, appended
// after the height-ruler segment in every
// summary shape. The labels are static and in
// the scene from creation, so there is no
// per-frame count: created says in scene,
// otherwise not created plainly.
static std::string height_labels_segment(
    const FilamentFrameProbe& probe) {
    return probe.height_labels_created
               ? ", height labels in scene"
               : ", height labels not created";
}

// M19.30: the joined Touch outcome as a summary
// segment, appended to every filament_frame_summary
// shape so the line always says whether Touch synced
// in this session, failed, or was never attempted.
// `name_reason` is false only on the not-attempted
// shape, whose blocker is already the line's subject.
// M19.31: the locomotion segment rides along in every
// shape; M19.35: the aim-ray segment after it;
// M19.36: the panel segment last.
static std::string touch_segment(
    const FilamentFrameProbe& probe,
    bool name_reason = true) {
    const XrTouchActionsProbe& touch = probe.touch;
    if (touch.attached) {
        std::string out =
            ", Touch synced " +
            std::to_string(touch.frames_synced) +
            " frame(s), converted " +
            std::to_string(touch.frames_converted) +
            ", locomotion intent " +
            std::to_string(probe.touch_locomotion_frames) +
            " frame(s)";
        out += touch.torn_down ? ", Touch torn down"
                               : ", Touch not torn down";
        out += locomotion_segment(probe);
        out += aim_ray_segment(probe);
        out += panel_segment(probe);
        out += teleport_marker_segment(probe);
        out += ground_grid_segment(probe);
        out += controller_grip_segment(probe);
        out += origin_marker_segment(probe);
        out += distance_rings_segment(probe);
        out += cardinal_pillars_segment(probe);
        out += compass_letters_segment(probe);
        out += corner_posts_segment(probe);
        out += edge_rails_segment(probe);
        out += floor_strips_segment(probe);
        out += corner_caps_segment(probe);
        out += teleport_range_ring_segment(probe);
        out += distance_labels_segment(probe);
        out += height_ruler_segment(probe);
        out += height_labels_segment(probe);
        return out;
    }
    if (touch.attempted) {
        std::string out =
            ", Touch failed: " +
            (touch.reason.empty()
                 ? std::string("setup incomplete")
                 : touch.reason);
        if (touch.xr_result_reported)
            out += " (result " +
                   std::to_string(touch.xr_result) + ")";
        out += locomotion_segment(probe);
        out += aim_ray_segment(probe);
        out += panel_segment(probe);
        out += teleport_marker_segment(probe);
        out += ground_grid_segment(probe);
        out += controller_grip_segment(probe);
        out += origin_marker_segment(probe);
        out += distance_rings_segment(probe);
        out += cardinal_pillars_segment(probe);
        out += compass_letters_segment(probe);
        out += corner_posts_segment(probe);
        out += edge_rails_segment(probe);
        out += floor_strips_segment(probe);
        out += corner_caps_segment(probe);
        out += teleport_range_ring_segment(probe);
        out += distance_labels_segment(probe);
        out += height_ruler_segment(probe);
        out += height_labels_segment(probe);
        return out;
    }
    std::string out = ", Touch not attempted";
    if (name_reason) {
        if (!touch.blockers.empty())
            out += ": " + join_first(touch.blockers);
        else if (!touch.reason.empty())
            out += ": " + touch.reason;
        else
            out += ": no Touch setup ran";
    }
    out += locomotion_segment(probe);
    out += aim_ray_segment(probe);
    out += panel_segment(probe);
    out += teleport_marker_segment(probe);
    out += ground_grid_segment(probe);
    out += controller_grip_segment(probe);
    out += origin_marker_segment(probe);
    out += distance_rings_segment(probe);
    out += cardinal_pillars_segment(probe);
    out += compass_letters_segment(probe);
    out += corner_posts_segment(probe);
    out += edge_rails_segment(probe);
    out += floor_strips_segment(probe);
    out += corner_caps_segment(probe);
    out += teleport_range_ring_segment(probe);
    out += distance_labels_segment(probe);
    out += height_ruler_segment(probe);
    out += height_labels_segment(probe);
    return out;
}

std::string filament_frame_summary(
    const FilamentFrameProbe& probe) {
    if (probe.layer_submitted &&
        probe.frames_filament_rendered > 0) {
        std::string out =
            "Filament frame submitted (probe): scene "
            "content over " +
            std::to_string(probe.frames_filament_rendered) +
            " of " + std::to_string(probe.frames_target) +
            " frames, head-pose cameras, presents "
            "verified";
        if (probe.depth_created)
            out += ", platform depth format " +
                   std::to_string(probe.depth_format);
        if (probe.cube_created) out += ", spike cube";
        if (probe.frames_fallback_cleared > 0)
            out += ", " +
                   std::to_string(
                       probe.frames_fallback_cleared) +
                   " fallback-cleared";
        out += probe.engine_destroyed
                   ? ", Engine/scene destroyed"
                   : ", Engine/scene not destroyed";
        out += touch_segment(probe);
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.layer_submitted) {
        std::string out =
            "Filament frame fallback (probe): clear "
            "content submitted over " +
            std::to_string(probe.frames_fallback_cleared) +
            " of " + std::to_string(probe.frames_target) +
            " frames";
        out += touch_segment(probe);
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        std::string out =
            "Filament frame not submitted (probe): ";
        out += probe.decision_blockers.empty()
                   ? (probe.reason.empty()
                          ? std::string("no layer submitted")
                          : probe.reason)
                   : join_first(probe.decision_blockers);
        if (!probe.decision_blockers.empty() &&
            !probe.reason.empty())
            out += "; " + probe.reason;
        out += touch_segment(probe);
        return out;
    }
    if (!probe.blockers.empty())
        return "Filament frame not attempted: " +
               join_first(probe.blockers) +
               touch_segment(probe, false);
    if (!probe.reason.empty())
        return "Filament frame not attempted: " +
               probe.reason + touch_segment(probe, false);
    return "Filament frame not attempted: " +
           xr_swapchain_clear_summary(probe.clear_probe) +
           touch_segment(probe, false);
}

FilamentFrameProbe probe_filament_frame(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path, uint32_t max_frames) {
    FilamentFrameProbe out;
    out.frames_target = max_frames;
    // M19.30: Touch joined into this leg's session.
    XrTouchSession touch;
    // M19.31: camera locomotion offset accumulated from
    // converted frames' intent (filament_frame_plan.h).
    FilamentLocomotionState locomotion;
    // M19.35: this frame's aim-ray plan, built in the
    // located observer from the converted frame and fed
    // to the scene in the acquired observer. Starts (and
    // resets on a non-converted frame) hidden: no aim
    // truth, no ray.
    auto hidden_rays = [](const char* why) {
        FilamentRayFramePlan plan;
        plan.hands[kLeftHand].blocker =
            std::string("left ") + why;
        plan.hands[kRightHand].blocker =
            std::string("right ") + why;
        return plan;
    };
    FilamentRayFramePlan ray_frame =
        hidden_rays("aim not read yet");
    // M19.41: this frame's controller-grip plan,
    // built in the located observer from the
    // ORIGINAL ray_frame (before the rays toggle
    // hides the scene copy in the acquired observer)
    // and fed to the scene beside the rays. Starts
    // hidden with the rays: no aim truth, no grip.
    FilamentControllerFramePlan grip_frame =
        build_filament_controller_frame_plan(ray_frame);
    // M19.36: panel interaction state across frames
    // (two UiPointers, panel added once) and this
    // frame's outcome, held until a present-verified
    // rendered frame counts it.
    FilamentPanelInteraction panel;
    FilamentPanelFrameOutcome panel_outcome;
    // M19.39: this frame's teleport-marker plan, built
    // in the located observer against the pre-frame
    // locomotion snapshot and fed to the scene in the
    // acquired observer. Starts (and resets on a
    // non-converted frame) hidden: no armed truth, no
    // ring.
    auto hidden_marker = [](const char* why) {
        FilamentTeleportMarkerFramePlan plan;
        plan.blocker = why;
        return plan;
    };
    FilamentTeleportMarkerFramePlan marker_frame =
        hidden_marker("teleport marker not read yet");
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
    out.filament_linked = true;
    auto engine = std::make_unique<XrFilamentEngine>();
    auto scene = std::make_unique<XrFilamentScene>();
#endif

    FilamentSeamPlan seam;
    FilamentScenePlan scene_plan;
    std::vector<ViewMirror> frame_views;
    XrProjectionLayerInputs inputs;
    CompositionLayerProjectionMirror layer;
    void* space = nullptr;
    bool layer_built = false;
    XrSwapchainClearLiveState clear_state;
    // Per-frame coordinator truth, reset in the located
    // and acquired observers so no frame inherits an
    // earlier frame's write.
    uint32_t eyes_rendered = 0;
    uint32_t presents_recorded = 0;
    bool finished_waited = false;

    auto note_reason = [&out](const std::string& reason) {
        if (out.reason.empty() && !reason.empty())
            out.reason = reason;
    };

    XrFrameSessionHooks hooks;
    hooks.setup = [&](const XrSwapchainLiveHandles& live) {
        // Touch first, unconditionally: attach must
        // precede the READY wait, and input must sync
        // even when the seam blocks / Filament is not
        // linked and every frame clear-fallbacks. A
        // Touch setup failure rolls back by name inside
        // the session and never blocks the Engine.
        touch.setup(live);
        seam = build_filament_seam_plan(
            live.vk_instance, live.vk_physical_device,
            live.vk_device, live.graphics_queue_family,
            live.graphics_queue_count, live.format,
            live.usage_flags, live.eyes, live.images,
            out.filament_linked);
        if (!seam.ready()) {
            out.blockers = seam.blockers;
            note_reason(join_first(seam.blockers));
            return;
        }
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
        out.engine_attempted = true;
        const FilamentEngineDecision created =
            engine->create(seam,
                           loader_path_for(loader, path));
        if (created.ok() &&
            engine->state() ==
                FilamentEngineState::kSwapchainsLive) {
            out.engine_created = true;
            out.depth_created = engine->depth_created();
            out.depth_format = engine->depth_format();
        } else {
            note_reason(
                "Filament Engine creation failed: " +
                join_first(created.blockers));
        }
#endif
    };
    hooks.teardown = [&]() {
        // Touch first, on every path: its spaces/actions
        // must die before the session ends (this hook
        // runs inside the swapchain observer, before
        // session/device teardown), and doing it before
        // the Filament leak-by-name early returns below
        // means no path skips it. No dependency either
        // way between Touch and the Engine.
        touch.teardown();
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
        if (!out.engine_created) return;
        const bool flushed =
            engine->flush_and_wait(
                kFilamentFrameFlushTimeoutNs);
        const FilamentFrameTeardownDecision decision =
            build_filament_frame_teardown_decision(
                true, out.scene_created && !out.scene_destroyed,
                engine->image_pending(), flushed);
        if (decision.action ==
            FilamentFrameTeardownAction::kLeakByName) {
            out.teardown_leaked = true;
            note_reason(join_first(decision.blockers));
            // Deliberate leak: destroying under session
            // teardown is worse (see header).
            (void)scene.release();
            (void)engine.release();
            return;
        }
        if (out.scene_created && !out.scene_destroyed) {
            const FilamentSceneDecision destroyed =
                scene->destroy(*engine);
            if (destroyed.ok()) {
                out.scene_destroyed = true;
            } else {
                out.teardown_leaked = true;
                note_reason(
                    "Filament scene destroy refused: " +
                    join_first(destroyed.blockers) +
                    "; Engine/scene deliberately leaked");
                (void)scene.release();
                (void)engine.release();
                return;
            }
        }
        const FilamentEngineDecision destroyed =
            engine->destroy();
        if (destroyed.ok()) {
            out.engine_destroyed = true;
        } else {
            out.teardown_leaked = true;
            note_reason(
                "Filament Engine destroy refused: " +
                join_first(destroyed.blockers) +
                "; Engine deliberately leaked");
            (void)engine.release();
        }
#endif
    };

    XrLocatedViewsObserver located_observer =
        [&](const XrFrameLiveHandles& live, void* live_space,
            const std::vector<ViewMirror>& views) {
        out.attempted = true;
        // M19.30: sync/read Touch inside the begun
        // frame (predicted display time is on `live`).
        // M19.31: a converted frame's intent applies
        // exactly once to the camera offset, timed by
        // the predicted display time; a frame that did
        // not convert never recounts a stale intent.
        // The acquired observer's plan composes the
        // offset into both eyes this same frame.
        if (touch.sync_frame(live)) {
            // M19.39: snapshot the pre-frame offset —
            // the marker preview resolves against the
            // same state a teleport fired this frame
            // would, before move/snap mutate it.
            const FilamentLocomotionState pre_frame =
                locomotion;
            // M19.32: build the fired teleport's aim
            // from the firing hand + this frame's views;
            // a build refusal strips by name (the aim
            // error is the blocker, not a generic one).
            const bool recentered =
                touch.input().locomotion()
                    .recenter_requested;
            FilamentTeleportAim aim;
            std::string aim_error;
            const FilamentTeleportAim* aim_ptr = nullptr;
            if (!recentered &&
                touch.input().locomotion().teleport_fired &&
                filament_teleport_aim_from_input(
                    touch.input(), views, &aim,
                    &aim_error))
                aim_ptr = &aim;
            // M19.42: a thumbstick-click recenter
            // supersedes this frame's move/snap/
            // teleport intent — offset and yaw reset
            // to identity before rays/panel/camera
            // compose, so the whole frame agrees on
            // the reset rig. reset() also clears the
            // display-time memory, so the next frame's
            // dt defaults by name rather than spanning
            // the reset.
            FilamentLocomotionApplyResult applied;
            if (recentered) {
                locomotion.reset();
                ++out.locomotion_recenter_frames;
                applied.applied = true;
            } else {
                applied = locomotion.apply_intent_at(
                    touch.input().locomotion(),
                    live.predicted_display_time, aim_ptr);
            }
            if (recentered) {
                // Counted above, not as an applied
                // locomotion frame.
            } else if (applied.applied) {
                ++out.locomotion_frames_applied;
                if (applied.teleport_applied)
                    ++out.locomotion_teleport_applied_frames;
                if (applied.teleport_not_applied) {
                    ++out.locomotion_teleport_not_applied_frames;
                    out.locomotion_last_teleport_blocker =
                        aim_error.empty()
                            ? applied.teleport_blocker
                            : aim_error;
                }
            } else {
                ++out.locomotion_frames_refused;
                note_reason("locomotion intent refused: " +
                            applied.error);
            }
            for (int axis = 0; axis < 3; ++axis)
                out.locomotion_offset[axis] =
                    locomotion.position()[axis];
            out.locomotion_yaw_degrees =
                locomotion.yaw_degrees();
            // M19.35: aim rays from this converted
            // frame, carried by the offset the camera
            // composes this same frame (post-intent,
            // post-teleport), so ray and view agree.
            // The last hidden blocker is recorded even
            // if Filament never renders the frame; the
            // shown/hidden counts wait for a rendered
            // frame (acquired observer).
            ray_frame = build_filament_ray_frame_plan(
                touch.input(), locomotion);
            for (int hand = 0; hand < 2; ++hand) {
                if (!ray_frame.hands[hand].visible)
                    out.aim_ray_last_blocker =
                        ray_frame.hands[hand].blocker;
            }
            // M19.36: panel from the same post-offset
            // rays + this frame's trigger bits.
            panel_outcome =
                panel.update(ray_frame, touch.input());
            // M19.39: landing marker from the armed
            // preview against the pre-frame snapshot
            // (world-fixed; the target already carries
            // the offset). A refused intent hides it —
            // a teleport that could not apply must not
            // promise a landing. The last blocker is
            // recorded only while armed (not-armed is
            // the ordinary state, not a finding); the
            // shown/hidden counts wait for a rendered
            // frame (acquired observer).
            marker_frame =
                build_filament_teleport_marker_frame_plan(
                    touch.input(), views, pre_frame);
            if (!applied.applied)
                marker_frame = hidden_marker(
                    "locomotion intent refused this "
                    "frame");
            if (recentered)
                marker_frame = hidden_marker(
                    "recentered this frame");
            if (!marker_frame.visible &&
                touch.input().locomotion().teleport_armed)
                out.teleport_marker_last_blocker =
                    marker_frame.blocker;
        } else {
            // No conversion this frame: hide both rays
            // rather than drawing a stale aim.
            ray_frame = hidden_rays(
                "aim not read (Touch frame did not "
                "convert)");
            // No input truth: hover clears, an
            // outstanding press releases click-free.
            panel_outcome = panel.update_no_ray();
            // No armed truth: hide the marker rather
            // than leaving a stale ring.
            marker_frame = hidden_marker(
                "teleport marker not read (Touch frame "
                "did not convert)");
        }
        // M19.41: grips from the original ray plan
        // either way — converted or hidden rays, the
        // grip follows the ray truth. The rays toggle
        // in the acquired observer hides only the
        // scene copy of the rays, never the grips.
        // The last hidden blocker is recorded even if
        // Filament never renders the frame; the
        // shown/hidden counts wait for a rendered
        // frame (acquired observer).
        grip_frame =
            build_filament_controller_frame_plan(
                ray_frame);
        for (int hand = 0; hand < 2; ++hand) {
            if (!grip_frame.hands[hand].visible)
                out.controller_grip_last_blocker =
                    grip_frame.hands[hand].blocker;
        }
        layer_built = false;
        eyes_rendered = 0;
        presents_recorded = 0;
        finished_waited = false;
        frame_views = views;
        space = live_space;
        inputs = build_xr_projection_layer_inputs(
            live_space, views, live.swapchains, live.eyes);
        if (!inputs.ready()) {
            note_reason(join_first(inputs.blockers));
        } else {
            layer = inputs.layer_for(inputs.views.data());
            if (layer.type ==
                    kXrTypeCompositionLayerProjection &&
                layer.space == live_space &&
                layer.view_count == 2 &&
                layer.views == inputs.views.data() &&
                layer.layer_flags ==
                    kCompositionLayerFlagsNone) {
                layer_built = true;
            } else {
                note_reason(
                    "projection layer mirror does not name "
                    "the built views");
            }
        }
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
        // Scene creation waits for the first validated
        // views: its frustum is located-FOV truth.
        if (out.engine_created && !out.scene_attempted) {
            out.scene_attempted = true;
            const SceneConfig config;
            scene_plan = build_filament_scene_plan(
                engine->state(), seam, config, views);
            if (!scene_plan.ready()) {
                out.engine_broken = true;
                note_reason("Filament scene plan blocked: " +
                            join_first(scene_plan.blockers));
                return;
            }
            const FilamentSceneDecision created =
                scene->create(*engine, scene_plan, config);
            if (created.ok()) {
                out.scene_created = true;
                out.cube_created = scene->cube_created();
                out.panel_created = scene->panel_created();
                out.teleport_marker_created =
                    scene->teleport_marker_created();
                out.ground_grid_created =
                    scene->ground_grid_created();
                out.origin_marker_created =
                    scene->origin_marker_created();
                out.distance_rings_created =
                    scene->distance_rings_created();
                out.cardinal_pillars_created =
                    scene->cardinal_pillars_created();
                out.compass_letters_created =
                    scene->compass_letters_created();
                out.corner_posts_created =
                    scene->corner_posts_created();
                out.edge_rails_created =
                    scene->edge_rails_created();
                out.floor_strips_created =
                    scene->floor_strips_created();
                out.corner_caps_created =
                    scene->corner_caps_created();
                out.teleport_range_ring_created =
                    scene->teleport_range_ring_created();
                out.distance_labels_created =
                    scene->distance_labels_created();
                out.height_ruler_created =
                    scene->height_ruler_created();
                out.height_labels_created =
                    scene->height_labels_created();
                out.controller_grips_created =
                    scene->controller_grips_created();
            } else {
                out.engine_broken = true;
                note_reason(
                    "Filament scene creation failed: " +
                    join_first(created.blockers));
            }
        }
#endif
    };

    XrAcquiredImagesObserver acquired_observer =
        [&](const XrFrameLiveHandles& live,
            const std::vector<uint32_t>& acquired_indices) {
        eyes_rendered = 0;
        presents_recorded = 0;
        finished_waited = false;
        // The clear leg resets live_state in its located
        // observer; if views never validated that observer
        // never ran, so reset the external-write fields
        // here too — a stale handled flag must never
        // suppress this frame's clear.
        clear_state.external_write_handled = false;
        clear_state.external_images_written = 0;
        clear_state.external_write_complete = false;
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
        const FilamentEngineState engine_state =
            out.engine_created
                ? engine->state()
                : FilamentEngineState::kIdle;
        const FilamentSceneState scene_state =
            out.scene_created ? scene->state()
                              : FilamentSceneState::kIdle;
#else
        const FilamentEngineState engine_state =
            FilamentEngineState::kIdle;
        const FilamentSceneState scene_state =
            FilamentSceneState::kIdle;
#endif
        const FilamentFramePlan plan =
            build_filament_frame_plan(
                out.filament_linked, engine_state, scene_state,
                out.engine_broken, scene_plan, frame_views,
                acquired_indices, live.images_per_eye,
                live.should_render, locomotion);
        if (!plan.ready()) {
            note_reason(join_first(plan.blockers));
            return;  // clear fallback writes the frame
        }
#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)
        // M19.35: feed this frame's aim rays before the
        // eyes render, so both eyes see the same rays
        // the located observer planned. A refusal means
        // scene state the plan did not predict: mark
        // broken and let the clear write the frame (no
        // GPU work queued yet, so the fallback is safe).
        // M19.37 rays toggle: panel interaction above
        // used the real rays; the scene gets hidden
        // rays while the toggle is off (pointer still
        // works, so it can be clicked back on).
        FilamentRayFramePlan scene_rays = ray_frame;
        if (!panel_outcome.toggles[static_cast<size_t>(
                FilamentPanelButton::kAimRays)]) {
            for (int hand = 0; hand < 2; ++hand) {
                scene_rays.hands[hand].visible = false;
                scene_rays.hands[hand].blocker =
                    "aim rays toggled off on the panel";
            }
        }
        const FilamentSceneDecision rays_updated =
            scene->update_aim_rays(*engine, scene_rays);
        if (!rays_updated.ok()) {
            out.engine_broken = true;
            note_reason("Filament aim-ray update refused: " +
                        join_first(rays_updated.blockers) +
                        "; clear fallback");
            return;
        }
        // M19.41: controller grips beside the rays,
        // before the eyes render; same refusal shape.
        // grip_frame came from the original ray plan,
        // so the rays toggle above does not hide the
        // hands.
        const FilamentSceneDecision grips_updated =
            scene->update_controller_grips(*engine,
                                           grip_frame);
        if (!grips_updated.ok()) {
            out.engine_broken = true;
            note_reason(
                "Filament controller-grip update "
                "refused: " +
                join_first(grips_updated.blockers) +
                "; clear fallback");
            return;
        }
        // M19.36: panel colour state beside the rays,
        // before the eyes render; same refusal shape.
        const FilamentSceneDecision panel_updated =
            scene->update_panel(panel_outcome);
        if (!panel_updated.ok()) {
            out.engine_broken = true;
            note_reason("Filament panel update refused: " +
                        join_first(panel_updated.blockers) +
                        "; clear fallback");
            return;
        }
        // M19.39: teleport marker beside the rays/
        // panel, before the eyes render; same refusal
        // shape.
        const FilamentSceneDecision marker_updated =
            scene->update_teleport_marker(*engine,
                                          marker_frame);
        if (!marker_updated.ok()) {
            out.engine_broken = true;
            note_reason(
                "Filament teleport-marker update "
                "refused: " +
                join_first(marker_updated.blockers) +
                "; clear fallback");
            return;
        }
        // The coordinator sequence: hand off + render per
        // eye, left then right.
        uint64_t presents_before[2] = {engine->presents(0),
                                       engine->presents(1)};
        std::string failure;
        bool pacing_refusal = false;
        for (size_t eye = 0; eye < 2; ++eye) {
            const FilamentSwapchainDecision handed =
                engine->set_shell_acquired(
                    eye, plan.eyes[eye].acquired_index);
            if (!handed.ok()) {
                failure = "shell-acquired hand-off failed "
                          "for eye " +
                          std::to_string(eye) + ": " +
                          join_first(handed.blockers);
                break;
            }
            const FilamentSceneDecision rendered =
                scene->render_eye(*engine, plan.eyes[eye]);
            if (!rendered.ok()) {
                // beginFrame pacing refusal: Filament
                // never acquired, so withdraw the index
                // and fall back without breaking the
                // Engine. Any other refusal is damage.
                const bool skipped =
                    !rendered.blockers.empty() &&
                    rendered.blockers[0].find(
                        "beginFrame refused") !=
                        std::string::npos;
                if (skipped) {
                    const FilamentSwapchainDecision withdrawn =
                        engine->withdraw_shell_acquired(eye);
                    pacing_refusal = withdrawn.ok();
                    failure =
                        "Filament beginFrame refused "
                        "(frame pacing) for eye " +
                        std::to_string(eye) +
                        (withdrawn.ok()
                             ? "; index withdrawn, clear "
                               "fallback"
                             : "; index withdrawal failed: " +
                                   join_first(
                                       withdrawn.blockers));
                } else {
                    failure = "Filament render failed for "
                              "eye " +
                              std::to_string(eye) + ": " +
                              join_first(rendered.blockers);
                }
                break;
            }
            ++eyes_rendered;
        }
        if (!failure.empty() && eyes_rendered == 1) {
            // Half-done frame: abandon it in the lifecycle
            // so teardown destroy stays legal.
            scene->abort_frame();
        }
        if (eyes_rendered == 0 && pacing_refusal) {
            // The skipped left eye left the lifecycle
            // half-frame; abandon it so the next frame
            // (and teardown destroy) start clean.
            scene->abort_frame();
            note_reason(failure);
            return;  // nothing written; clear fallback
        }
        // Completion proof before the clear may be
        // suppressed or run: flush first either way, so
        // no fallback clear races Filament GPU work.
        const bool flushed = engine->flush_and_wait(
            kFilamentFrameFlushTimeoutNs);
        if (!flushed) {
            out.engine_broken = true;
            clear_state.external_write_handled = true;
            clear_state.external_images_written =
                eyes_rendered;
            clear_state.external_write_complete = false;
            note_reason(
                "Filament flushAndWait did not complete "
                "within 1 s; clear suppressed rather than "
                "racing unproven GPU work, frame submits "
                "zero layers");
            return;
        }
        if (!failure.empty()) {
            out.engine_broken = !pacing_refusal;
            note_reason(failure);
            return;  // flushed: clear fallback is safe
        }
        // Presents must name the acquired indices, and
        // the finished-drawing semaphores must be waited
        // before release (the frame leg releases on
        // return from the acquired observer).
        std::vector<void*> semaphores;
        for (size_t eye = 0; eye < 2; ++eye) {
            if (engine->presents(eye) ==
                    presents_before[eye] + 1 &&
                engine->last_presented_index(eye) ==
                    plan.eyes[eye].acquired_index)
                ++presents_recorded;
            void* semaphore =
                engine->consume_finished_drawing_semaphore(
                    eye);
            if (semaphore != nullptr)
                semaphores.push_back(semaphore);
        }
        const std::string loader_path =
            loader_path_for(loader, path);
        std::string wait_error;
        const bool waited =
            semaphores.size() == 2 &&
            wait_semaphores(live.vk_device, semaphores,
                            loader_path, &wait_error);
        finished_waited = waited;
        if (presents_recorded != 2 || !finished_waited) {
            out.engine_broken = true;
            note_reason(
                "Filament present bookkeeping incomplete: "
                "presents recorded " +
                std::to_string(presents_recorded) +
                "/2, finished-drawing semaphores " +
                std::to_string(semaphores.size()) +
                "/2" +
                (wait_error.empty()
                     ? std::string()
                     : "; " + wait_error) +
                "; clear fallback overwrites the frame");
            return;  // flushed: clear fallback is safe
        }
        clear_state.external_write_handled = true;
        clear_state.external_images_written = eyes_rendered;
        clear_state.external_write_complete = true;
        ++out.frames_filament_rendered;
        // M19.35: count the ray decision only now — a
        // rendered, present-verified frame is the only
        // one where "shown" is true.
        if (scene_rays.hands[kLeftHand].visible)
            ++out.aim_ray_left_shown_frames;
        else
            ++out.aim_ray_left_hidden_frames;
        if (scene_rays.hands[kRightHand].visible)
            ++out.aim_ray_right_shown_frames;
        else
            ++out.aim_ray_right_hidden_frames;
        // M19.41: grip shown/hidden counted only now,
        // on the same present-verified frame (from
        // grip_frame, so a rays-toggle-off frame still
        // counts the hands it showed).
        if (grip_frame.hands[kLeftHand].visible)
            ++out.controller_grip_left_shown_frames;
        else
            ++out.controller_grip_left_hidden_frames;
        if (grip_frame.hands[kRightHand].visible)
            ++out.controller_grip_right_shown_frames;
        else
            ++out.controller_grip_right_hidden_frames;
        // M19.36: panel hover/press/click counted only
        // now, on the same present-verified frame.
        if (panel_outcome.hover[kLeftHand])
            ++out.panel_left_hover_frames;
        if (panel_outcome.hover[kRightHand])
            ++out.panel_right_hover_frames;
        out.panel_presses +=
            static_cast<uint32_t>(panel_outcome.presses);
        out.panel_clicks +=
            static_cast<uint32_t>(panel_outcome.clicks);
        // M19.39: marker shown/hidden counted only
        // now, on the same present-verified frame.
        if (marker_frame.visible)
            ++out.teleport_marker_shown_frames;
        else
            ++out.teleport_marker_hidden_frames;
        for (size_t button = 0;
             button < kFilamentPanelButtonCount; ++button) {
            out.panel_button_clicks[button] +=
                static_cast<uint32_t>(
                    panel_outcome.button_clicks[button]);
            out.panel_toggles[button] =
                panel_outcome.toggles[button];
        }
#endif
    };

    XrFrameEndLayerProvider frame_end_provider =
        [&](const XrFrameLiveHandles& live,
            const std::vector<uint32_t>& /*acquired_indices*/,
            uint32_t images_released) {
        const bool fallback_cleared =
            clear_state.images_cleared == 2 &&
            clear_state.fence_signalled;
        if (fallback_cleared)
            ++out.frames_fallback_cleared;
        const FilamentFrameSubmitDecision decision =
            build_filament_frame_submit_decision(
                layer_built, space != nullptr,
                live.should_render, eyes_rendered,
                presents_recorded, finished_waited,
                clear_state.images_cleared,
                clear_state.fence_signalled, images_released);
        out.last_content = decision.content;
        out.decision_blockers = decision.blockers;
        if (decision.submit()) ++out.frames_decision_ready;
        XrFrameEndSubmission submission;
        if (decision.submit())
            submission.layers.push_back(&layer);
        void* space_to_destroy = space;
        space = nullptr;
        submission.cleanup = [&out, space_to_destroy]() {
            if (space_to_destroy == nullptr) return;
#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
            const XrResult rc = xrDestroySpace(
                static_cast<XrSpace>(space_to_destroy));
            if (XR_FAILED(rc) && out.reason.empty())
                out.reason =
                    "xrDestroySpace failed after xrEndFrame "
                    "(result " +
                    std::to_string(
                        static_cast<int32_t>(rc)) +
                    ")";
#else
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
        &clear_state, max_frames, acquired_observer, hooks);
    const XrFrameProbe& frame =
        out.clear_probe.locate_probe.frame_probe;
    out.layers_submitted = frame.layers_submitted;
    out.layer_submitted = frame.layers_submitted > 0 &&
                          out.frames_decision_ready > 0;
    if (!out.attempted && out.blockers.empty()) {
        out.blockers = out.clear_probe.blockers;
        if (out.reason.empty())
            out.reason = out.clear_probe.reason;
    }
    out.touch = touch.state();
    out.touch_locomotion_frames =
        out.touch.frames_with_locomotion_intent;
    if (!out.touch.attempted && out.touch.blockers.empty() &&
        out.touch.reason.empty()) {
        // Setup never ran (the leg blocked before the
        // swapchain observer, or a stub build): Touch is
        // not-attempted for this leg's named reason.
        out.touch.blockers = out.blockers;
        out.touch.reason = out.reason;
    }
    return out;
}

}  // namespace lpoculus
