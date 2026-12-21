// filament_engine_plan.cpp — see filament_engine_plan.h.
#include "linkpoint_oculus/filament_engine_plan.h"

#include <utility>

namespace lpoculus {
namespace {

FilamentEngineDecision blocked_decision(
    FilamentEngineState state, uint64_t generation,
    std::vector<std::string> blockers) {
    FilamentEngineDecision decision;
    decision.state = state;
    decision.generation = generation;
    decision.blockers = std::move(blockers);
    return decision;
}

}  // namespace

FilamentEnginePlan build_filament_engine_plan(
    const FilamentSeamPlan& seam,
    const FilamentSwapchainRegistry& registry) {
    FilamentEnginePlan plan;
    plan.vk_instance = seam.vk_instance;
    plan.vk_physical_device = seam.vk_physical_device;
    plan.vk_device = seam.vk_device;
    plan.graphics_queue_family = seam.graphics_queue_family;
    plan.graphics_queue_index = seam.filament_queue_index;
    plan.queue_shared_with_shell =
        seam.filament_queue_shared;
    plan.eye_count = seam.eyes.size();
    plan.creation_order = {
        FilamentEngineCreateStep::kConfigureRegistry,
        FilamentEngineCreateStep::kCreatePlatform,
        FilamentEngineCreateStep::kCreateDepthImages,
        FilamentEngineCreateStep::kBuildEngine,
        FilamentEngineCreateStep::kCreateLeftSwapchain,
        FilamentEngineCreateStep::kCreateRightSwapchain,
    };
    plan.teardown_order = {
        FilamentEngineTeardownStep::kDestroySwapchains,
        FilamentEngineTeardownStep::kDestroyEngine,
        FilamentEngineTeardownStep::kDestroyDepthImages,
        FilamentEngineTeardownStep::kDestroyPlatform,
        FilamentEngineTeardownStep::
            kDestroyVkDeviceAndSession,
    };

    // A blocked seam plan carries through verbatim —
    // including "Filament is not linked" — so the Engine
    // leg never reports a different first blocker than
    // the seam leg did.
    plan.blockers = seam.blockers;
    if (!seam.filament_linked &&
        seam.blockers.empty()) {
        // Hand-built plan that forgot the blocker: still
        // never build an Engine without Filament linked.
        plan.blockers.push_back(
            "Filament is not linked into this build");
    }
    if (plan.vk_instance == nullptr) {
        plan.blockers.push_back(
            "VulkanSharedContext instance is null");
    }
    if (plan.vk_physical_device == nullptr) {
        plan.blockers.push_back(
            "VulkanSharedContext physicalDevice is null");
    }
    if (plan.vk_device == nullptr) {
        plan.blockers.push_back(
            "VulkanSharedContext logicalDevice is null");
    }
    if (plan.graphics_queue_family == kNoQueueFamily ||
        plan.graphics_queue_family < 0) {
        plan.blockers.push_back(
            "VulkanSharedContext graphicsQueueFamilyIndex "
            "is not a chosen queue family");
    }
    if (seam.queue_count_in_family == 0) {
        plan.blockers.push_back(
            "graphics queue family has no queues for "
            "Filament");
    } else if (plan.graphics_queue_index >=
               seam.queue_count_in_family) {
        plan.blockers.push_back(
            "VulkanSharedContext graphicsQueueIndex is "
            "outside the graphics queue family");
    }
    if (seam.shell_queue_index >=
            seam.queue_count_in_family &&
        seam.queue_count_in_family != 0) {
        plan.blockers.push_back(
            "shell queue index is outside the graphics "
            "queue family");
    }
    if (plan.eye_count != 2) {
        plan.blockers.push_back(
            "Filament Engine plan needs exactly two eyes");
    }
    if (!registry.configured()) {
        plan.blockers.push_back(
            "Filament swapchain registry is not configured "
            "from a ready seam plan");
    }
    if (registry.live_count() != 0) {
        plan.blockers.push_back(
            "Filament swapchains are already live; destroy "
            "them before building another Engine");
    }
    if (registry.any_image_pending()) {
        plan.blockers.push_back(
            "an OpenXR image is pending or acquired; "
            "present it before building an Engine");
    }
    return plan;
}

FilamentEngineDecision
FilamentEngineLifecycle::decision_locked(
    std::vector<std::string> blockers) const {
    return blocked_decision(state_, generation_,
                            std::move(blockers));
}

FilamentEngineDecision FilamentEngineLifecycle::create(
    const FilamentEnginePlan& plan) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != FilamentEngineState::kIdle) {
        return decision_locked(
            {"Filament Engine already created; destroy it "
             "before creating another"});
    }
    if (!plan.ready()) {
        return decision_locked(plan.blockers);
    }
    state_ = FilamentEngineState::kEngineLive;
    ++generation_;
    return decision_locked({});
}

