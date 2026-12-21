// filament_platform.cpp — see filament_platform.h.
//
// Empty translation unit unless Filament is linked
// (LINKPOINT_OCULUS_HAVE_FILAMENT). M19.21: thin
// translation between Filament's VulkanPlatform surface
// and FilamentSwapchainRegistry, which owns all state and
// is harness-tested without Filament headers. Nothing
// here invents an image, an index, or a presentation:
// every answer comes from the registry or is a named
// Vulkan failure.
#include "linkpoint_oculus/filament_platform.h"

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

namespace lpoculus {
namespace {

// Filament's SwapChain is an opaque handle with a
// protected destructor; the derived object carries the
// registry handle and is deleted here in destroy().
struct XrSwapChain
    : public filament::backend::Platform::SwapChain {
    FilamentSwapchainHandle registry_handle;
    size_t eye_index = 0;
};

XrSwapChain* as_xr(
    filament::backend::Platform::SwapChain* handle) {
    return static_cast<XrSwapChain*>(handle);
}

}  // namespace

void* XrFilamentPlatform::consume_finished_drawing_semaphore(
    size_t eye_index) {
    if (eye_index >= finished_drawing_.size()) {
        return nullptr;
    }
    void* semaphore = finished_drawing_[eye_index];
    finished_drawing_[eye_index] = nullptr;
    return semaphore;
}

XrFilamentPlatform::Customization
XrFilamentPlatform::getCustomization() const noexcept {
    Customization customization;
    // xrEndFrame consumes the image; there is no window
    // present for Filament to transition towards.
    customization.transitionSwapChainImageLayoutForPresent =
        false;
    return customization;
}

XrFilamentPlatform::SwapChainPtr
XrFilamentPlatform::createSwapChain(void* native_window,
                                    uint64_t /*flags*/,
                                    VkExtent2D extent) {
    if (native_window == nullptr) {
        return nullptr;
    }
    const auto* token =
        static_cast<const XrFilamentEyeToken*>(native_window);
    const FilamentSwapchainDecision decision =
        registry_.create(token->eye_index, extent.width,
                         extent.height);
    if (!decision.ok()) {
        return nullptr;
    }
    auto* swapchain = new XrSwapChain();
    swapchain->registry_handle = decision.handle;
    swapchain->eye_index = token->eye_index;
    return swapchain;
}

XrFilamentPlatform::SwapChainBundle
XrFilamentPlatform::getSwapChainBundle(
    SwapChainPtr handle) {
    SwapChainBundle bundle;
    if (handle == nullptr) {
        return bundle;
    }
    FilamentEyeBundle eye_bundle;
    if (!registry_.bundle(as_xr(handle)->registry_handle,
                          &eye_bundle)) {
        return bundle;
    }
    for (void* color : eye_bundle.colors) {
        bundle.colors.push_back(
            static_cast<VkImage>(color));
    }
    bundle.depth = static_cast<VkImage>(eye_bundle.depth);
    bundle.colorFormat =
        static_cast<VkFormat>(eye_bundle.color_format);
    bundle.depthFormat =
        static_cast<VkFormat>(eye_bundle.depth_format);
    bundle.extent = VkExtent2D{eye_bundle.width,
                               eye_bundle.height};
    bundle.layerCount = eye_bundle.layer_count;
    bundle.isProtected = eye_bundle.is_protected;
    return bundle;
}

VkResult XrFilamentPlatform::acquire(
    SwapChainPtr handle,
    ImageSyncData* out_image_sync_data) {
    if (handle == nullptr ||
        out_image_sync_data == nullptr) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    const FilamentSwapchainHandle registry_handle =
        as_xr(handle)->registry_handle;
    if (registry_.has_resized(registry_handle)) {
        return VK_ERROR_OUT_OF_DATE_KHR;
    }
    const FilamentSwapchainDecision decision =
        registry_.acquire(registry_handle);
    if (!decision.ok()) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    out_image_sync_data->imageIndex = decision.image_index;
    // The shell already waited xrWaitSwapchainImage
    // before recording the index; no semaphore to signal.
    out_image_sync_data->imageReadySemaphore =
        VK_NULL_HANDLE;
    return VK_SUCCESS;
}

VkResult XrFilamentPlatform::present(
    SwapChainPtr handle, uint32_t index,
    VkSemaphore finished_drawing) {
    if (handle == nullptr) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    XrSwapChain* swapchain = as_xr(handle);
    const FilamentSwapchainDecision decision =
        registry_.present(swapchain->registry_handle, index);
    if (!decision.ok()) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    // Presentation is xrEndFrame, owned by the shell; it
    // waits this semaphore before releasing the image.
    if (swapchain->eye_index < finished_drawing_.size()) {
        finished_drawing_[swapchain->eye_index] =
            static_cast<void*>(finished_drawing);
    }
    return VK_SUCCESS;
}

bool XrFilamentPlatform::hasResized(SwapChainPtr handle) {
    return handle != nullptr &&
           registry_.has_resized(
               as_xr(handle)->registry_handle);
}

bool XrFilamentPlatform::isProtected(SwapChainPtr handle) {
    return handle != nullptr &&
           registry_.is_protected(
               as_xr(handle)->registry_handle);
}

VkResult XrFilamentPlatform::recreate(SwapChainPtr handle) {
    if (handle == nullptr) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    return registry_
                   .recreate(as_xr(handle)->registry_handle)
                   .ok()
               ? VK_SUCCESS
               : VK_ERROR_SURFACE_LOST_KHR;
}

void XrFilamentPlatform::destroy(SwapChainPtr handle) {
    if (handle == nullptr) {
        return;
    }
    XrSwapChain* swapchain = as_xr(handle);
    registry_.destroy(swapchain->registry_handle);
    if (swapchain->eye_index < finished_drawing_.size()) {
        finished_drawing_[swapchain->eye_index] = nullptr;
    }
    delete swapchain;
}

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
