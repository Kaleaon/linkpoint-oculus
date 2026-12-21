// filament_engine_plan.h — M19.22: the Engine-creation
// leg's shell-owned half, planned and lifecycle-checked
// without Filament headers.
//
// M19.20 settled the seam (custom VulkanPlatform +
// VulkanSharedContext on the shell VkDevice) and M19.21
// proved the per-eye swapchain state machine behind the
// platform. This leg pins everything
// filament::Engine::Builder will take, verified against
// the pinned Filament 1.81 headers
// (~/workspace/tools/filament/v1.81.0/tools-linux):
//
//   * Builder::backend(Backend) — Backend::VULKAN (= 2 in
//     backend/DriverEnums.h; Engine::Backend aliases
//     backend::Backend).
//   * Builder::platform(Platform*) — "The lifetime of
//     platform must exceed the lifetime of the Engine
//     object" (filament/Engine.h), so the shell owns the
//     XrFilamentPlatform and destroys it after the Engine;
//     Filament never deletes it.
//   * Builder::sharedContext(void*) — a
//     backend::VulkanPlatform::VulkanSharedContext { VkInstance instance,
//     VkPhysicalDevice physicalDevice, VkDevice
//     logicalDevice, uint32_t graphicsQueueFamilyIndex,
//     uint32_t graphicsQueueIndex, bool
//     debugUtilsEnabled, bool debugMarkersSupported,
//     bool multiviewSupported } (backend/platforms/
//     VulkanPlatform.h). The shell keeps owning the
//     VkInstance/VkDevice/OpenXR session; the three
//     feature bools stay false until a leg proves the
//     shell enabled those extensions/features — claiming
//     them here would be inventing device state.
//   * Builder::build() -> Engine* (nullable: creation can
//     fail, and that failure must roll the lifecycle back,
//     not leave a phantom live Engine).
//   * Engine::createSwapChain(void* nativeWindow,
//     uint64_t flags = 0) per eye, left then right, the
//     native-window pointer being that eye's
//     XrFilamentEyeToken; Engine::destroy(const
//     SwapChain*) then Engine::destroy(&engine) at
//     teardown, in that order, before the platform and
//     long before the shell VkDevice/session.
//
// FilamentEnginePlan is the pure, always-compiled half:
// built from a FilamentSeamPlan plus the registry's state,
// every blocker named, fields filled even when blocked.
// FilamentEngineLifecycle is the state machine the
// Filament-facing wrapper (filament_engine.h, compiled
// only under LINKPOINT_OCULUS_HAVE_FILAMENT) drives:
// double-create, destroy-without-create, destroy with a
// pending acquired image or live swapchains, and partial
// swapchain creation all refuse by name and change
// nothing, mirroring the registry's style.
//
// No Engine is created by this module and Filament is
// still not linked into the default build (the M19.20
// source-build finding stands; CMake can now be pointed
// at a Filament install, see LINKPOINT_OCULUS_FILAMENT_DIR).
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; Engine creation itself is not exercised without
// Filament linked and a runtime.
#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_swapchain_registry.h"