FilamentEngineDecision
FilamentEngineLifecycle::note_create_failed() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentEngineState::kIdle) {
        return decision_locked(
            {"no Filament Engine creation to roll back"});
    }
    state_ = FilamentEngineState::kIdle;
    return decision_locked({});
}

FilamentEngineDecision
FilamentEngineLifecycle::note_swapchains_created(
    size_t live_swapchains) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentEngineState::kIdle) {
        return decision_locked(
            {"Filament swapchains created without an "
             "Engine"});
    }
    if (state_ == FilamentEngineState::kSwapchainsLive) {
        return decision_locked(
            {"Filament eye swapchains already created"});
    }
    if (live_swapchains != 2) {
        return decision_locked(
            {"Filament Engine needs exactly two live eye "
             "swapchains, left then right"});
    }
    state_ = FilamentEngineState::kSwapchainsLive;
    return decision_locked({});
}

FilamentEngineDecision
FilamentEngineLifecycle::note_swapchains_destroyed(
    size_t live_swapchains, bool image_pending) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != FilamentEngineState::kSwapchainsLive) {
        return decision_locked(
            {"no live Filament eye swapchains to destroy"});
    }
    std::vector<std::string> blockers;
    if (live_swapchains != 0) {
        blockers.push_back(
            "Filament eye swapchains are still live");
    }
    if (image_pending) {
        blockers.push_back(
            "an OpenXR image is pending or acquired; "
            "present it before destroying swapchains");
    }
    if (!blockers.empty()) {
        return decision_locked(std::move(blockers));
    }
    state_ = FilamentEngineState::kEngineLive;
    return decision_locked({});
}

FilamentEngineDecision FilamentEngineLifecycle::destroy(
    size_t live_swapchains, bool image_pending) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == FilamentEngineState::kIdle) {
        return decision_locked(
            {"no Filament Engine to destroy"});
    }
    std::vector<std::string> blockers;
    if (state_ == FilamentEngineState::kSwapchainsLive ||
        live_swapchains != 0) {
        blockers.push_back(
            "destroy the Filament eye swapchains before "
            "the Engine");
    }
    if (image_pending) {
        blockers.push_back(
            "an OpenXR image is pending or acquired; "
            "present it before destroying the Engine");
    }
    if (!blockers.empty()) {
        return decision_locked(std::move(blockers));
    }
    state_ = FilamentEngineState::kIdle;
    return decision_locked({});
}

FilamentEngineState FilamentEngineLifecycle::state()
    const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

uint64_t FilamentEngineLifecycle::generation() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return generation_;
}

std::string filament_engine_plan_summary(
    const FilamentEnginePlan& plan) {
    if (!plan.ready()) {
        std::string summary =
            "Filament Engine plan blocked: " +
            plan.blockers.front();
        if (plan.blockers.size() > 1) {
            summary += " (+" +
                       std::to_string(
                           plan.blockers.size() - 1) +
                       " more)";
        }
        return summary;
    }
    return "Filament Engine plan ready: Vulkan backend, "
           "queue family " +
           std::to_string(plan.graphics_queue_family) +
           " (Filament queue " +
           std::to_string(plan.graphics_queue_index) +
           (plan.queue_shared_with_shell
                ? ", shared with shell"
                : "") +
           "), shell-owned platform, 2 eye swapchains "
           "left-then-right";
}

}  // namespace lpoculus
