// filament_engine.cpp — see filament_engine.h.
//
// Empty translation unit unless Filament is linked
// (LINKPOINT_OCULUS_HAVE_FILAMENT). Syntax-checked
// against the pinned Filament 1.81 headers with a local
// bluevk stub (the release tarballs do not ship
// bluevk/BlueVK.h — M19.20 finding); Engine creation
// itself is not exercised without Filament linked and a
// runtime.
#include "linkpoint_oculus/filament_engine.h"

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <backend/platforms/VulkanPlatform.h>

namespace lpoculus {
namespace {

FilamentEngineDecision failed(
    const FilamentEngineLifecycle& lifecycle,
    const char* blocker) {
    FilamentEngineDecision decision;
    decision.state = lifecycle.state();
    decision.generation = lifecycle.generation();
    decision.blockers = {blocker};
    return decision;
}

}  // namespace

XrFilamentEngine::~XrFilamentEngine() {
    if (engine_ != nullptr) {
        destroy();
    } else if (depth_.created()) {
        // Depth without an Engine (partial create the
        // rollback did not reach): destroy it before
        // the platform member dies.
        platform_.registry().detach_depth(0);
        platform_.registry().detach_depth(1);
        depth_.destroy();
    }
}

filament::SwapChain* XrFilamentEngine::swapchain(
    size_t eye_index) const {
    return eye_index < swapchains_.size()
               ? swapchains_[eye_index]
               : nullptr;
}

void XrFilamentEngine::rollback_create() {
    if (engine_ != nullptr) {
        for (filament::SwapChain*& swapchain :
             swapchains_) {
            if (swapchain != nullptr) {
                engine_->destroy(swapchain);
                swapchain = nullptr;
            }
        }
        filament::Engine::destroy(&engine_);
    }
    // Depth after the Engine, per the plan order; the
    // registry bundles must not keep naming destroyed
    // depth images.
    platform_.registry().detach_depth(0);
    platform_.registry().detach_depth(1);
    depth_.destroy();
    lifecycle_.note_create_failed();
}

FilamentEngineDecision XrFilamentEngine::create(
    const FilamentSeamPlan& seam,
    const std::string& loader_path) {
    if (lifecycle_.state() != FilamentEngineState::kIdle) {
        // Let the lifecycle name the double-create.
        return lifecycle_.create(
            build_filament_engine_plan(
                seam, platform_.registry()));
    }
    // Creation order (plan): configure the registry from
    // the ready seam plan first — the platform answers
    // createSwapChain from it once the Engine exists.
    const FilamentSwapchainDecision configured =
        platform_.configure(seam);
    if (!configured.ok()) {
        FilamentEngineDecision decision;
        decision.blockers = configured.blockers;
        return decision;
    }
    const FilamentEnginePlan plan =
        build_filament_engine_plan(seam,
                                   platform_.registry());
    if (!plan.ready()) {
        FilamentEngineDecision decision;
        decision.blockers = plan.blockers;
        return decision;
    }
    // M19.26 depth leg: create the platform depth
    // images and attach them to the registry bundles
    // before the Engine exists, so getSwapChainBundle
    // hands Filament depth + depthFormat, never null.
    // Failure fails Engine creation by name; the frame
    // leg's named clear fallback sustains submission.
    const FilamentDepthDecision depth_created =
        depth_.create(seam, loader_path);
    if (!depth_created.ok()) {
        FilamentEngineDecision decision;
        decision.blockers = depth_created.blockers;
        return decision;
    }
    for (size_t eye = 0; eye < 2; ++eye) {
        const FilamentSwapchainDecision attached =
            platform_.registry().attach_depth(
                eye, depth_.image(eye), depth_.format());
        if (!attached.ok()) {
            rollback_create();
            FilamentEngineDecision decision;
            decision.blockers = attached.blockers;
            return decision;
        }
    }
    const FilamentEngineDecision begun =
        lifecycle_.create(plan);
    if (!begun.ok()) {
        rollback_create();
        return begun;
    }

    filament::backend::VulkanPlatform::VulkanSharedContext
        shared;
    shared.instance =
        static_cast<VkInstance>(plan.vk_instance);
    shared.physicalDevice = static_cast<VkPhysicalDevice>(
        plan.vk_physical_device);
    shared.logicalDevice =
        static_cast<VkDevice>(plan.vk_device);
    shared.graphicsQueueFamilyIndex =
        static_cast<uint32_t>(
            plan.graphics_queue_family);
    shared.graphicsQueueIndex = plan.graphics_queue_index;
    shared.debugUtilsEnabled = plan.debug_utils_enabled;
    shared.debugMarkersSupported =
        plan.debug_markers_supported;
    shared.multiviewSupported = plan.multiview_supported;

    engine_ = filament::Engine::Builder()
                  .backend(filament::Engine::Backend::VULKAN)
                  .platform(&platform_)
                  .sharedContext(&shared)
                  .build();
    if (engine_ == nullptr) {
        rollback_create();
        return failed(lifecycle_,
                      "Filament Engine::Builder::build() "
                      "returned null");
    }

    // Per-eye swapchains, left then right; the eye token
    // is the native-window pointer the platform reads.
    for (size_t eye = 0; eye < swapchains_.size(); ++eye) {
        swapchains_[eye] =
            engine_->createSwapChain(&eye_tokens_[eye]);
        if (swapchains_[eye] == nullptr) {
            rollback_create();
            return failed(
                lifecycle_,
                eye == 0
                    ? "Filament createSwapChain failed "
                      "for the left eye"
                    : "Filament createSwapChain failed "
                      "for the right eye");
        }
    }
    const FilamentEngineDecision noted =
        lifecycle_.note_swapchains_created(
            platform_.registry().live_count());
    if (!noted.ok()) {
        rollback_create();
        return noted;
    }
    return noted;
}

bool XrFilamentEngine::flush_and_wait(
    uint64_t timeout_ns) {
    if (engine_ == nullptr) return false;
    return engine_->flushAndWait(timeout_ns);
}

FilamentEngineDecision XrFilamentEngine::destroy() {
    FilamentSwapchainRegistry& registry =
        platform_.registry();
    if (registry.any_image_pending()) {
        return failed(
            lifecycle_,
            "an OpenXR image is pending or acquired; "
            "present it before destroying the Engine");
    }
    if (lifecycle_.state() ==
        FilamentEngineState::kSwapchainsLive) {
        for (filament::SwapChain*& swapchain :
             swapchains_) {
            if (swapchain != nullptr) {
                engine_->destroy(swapchain);
                swapchain = nullptr;
            }
        }
        const FilamentEngineDecision noted =
            lifecycle_.note_swapchains_destroyed(
                registry.live_count(),
                registry.any_image_pending());
        if (!noted.ok()) {
            return noted;
        }
    }
    const FilamentEngineDecision decision =
        lifecycle_.destroy(registry.live_count(),
                           registry.any_image_pending());
    if (!decision.ok()) {
        return decision;
    }
    // Engine before platform (member order) and before
    // the shell VkDevice/session (shell-owned): the
    // plan's teardown order.
    filament::Engine::destroy(&engine_);
    // Depth after the Engine (Filament may hold views
    // of it until then), before the platform.
    platform_.registry().detach_depth(0);
    platform_.registry().detach_depth(1);
    depth_.destroy();
    return decision;
}

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
