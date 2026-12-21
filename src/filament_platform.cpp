// filament_platform.cpp — see filament_platform.h.
//
// Empty translation unit unless Filament is linked
// (LINKPOINT_OCULUS_HAVE_FILAMENT). The overrides are the
// honest minimum for M19.20: no surface, and swapchain
// calls fail/null until the Engine-creation leg wires the
// per-eye OpenXR bundles through (filament_seam_probe.h).
// Nothing here pretends an image was acquired or presented.
#include "linkpoint_oculus/filament_platform.h"

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

namespace lpoculus {

XrFilamentPlatform::SwapChainPtr
XrFilamentPlatform::createSwapChain(void* /*native_window*/,
                                    uint64_t /*flags*/,
                                    VkExtent2D /*extent*/) {
    // Per-eye OpenXR bundles land with the Engine leg; a
    // null handle is Filament's failure answer, never a
    // fabricated swapchain.
    return nullptr;
}

XrFilamentPlatform::SwapChainBundle
XrFilamentPlatform::getSwapChainBundle(
    SwapChainPtr /*handle*/) {
    return SwapChainBundle{};
}

VkResult XrFilamentPlatform::acquire(
    SwapChainPtr /*handle*/,
    ImageSyncData* /*out_image_sync_data*/) {
    return VK_ERROR_SURFACE_LOST_KHR;
}

VkResult XrFilamentPlatform::present(
    SwapChainPtr /*handle*/, uint32_t /*index*/,
    VkSemaphore /*finished_drawing*/) {
    // Presentation is xrEndFrame, owned by the shell; if
    // Filament ever calls this before the Engine leg wires
    // it, failure is the honest answer.
    return VK_ERROR_SURFACE_LOST_KHR;
}

bool XrFilamentPlatform::hasResized(SwapChainPtr /*handle*/) {
    return false;
}

bool XrFilamentPlatform::isProtected(SwapChainPtr /*handle*/) {
    return false;
}

VkResult XrFilamentPlatform::recreate(SwapChainPtr /*handle*/) {
    return VK_ERROR_SURFACE_LOST_KHR;
}

void XrFilamentPlatform::destroy(SwapChainPtr /*handle*/) {}

XrFilamentPlatform::ExtensionSet
XrFilamentPlatform::getSwapchainInstanceExtensions() const {
    // No window surface, so no surface instance extensions.
    return ExtensionSet{};
}

XrFilamentPlatform::SurfaceBundle
XrFilamentPlatform::createVkSurfaceKHR(
    void* /*native_window*/, VkInstance /*instance*/,
    uint64_t /*flags*/) const noexcept {
    return SurfaceBundle{VK_NULL_HANDLE, VkExtent2D{0, 0}};
}

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
