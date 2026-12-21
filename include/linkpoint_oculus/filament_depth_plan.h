// filament_depth_plan.h — M19.26: the platform-owned
// depth image leg. Cube content needs depth; until now
// the SwapChainBundle depth was null (M19.20 seam:
// OpenXR gives colour images only, so the platform
// creates and owns one depth VkImage per eye at the
// swapchain extent).
//
// Ownership and ordering (pinned in the engine plan's
// creation/teardown order):
//   * Created on the shell thread after the registry is
//     configured from the seam plan and BEFORE the
//     Filament Engine is built, then attached to the
//     registry bundles — Filament reads the bundle when
//     it creates each eye swapchain, so depth must
//     already be in it; attaching under a live Filament
//     swapchain is refused by the registry.
//   * Destroyed after the eye swapchains and the Engine
//     (Filament may hold image views of the depth image
//     until then), before the platform and long before
//     the shell VkDevice/session. A still-pending image
//     or an incomplete teardown flush leaks depth by
//     name with the Engine (frame teardown decision),
//     never destroys under unproven GPU work.
//   * Any creation failure fails Engine creation by
//     name, so the frame leg takes its existing named
//     clear fallback — submission is never broken and
//     no null-depth rendering is attempted silently.
//
// Format choice is live truth, not assumption: the
// physical device is queried
// (vkGetPhysicalDeviceFormatProperties) for each
// candidate in preference order and the first whose
// optimal-tiling features carry
// DEPTH_STENCIL_ATTACHMENT wins; none supported blocks
// by name. Preference: D32_SFLOAT (precision at the
// scene plan's 512 m far plane), then D24_UNORM_S8_UINT
// and D32_SFLOAT_S8_UINT (stencil available if a later
// leg wants it), then D16_UNORM last. Memory must be
// device-local (depth attachment traffic never belongs
// in host memory); no device-local type in the image's
// memoryTypeBits blocks by name.
//
// The pure half (format choice, memory-type choice,
// plan validation, teardown decision) is always
// compiled and harness-tested. The live owner
// (FilamentDepthImages) resolves Vulkan entry points
// from the dynamically loaded loader — no Vulkan
// headers, the established shell pattern — resolving
// every entry point before creating anything, and
// rolling back partial creation. Creation itself has
// not been exercised: no runtime/headset here.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_seam_probe.h"

