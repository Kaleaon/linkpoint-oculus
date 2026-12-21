// filament_platform.h — M19.20/M19.21: the custom Filament
// VulkanPlatform subclass that wraps the OpenXR swapchain
// images (see filament_seam_probe.h for why this is the
// seam route in Filament 1.81).
//
// Compiled only when LINKPOINT_OCULUS_HAVE_FILAMENT is
// defined (Filament headers on the include path and the
// libraries linked); without it this header is empty and
// the seam plan reports Filament not linked, by name.
// Note (verified M19.20): the Filament 1.81 release
// tarballs do not ship bluevk/BlueVK.h, which
// VulkanPlatform.h includes — subclassing it needs a
// Filament source build (or vendored bluevk), not just the
// release headers. This subclass is syntax-checked
// against the pinned 1.81 headers with a local bluevk
// type stub; the Engine leg must solve the real include.
//
// M19.21: the overrides are no longer the honest minimum.
// All swapchain state lives in FilamentSwapchainRegistry
// (always compiled, harness-tested); this class only
// translates between Filament's types and the registry:
//
//   * configure(plan) adopts the seam plan's per-eye
//     bundles before the Engine is created.
//   * createSwapChain's native-window pointer is an
//     XrFilamentEyeToken naming the eye (there is no
//     window); a null/unknown token answers nullptr.
//   * getSwapChainBundle copies the registry bundle into
//     Filament's SwapChainBundle (M19.26: depth +
//     depthFormat carry the platform-owned depth image
//     attached before Engine creation).
//   * acquire fills ImageSyncData with the index the
//     shell acquired from OpenXR and a null image-ready
//     semaphore (the shell already waited the image);
//     a resized swapchain answers VK_ERROR_OUT_OF_DATE_KHR
//     so Filament recreates instead of rendering into
//     replaced images.
//   * present is bookkeeping (xrEndFrame presents); the
//     finished-drawing semaphore is recorded per eye for
//     the shell to wait before releasing the image —
//     consume_finished_drawing_semaphore hands it over
//     exactly once.
//   * getCustomization turns off
//     transitionSwapChainImageLayoutForPresent: the
//     runtime, not a window system, consumes the image
//     at xrEndFrame, so Filament must not transition it
//     to a present layout.
//   * getSwapchainInstanceExtensions / createVkSurfaceKHR:
//     no surface exists, none is asked for or created.
#pragma once

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <array>

#include <backend/platforms/VulkanPlatform.h>

#include "linkpoint_oculus/filament_swapchain_registry.h"

namespace lpoculus {

class XrFilamentPlatform
    : public filament::backend::VulkanPlatform {
public:
    XrFilamentPlatform() = default;
    ~XrFilamentPlatform() override = default;

    // Shell side, before Engine creation: adopt the
    // ready seam plan's bundles.
    FilamentSwapchainDecision configure(
        const FilamentSeamPlan& plan) {
        return registry_.configure(plan);
    }

    // Shell side, per frame after xrAcquireSwapchainImage
    // + xrWaitSwapchainImage for the eye.
    FilamentSwapchainDecision set_shell_acquired(
        size_t eye_index, uint32_t image_index) {
        return registry_.set_shell_acquired(eye_index,
                                            image_index);
    }

    // Shell side (M19.25): withdraw a recorded index
    // Filament never acquired (beginFrame refused).
    FilamentSwapchainDecision withdraw_shell_acquired(
        size_t eye_index) {
        return registry_.withdraw_shell_acquired(eye_index);
    }

    // Shell side, after Filament present: the semaphore
    // Filament signalled when drawing finished, to wait
    // before xrReleaseSwapchainImage/xrEndFrame. Null
    // when none is pending; each semaphore is handed over
    // exactly once. Returned as void* (VkSemaphore) so
    // shell code needs no Vulkan headers.
    void* consume_finished_drawing_semaphore(
        size_t eye_index);

    FilamentSwapchainRegistry& registry() {
        return registry_;
    }
    const FilamentSwapchainRegistry& registry() const {
        return registry_;
    }

    Customization getCustomization() const noexcept override;

    // No VkSurfaceKHR: presentation is xrEndFrame.
    SwapChainPtr createSwapChain(void* native_window,
                                 uint64_t flags = 0,
                                 VkExtent2D extent = {0, 0})
        override;
    SwapChainBundle getSwapChainBundle(
        SwapChainPtr handle) override;
    VkResult acquire(SwapChainPtr handle,
                     ImageSyncData* out_image_sync_data)
        override;
    VkResult present(SwapChainPtr handle, uint32_t index,
                     VkSemaphore finished_drawing) override;
    bool hasResized(SwapChainPtr handle) override;
    bool isProtected(SwapChainPtr handle) override;
    VkResult recreate(SwapChainPtr handle) override;
    void destroy(SwapChainPtr handle) override;

protected:
    ExtensionSet getSwapchainInstanceExtensions() const
        override;
    SurfaceBundle createVkSurfaceKHR(void* native_window,
                                     VkInstance instance,
                                     uint64_t flags) const
        noexcept override;

private:
    FilamentSwapchainRegistry registry_;
    std::array<void*, 2> finished_drawing_{{nullptr,
                                             nullptr}};
};

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
