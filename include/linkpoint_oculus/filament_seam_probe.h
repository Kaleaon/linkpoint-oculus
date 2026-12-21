// filament_seam_probe.h — M19.20: the Filament seam, planned
// against the real Filament 1.81 headers and validated live
// inside the begun frame.
//
// SCOPE.md calls Filament rendering into OpenXR Vulkan
// swapchain images the least-proven seam. Reading the pinned
// Filament 1.81 headers (tools/filament v1.81.0, the version
// the Android shell ships) settles the route:
//
//   * Texture::Builder::import(intptr_t) imports only OpenGL
//     texture ids and Metal textures — there is no VkImage
//     import, so handing Filament an OpenXR image as a
//     Texture/RenderTarget attachment is not available.
//   * The supported route is a custom platform:
//     filament::backend::VulkanPlatform is subclassable, its
//     createSwapChain / getSwapChainBundle / acquire /
//     present are virtual, and VulkanSharedContext (VkInstance,
//     VkPhysicalDevice, VkDevice, graphics queue family +
//     index) is passed via Engine::Builder::sharedContext —
//     the header says this is "specifically necessary if the
//     client wishes to override the swapchain API". So the
//     shell keeps owning the VkDevice the OpenXR session was
//     created on, Filament shares it, and a platform subclass
//     (filament_platform.h, compiled only when Filament is
//     linked) reports each eye's OpenXR swapchain images as
//     the SwapChainBundle colours. One Filament swapchain
//     per eye; the renderer draws the left view to one and
//     the right view to the other.
//   * acquire() must return the image index the shell
//     already acquired from OpenXR for that eye (the shell
//     owns xrAcquireSwapchainImage/xrWaitSwapchainImage and
//     the release after Filament's fence); present() is a
//     no-op towards the runtime — xrEndFrame is presentation.
//   * The bundle depth image is the platform's own: OpenXR
//     gives colour images only, so the platform creates and
//     owns a depth VkImage per eye at the swapchain extent.
//   * Filament wants its own graphics queue index when the
//     family has one to spare (VulkanSharedContext comment);
//     with a single-queue family the shell and Filament
//     share queue 0 and must never submit concurrently —
//     the plan names which case applies instead of assuming.
//
// This leg builds and validates that plan from the live
// handles inside the begun frame (VkInstance and
// VkPhysicalDevice now thread through the session/swapchain/
// frame live handles for exactly this) and reports it at
// startup. It does not create a Filament Engine: Filament is
// not linked into this build yet, and the plan says so by
// name (filament_linked=false is a blocker for engine
// creation, never silently ready). Linking Filament in CI
// and creating the Engine on the shared context is the next
// leg. UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_swapchain_clear_probe.h"
#include "linkpoint_oculus/xr_swapchain_probe.h"