namespace lpoculus {

// VkFormat values (Vulkan spec), spelled locally like
// the other shell mirrors.
constexpr int64_t kVkFormatD16Unorm = 124;
constexpr int64_t kVkFormatD32Sfloat = 126;
constexpr int64_t kVkFormatD24UnormS8Uint = 129;
constexpr int64_t kVkFormatD32SfloatS8Uint = 130;
// VkFormatFeatureFlagBits / VkMemoryPropertyFlagBits /
// VkImageUsageFlagBits values.
constexpr uint32_t
    kVkFormatFeatureDepthStencilAttachmentBit = 0x200;
constexpr uint32_t kVkMemoryPropertyDeviceLocalBit = 0x1;
constexpr uint32_t
    kVkImageUsageDepthStencilAttachmentBit = 0x20;

// Candidate depth formats in preference order (see
// header). The live owner queries exactly these.
std::vector<int64_t> filament_depth_format_preference();

// One candidate's queried support: the
// optimalTilingFeatures vkGetPhysicalDeviceFormat-
// Properties reported for `format`.
struct FilamentDepthFormatCandidate {
    int64_t format = kNoFormat;
    uint32_t optimal_tiling_features = 0;
};

struct FilamentDepthFormatDecision {
    int64_t format = kNoFormat;
    bool has_stencil = false;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

// Picks the first preference-order candidate whose
// optimal tiling supports depth-stencil attachment.
// Candidates outside the preference list are ignored
// (never invent a format); none supported blocks by
// name, listing what was queried.
FilamentDepthFormatDecision choose_filament_depth_format(
    const std::vector<FilamentDepthFormatCandidate>&
        candidates);

struct FilamentDepthMemoryDecision {
    uint32_t memory_type_index = 0;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

// Picks the first memory type allowed by the image's
// memoryTypeBits whose property flags are device-local.
// `type_property_flags` is the physical device's memory
// types in order. No device-local type in the bits
// blocks by name.
FilamentDepthMemoryDecision
choose_filament_depth_memory_type(
    uint32_t memory_type_bits,
    const std::vector<uint32_t>& type_property_flags);

// Everything vkCreateImage will take per eye, as pure
// data. Single-sample, single mip, single layer,
// optimal tiling, depth-stencil-attachment usage only —
// matching the seam plan's single-sample bundle.
struct FilamentDepthPlan {
    int64_t format = kNoFormat;
    bool has_stencil = false;
    uint32_t usage_flags =
        kVkImageUsageDepthStencilAttachmentBit;
    uint32_t samples = 1;
    uint32_t mip_levels = 1;
    uint32_t array_layers = 1;
    std::array<uint32_t, 2> widths{{0, 0}};
    std::array<uint32_t, 2> heights{{0, 0}};
    size_t eye_count = 0;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the plan from a seam plan and a format
// decision. A blocked seam or format decision carries
// its blockers through; non-two eyes, zero extents, and
// an unchosen format each block by name (hand-built
// inputs are re-validated, not trusted).
FilamentDepthPlan build_filament_depth_plan(
    const FilamentSeamPlan& seam,
    const FilamentDepthFormatDecision& format);

enum class FilamentDepthTeardownAction {
    kNothingLive = 0,  // no depth images to destroy
    kDestroyDepth,     // Engine gone, safe to destroy
    kLeakByName,       // pending/unproven: leak, named
};

struct FilamentDepthTeardownDecision {
    FilamentDepthTeardownAction action =
        FilamentDepthTeardownAction::kNothingLive;
    std::vector<std::string> blockers;
};

// Teardown decision: depth may be destroyed only once
// the Engine is gone, no OpenXR image is pending, and
// the teardown flush completed. Otherwise it leaks by
// name with the Engine — destroying a depth image
// Filament may still reference is worse.
FilamentDepthTeardownDecision
build_filament_depth_teardown_decision(bool depth_created,
                                       bool engine_live,
                                       bool image_pending,
                                       bool flushed);

// One human line, e.g. "Filament depth plan ready:
// format 126 per eye at 2064x2208, device-local,
// platform-owned" or "Filament depth plan blocked:
// <first> (+N more)".
std::string filament_depth_plan_summary(
    const FilamentDepthPlan& plan);

struct FilamentDepthDecision {
    int64_t format = kNoFormat;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

// Live owner of the per-eye depth VkImage + VkDeviceMemory
// on the shell VkDevice. Create before the Engine,
// destroy after it (see header). The Vulkan loader
// library stays open while images live so destroy entry
// points remain valid; `loader_path` empty means the
// platform default (vulkan-1.dll / libvulkan.so.1).
class FilamentDepthImages {
public:
    FilamentDepthImages() = default;
    FilamentDepthImages(const FilamentDepthImages&) =
        delete;
    FilamentDepthImages& operator=(
        const FilamentDepthImages&) = delete;
    // Best-effort destroy; the shell VkDevice must
    // outlive this object (engine wrapper ordering).
    ~FilamentDepthImages();

    // Queries format support on the seam's physical
    // device, builds the plan, creates + allocates +
    // binds one depth image per eye. Any failure rolls
    // back what was created and names its blocker; a
    // second create while live blocks.
    FilamentDepthDecision create(
        const FilamentSeamPlan& seam,
        const std::string& loader_path = "");

    // Destroys images then frees memory, right eye
    // first. Idempotent: nothing live is ok.
    FilamentDepthDecision destroy();

    bool created() const { return created_; }
    int64_t format() const { return plan_.format; }
    const FilamentDepthPlan& plan() const { return plan_; }
    // VkImage handle per eye (opaque), null when not
    // created or eye out of range.
    void* image(size_t eye_index) const;

private:
    void destroy_locked();

    FilamentDepthPlan plan_;
    void* vk_device_ = nullptr;
    void* library_ = nullptr;
    std::array<void*, 2> images_{{nullptr, nullptr}};
    std::array<void*, 2> memory_{{nullptr, nullptr}};
    bool created_ = false;
};

}  // namespace lpoculus
