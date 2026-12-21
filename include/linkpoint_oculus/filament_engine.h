// filament_engine.h — M19.22: the Filament-facing Engine
// wrapper. Compiled only when LINKPOINT_OCULUS_HAVE_FILAMENT
// is defined (CMake LINKPOINT_OCULUS_FILAMENT_DIR); without
// it this header is empty and the engine plan reports
// Filament not linked, by name.
//
// Signatures verified against the pinned Filament 1.81
// headers (filament/Engine.h, backend/DriverEnums.h,
// backend/platforms/VulkanPlatform.h):
//   Engine::Builder().backend(Engine::Backend::VULKAN)
//       .platform(Platform*).sharedContext(void*).build()
//       -> Engine* (nullable)
//   engine->createSwapChain(void* nativeWindow,
//       uint64_t flags = 0) -> SwapChain*
//   engine->destroy(const SwapChain*) -> bool
//   Engine::destroy(Engine**) — clears the pointer
//   backend::VulkanPlatform::VulkanSharedContext { instance,
//       physicalDevice, logicalDevice,
//       graphicsQueueFamilyIndex, graphicsQueueIndex,
//       debugUtilsEnabled, debugMarkersSupported,
//       multiviewSupported }
//   Builder::platform: "The lifetime of platform must
//   exceed the lifetime of the Engine object" — so this
//   wrapper owns the XrFilamentPlatform as a member,
//   destroys the Engine in destroy(), and the platform
//   dies with the wrapper, after the Engine. The shell
//   VkInstance/VkDevice/OpenXR session are never owned
//   here and must outlive the wrapper.
//
// All decisions (may we build, may we destroy, in what
// order) come from the pure FilamentEnginePlan /
// FilamentEngineLifecycle (filament_engine_plan.h,
// harness-tested without Filament); this class only
// translates a ready plan into the Builder calls and
// rolls the lifecycle back if build() or a per-eye
// createSwapChain fails. Engine creation has not been
// exercised: no Filament-linked build with a runtime has
// run yet. UNVERIFIED-ON-HEADSET /
// UNVERIFIED-AGAINST-REAL-DLL stand.
#pragma once

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <array>

#include <filament/Engine.h>
#include <filament/SwapChain.h>

#include "linkpoint_oculus/filament_depth_plan.h"
#include "linkpoint_oculus/filament_engine_plan.h"
#include "linkpoint_oculus/filament_platform.h"

namespace lpoculus {

class XrFilamentEngine {
public:
    XrFilamentEngine() = default;
    XrFilamentEngine(const XrFilamentEngine&) = delete;
    XrFilamentEngine& operator=(const XrFilamentEngine&) =
        delete;
    // Best-effort teardown in the plan's order; a pending
    // acquired image at destruction is a caller bug the
    // explicit destroy() would have refused by name.
    ~XrFilamentEngine();

    // Configure the registry from the seam plan, create
    // + attach the platform depth images (M19.26,
    // filament_depth_plan.h), build the Engine on the
    // shared context, then create the left and right
    // eye swapchains. Any refusal/failure leaves no
    // Engine (and no depth) behind and names its
    // blockers, so the frame leg falls back to the
    // named clear. `loader_path` overrides the Vulkan
    // loader name for the depth creation.
    FilamentEngineDecision create(
        const FilamentSeamPlan& seam,
        const std::string& loader_path = "");

    // Destroy eye swapchains, then the Engine, then
    // the platform depth images. Refuses (changing
    // nothing) while an image is pending. The platform
    // and the shell device/session outlive this call
    // by ownership, per the plan.
    FilamentEngineDecision destroy();

    bool depth_created() const { return depth_.created(); }
    int64_t depth_format() const { return depth_.format(); }

    // Per-frame shell hand-off (M19.25), forwarded to
    // the platform/registry: record the shell-acquired
    // index before render_eye, withdraw it if beginFrame
    // refused, and read back present bookkeeping after
    // the flush. All decisions stay the registry's.
    FilamentSwapchainDecision set_shell_acquired(
        size_t eye_index, uint32_t image_index) {
        return platform_.set_shell_acquired(eye_index,
                                            image_index);
    }
    FilamentSwapchainDecision withdraw_shell_acquired(
        size_t eye_index) {
        return platform_.withdraw_shell_acquired(eye_index);
    }
    uint64_t presents(size_t eye_index) const {
        return platform_.registry().presents(eye_index);
    }
    uint32_t last_presented_index(size_t eye_index) const {
        return platform_.registry().last_presented_index(
            eye_index);
    }
    bool image_pending() const {
        return platform_.registry().any_image_pending();
    }
    void* consume_finished_drawing_semaphore(
        size_t eye_index) {
        return platform_.consume_finished_drawing_semaphore(
            eye_index);
    }
    // Engine::flushAndWait(timeout): blocks until the
    // backend thread executed everything queued and the
    // hardware finished; false on timeout or backend
    // error. No Engine = false, named by the caller.
    bool flush_and_wait(uint64_t timeout_ns);

    filament::Engine* engine() const { return engine_; }
    filament::SwapChain* swapchain(size_t eye_index) const;
    XrFilamentPlatform& platform() { return platform_; }
    const XrFilamentPlatform& platform() const {
        return platform_;
    }
    FilamentEngineState state() const {
        return lifecycle_.state();
    }

private:
    // Destroy whatever partial state create() made and
    // roll the lifecycle back to Idle.
    void rollback_create();

    XrFilamentPlatform platform_;
    // Declared after platform_: destroyed before it,
    // and explicitly destroyed after the Engine in
    // destroy()/rollback_create() (plan order).
    FilamentDepthImages depth_;
    std::array<XrFilamentEyeToken, 2> eye_tokens_{
        {XrFilamentEyeToken{0}, XrFilamentEyeToken{1}}};
    filament::Engine* engine_ = nullptr;
    std::array<filament::SwapChain*, 2> swapchains_{
        {nullptr, nullptr}};
    FilamentEngineLifecycle lifecycle_;
};

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