namespace lpoculus {

// Where the bundle depth image comes from. OpenXR swapchains
// are colour-only, so the custom platform creates and owns
// one depth VkImage per eye; there is no runtime depth image
// to borrow.
enum class FilamentDepthStrategy {
    kPlatformOwnedDepthImage = 0,
};

// The pure Filament seam plan: everything
// VulkanSharedContext + the per-eye SwapChainBundles will
// take, built from the live handles. `blockers` is every
// reason an Engine must not be created on this plan; empty
// = ready. Handles are opaque void* — pass them to Filament,
// never dereference.
struct FilamentSeamPlan {
    void* vk_instance = nullptr;
    void* vk_physical_device = nullptr;
    void* vk_device = nullptr;
    int32_t graphics_queue_family = kNoQueueFamily;
    uint32_t queue_count_in_family = 0;
    // The shell submits its clear on queue 0 (the session
    // binding's queue). Filament gets queue 1 when the
    // family has it; otherwise it shares queue 0 and
    // filament_queue_shared says submissions must serialize.
    uint32_t shell_queue_index = 0;
    uint32_t filament_queue_index = 0;
    bool filament_queue_shared = true;
    int64_t format = kNoFormat;
    uint64_t usage_flags = 0;
    std::vector<SwapchainEyeInputs> eyes;
    // VkImage handles per eye, enumeration order — the
    // SwapChainBundle colours for that eye's Filament
    // swapchain.
    std::vector<std::vector<void*>> images;
    FilamentDepthStrategy depth_strategy =
        FilamentDepthStrategy::kPlatformOwnedDepthImage;
    bool filament_linked = false;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the plan. Null instance/physical/device, no queue
// family, a family with zero queues, no chosen format,
// swapchains without colour-attachment usage, non-two eyes,
// zero extents, an MSAA sample count (the bundle has no
// resolve path — Filament renders single-sample into the
// bundle), empty/null/repeated image handles, and Filament
// not linked into the build each block by name. Fields are
// filled even when blocked, so the caller can log what
// would have been asked; ready() is the only go signal.
FilamentSeamPlan build_filament_seam_plan(
    void* vk_instance, void* vk_physical_device,
    void* vk_device, int32_t graphics_queue_family,
    uint32_t queue_count_in_family, int64_t format,
    uint64_t usage_flags,
    const std::vector<SwapchainEyeInputs>& eyes,
    const std::vector<std::vector<void*>>& images,
    bool filament_linked);

// One eye's SwapChainBundle inputs, mirroring
// VulkanPlatform::SwapChainBundle (colors, depth,
// colorFormat, depthFormat, extent, layerCount,
// isProtected). Depth starts null/undefined here: the
// platform creates its own depth image (M19.26,
// filament_depth_plan.h) and the registry attaches it
// to this bundle before Engine creation; it is not an
// OpenXR handle.
struct FilamentEyeBundle {
    std::vector<void*> colors;  // VkImage, enumeration order
    void* depth = nullptr;
    int64_t color_format = kNoFormat;
    int64_t depth_format = kNoFormat;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t layer_count = 1;
    bool is_protected = false;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Extracts one eye's bundle from a plan. A blocked plan
// carries its blockers through; an eye index outside the
// plan blocks by name — the platform never invents a bundle
// for an eye the runtime did not give images for.
FilamentEyeBundle build_filament_eye_bundle(
    const FilamentSeamPlan& plan, size_t eye_index);

// The acquire mapping: Filament's platform acquire() must
// hand back exactly the index the shell acquired from
// OpenXR for that eye. `blockers` empty = the index may be
// returned to Filament.
struct FilamentAcquireDecision {
    uint32_t image_index = 0;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

// Validates the shell-acquired index against the eye's
// bundle. A blocked bundle carries its blockers through; an
// index outside the bundle's colours blocks by name —
// Filament must never be told to render into an image the
// runtime did not hand over.
FilamentAcquireDecision evaluate_filament_acquire(
    const FilamentEyeBundle& bundle,
    uint32_t acquired_index);

// Outcome of one seam probe. `attempted` means the live
// handles were handed to the plan builder inside a begun
// frame; `plan_ready` is the builder's verdict (false today
// even on a headset PC, because Filament is not linked yet —
// named in blockers). No runtime / no begun frame is named
// not-attempted, never a faked plan.
struct FilamentSeamProbe {
    bool attempted = false;
    bool plan_ready = false;
    bool filament_linked = false;
    bool filament_queue_shared = true;
    uint32_t filament_queue_index = 0;
    int32_t graphics_queue_family = kNoQueueFamily;
    int64_t format = kNoFormat;
    std::vector<SwapchainEyeInputs> eyes;
    std::vector<uint32_t> images_per_eye;
    XrSwapchainClearProbe clear_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Runs the leg: the M19.17 clear probe with a located
// observer that builds the seam plan from the live handles
// inside the begun frame. `path` overrides the Vulkan
// loader name (harness honesty check). Without the OpenXR
// SDK at build time, or with no runtime answering, this is
// named not-attempted.
FilamentSeamProbe probe_filament_seam(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "");

// One human line for the mirror status area / console, e.g.
// "Filament seam plan ready (probe): shared VkDevice, queue
// family 0 (Filament queue 1), format 43, 2064x2208, images
// 3/3, platform-owned depth", "Filament seam plan blocked
// (probe): <first blocker> (+N more)", or "Filament seam
// not attempted: <first blocker>".
std::string filament_seam_summary(
    const FilamentSeamProbe& probe);

}  // namespace lpoculus