namespace lpoculus {

// Mirrors filament::backend::Backend::VULKAN (value 2) in
// the 1.81 DriverEnums.h. The shell only ever builds the
// Vulkan backend: the OpenXR session is a Vulkan session.
enum class FilamentEngineBackend : uint8_t {
    kVulkan = 2,
};

// Creation order the wrapper must follow. The registry is
// configured from the seam plan before the Engine exists
// (the platform answers createSwapChain from it), the
// platform outlives the Engine, and the per-eye Filament
// swapchains are created left then right so a partial
// failure names the eye that is missing.
enum class FilamentEngineCreateStep {
    kConfigureRegistry = 0,
    kCreatePlatform,
    // M19.26: platform depth images created + attached
    // to the registry bundles before the Engine exists,
    // so the bundle Filament reads at swapchain
    // creation already carries depth.
    kCreateDepthImages,
    kBuildEngine,
    kCreateLeftSwapchain,
    kCreateRightSwapchain,
};

// Teardown order, the reverse ownership chain: Filament
// swapchains first, then the Engine (which terminates
// Filament's render thread), then the shell-owned
// platform, and only then the shell's VkDevice/session —
// destroying the device under a live Engine would pull
// the shared context out from under it.
enum class FilamentEngineTeardownStep {
    kDestroySwapchains = 0,
    kDestroyEngine,
    // M19.26: depth after the Engine (Filament may hold
    // views of it until then), before the platform.
    kDestroyDepthImages,
    kDestroyPlatform,
    kDestroyVkDeviceAndSession,
};

// Everything Engine::Builder will take, as pure data.
// Handles are opaque void* copied from the seam plan —
// pass them to Filament, never dereference. `blockers`
// empty = the wrapper may call build().
struct FilamentEnginePlan {
    FilamentEngineBackend backend =
        FilamentEngineBackend::kVulkan;
    // VulkanSharedContext fields, in header order.
    void* vk_instance = nullptr;
    void* vk_physical_device = nullptr;
    void* vk_device = nullptr;  // logicalDevice
    int32_t graphics_queue_family = kNoQueueFamily;
    uint32_t graphics_queue_index = 0;
    bool queue_shared_with_shell = true;
    // Stay false until a leg proves the shell enabled
    // them on the shared device (see header comment).
    bool debug_utils_enabled = false;
    bool debug_markers_supported = false;
    bool multiview_supported = false;
    // Builder::platform ownership: shell-owned, must
    // outlive the Engine (Engine.h lifetime rule).
    bool platform_owned_by_shell = true;
    bool platform_must_outlive_engine = true;
    size_t eye_count = 0;
    std::vector<FilamentEngineCreateStep> creation_order;
    std::vector<FilamentEngineTeardownStep> teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the plan from a seam plan and the registry that
// will back the platform. A blocked seam plan carries its
// blockers through (including Filament not linked); on
// top of that, null handles, no queue family, a queue
// index outside the family, non-two eyes, a registry not
// configured from a ready plan, and live swapchains
// already existing (they belong to a previous Engine —
// destroy them before building another) each block by
// name. Re-validating handles the seam plan already
// checked is deliberate: the seam plan is a plain struct
// a caller can hand-build, and build() must never be
// reached on trust.
FilamentEnginePlan build_filament_engine_plan(
    const FilamentSeamPlan& seam,
    const FilamentSwapchainRegistry& registry);

enum class FilamentEngineState {
    kIdle = 0,          // no Engine
    kEngineLive,        // built, swapchains not yet
    kSwapchainsLive,    // both eyes created
};

// Outcome of one lifecycle call. `blockers` empty = the
// transition happened; otherwise nothing changed and
// every blocker is named. `state`/`generation` report
// the lifecycle after the call (generation counts
// successful Engine builds, so a recreated Engine is
// distinguishable from its predecessor).
struct FilamentEngineDecision {
    FilamentEngineState state = FilamentEngineState::kIdle;
    uint64_t generation = 0;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

// The Engine lifecycle the wrapper drives around the real
// Builder::build() / Engine::destroy() calls. Mutex-
// guarded like the registry: creation/teardown run on the
// shell thread, but state reads may come from anywhere.
class FilamentEngineLifecycle {
public:
    FilamentEngineLifecycle() = default;
    FilamentEngineLifecycle(const FilamentEngineLifecycle&) =
        delete;
    FilamentEngineLifecycle& operator=(
        const FilamentEngineLifecycle&) = delete;

    // Idle -> EngineLive, on a ready plan only. A second
    // create while live blocks (one Engine per shell
    // device/session; destroy first).
    FilamentEngineDecision create(
        const FilamentEnginePlan& plan);

    // Builder::build() returned null (or a per-eye
    // createSwapChain failed and the wrapper tore the
    // partial Engine down): EngineLive/SwapchainsLive ->
    // Idle, so a retry is legal instead of a phantom
    // double-create block. Blocks from Idle.
    FilamentEngineDecision note_create_failed();

    // EngineLive -> SwapchainsLive. Exactly two live
    // registry swapchains (one per eye); a partial count
    // blocks by name and changes nothing — the wrapper
    // must roll back via note_create_failed after
    // destroying what it created.
    FilamentEngineDecision note_swapchains_created(
        size_t live_swapchains);

    // SwapchainsLive -> EngineLive once the registry
    // reports zero live swapchains. Blocks while any are
    // still live or an image is pending/acquired.
    FilamentEngineDecision note_swapchains_destroyed(
        size_t live_swapchains, bool image_pending);

    // EngineLive -> Idle, ready for Engine::destroy.
    // Blocks without an Engine, with live swapchains
    // (destroy them first — teardown order), or with a
    // pending acquired image (present/release it first;
    // destroying under it would strand the runtime image).
    FilamentEngineDecision destroy(size_t live_swapchains,
                                   bool image_pending);

    FilamentEngineState state() const;
    uint64_t generation() const;

private:
    FilamentEngineDecision decision_locked(
        std::vector<std::string> blockers) const;

    mutable std::mutex mutex_;
    FilamentEngineState state_ = FilamentEngineState::kIdle;
    uint64_t generation_ = 0;
};

// One human line, e.g. "Filament Engine plan ready:
// Vulkan backend, queue family 0 (Filament queue 1),
// shell-owned platform, 2 eye swapchains left-then-right"
// or "Filament Engine plan blocked: <first> (+N more)".
std::string filament_engine_plan_summary(
    const FilamentEnginePlan& plan);

}  // namespace lpoculus
