// filament_platform.h — M19.20: the custom Filament
// VulkanPlatform subclass that will wrap the OpenXR
// swapchain images (see filament_seam_probe.h for why this
// is the seam route in Filament 1.81).
//
// Compiled only when LINKPOINT_OCULUS_HAVE_FILAMENT is
// defined (Filament headers on the include path and the
// libraries linked); without it this header is empty and
// the seam plan reports Filament not linked, by name.
// Note (verified M19.20): the Filament 1.81 release
// tarballs do not ship bluevk/BlueVK.h, which
// VulkanPlatform.h includes — subclassing it needs a
// Filament source build (or vendored bluevk), not just the
// release headers. This subclass was syntax-checked
// against the pinned 1.81 headers with a local bluevk
// type stub; the Engine leg must solve the real include. The
// subclass overrides the swapchain surface of
// filament::backend::VulkanPlatform:
//
//   * getSwapchainInstanceExtensions / createVkSurfaceKHR:
//     no window surface exists — the OpenXR runtime owns
//     presentation, so no surface extensions are asked for
//     and no VkSurfaceKHR is ever created.
//   * createSwapChain / getSwapChainBundle / acquire /
//     present / hasResized / isProtected / recreate /
//     destroy: per-eye bundles over the OpenXR images,
//     acquire returning the shell-acquired index, present
//     a no-op towards the runtime (xrEndFrame presents).
//     These land with the Engine-creation leg; this leg
//     pins the subclass shape against the 1.81 headers so
//     that leg starts from a compiling platform, not a
//     guess. Until then the overrides below are the honest
//     minimum: surface-less, and every swapchain call
//     answers failure/null rather than pretending an image
//     exists.
#pragma once

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <backend/platforms/VulkanPlatform.h>

namespace lpoculus {

class XrFilamentPlatform
    : public filament::backend::VulkanPlatform {
public:
    XrFilamentPlatform() = default;
    ~XrFilamentPlatform() override = default;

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
};

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
