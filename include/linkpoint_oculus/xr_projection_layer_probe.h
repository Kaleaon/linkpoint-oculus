// xr_projection_layer_probe.h — M19.15: projection layer
// construction from located views + per-eye swapchains.
//
// M19.14 located and validated both views inside the begun
// frame and destroyed the reference space. A projection layer
// is the next consumer: per eye, the located pose/FOV plus a
// sub-image naming that eye's swapchain and its full extent.
// This leg builds and validates exactly that layer live inside
// the frame (located-views observer hook into M19.14; empty =
// M19.14 unchanged) — and deliberately does NOT submit it:
// the swapchain images have never been written, so submitting
// would put undefined contents in front of a wearer. The
// Vulkan clear leg (image handles + device/queue plumbing)
// comes next; only then does xrEndFrame carry this layer.
// Until then the frame still ends with zero layers, named in
// the summary, never dressed up as rendered.
//
// Pure half (mirrors, layer builder, summary) needs no
// OpenXR/Vulkan headers so the harness pins it. The live half
// rides the M19.14 probe; without the SDK or a runtime it
// returns not-attempted with the reason named.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift runtime answers.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_locate_views_probe.h"
#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

// OpenXR enum values, spelled as plain numbers (verified
// against the pinned 1.1.65 headers, M19.15).
constexpr int32_t kXrTypeCompositionLayerProjection = 35;
constexpr int32_t kXrTypeCompositionLayerProjectionView = 48;

// XrCompositionLayerFlags: 0 = opaque layer, no source-alpha
// blending. The M19.3-selected blend mode is opaque and the
// swapchain format is an opaque colour format, so no flag is
// guessed on.
constexpr uint64_t kCompositionLayerFlagsNone = 0;

// Mirrors, spelled locally; size asserts pin the 64-bit ABI
// (all sizes verified against the pinned 1.1.65 headers:
// XrRect2Di 16 B, XrSwapchainSubImage 32 B,
// XrCompositionLayerProjectionView 96 B,
// XrCompositionLayerProjection 48 B).
struct Rect2DiMirror {
    int32_t offset_x = 0;
    int32_t offset_y = 0;
    int32_t extent_width = 0;
    int32_t extent_height = 0;
};
static_assert(sizeof(Rect2DiMirror) == 16,
              "XrRect2Di ABI is 16 bytes");

struct SwapchainSubImageMirror {
    void* swapchain = nullptr;  // XrSwapchain
    Rect2DiMirror image_rect;
    uint32_t image_array_index = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SwapchainSubImageMirror) == 32,
              "XrSwapchainSubImage ABI is 32 bytes on 64-bit");

struct CompositionLayerProjectionViewMirror {
    int32_t type = kXrTypeCompositionLayerProjectionView;
    const void* next = nullptr;
    PoseMirror pose;
    FovMirror fov;
    SwapchainSubImageMirror sub_image;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(CompositionLayerProjectionViewMirror) ==
                      96,
              "XrCompositionLayerProjectionView ABI is 96 "
              "bytes on 64-bit");

struct CompositionLayerProjectionMirror {
    int32_t type = kXrTypeCompositionLayerProjection;
    const void* next = nullptr;
    uint64_t layer_flags = kCompositionLayerFlagsNone;
    void* space = nullptr;  // XrSpace
    uint32_t view_count = 0;
    const CompositionLayerProjectionViewMirror* views =
        nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(CompositionLayerProjectionMirror) == 48,
              "XrCompositionLayerProjection ABI is 48 bytes "
              "on 64-bit");

// The pure inputs one projection layer will take. `blockers`
// is every reason the layer must not be built/submitted;
// empty = ready. The layer struct itself is materialised by
// layer_for() once the views array has its final address —
// storing a pointer into a movable struct would dangle.
struct XrProjectionLayerInputs {
    void* space = nullptr;
    uint64_t layer_flags = kCompositionLayerFlagsNone;
    std::vector<CompositionLayerProjectionViewMirror> views;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }

    // The XrCompositionLayerProjection mirror naming
    // `views_array` (must be views.data() at its final
    // address, alive until xrEndFrame returns).
    CompositionLayerProjectionMirror layer_for(
        const CompositionLayerProjectionViewMirror*
            views_array) const;
};

// Builds the layer inputs from the live reference space, the
// validated located views, the per-eye swapchain handles, and
// the per-eye extents those swapchains were created with.
// Exactly two of everything, a non-null space, non-null
// distinct swapchains, positive extents that fit XrRect2Di,
// and views passing validate_located_views — anything less
// blocks by name. Each view's sub-image is the full extent at
// offset 0,0, array index 0 (one swapchain per eye, no atlas
// guessed).
XrProjectionLayerInputs build_xr_projection_layer_inputs(
    void* space, const std::vector<ViewMirror>& located_views,
    const std::vector<void*>& swapchains,
    const std::vector<SwapchainEyeInputs>& eyes);

// Outcome of one projection-layer construction probe.
// `attempted` means located views were actually handed to the
// builder inside a begun frame; blocked inputs, no runtime,
// and a frame that never began are not attempts (each named
// in blockers/reason/locate_probe). `layer_built` never
// implies submitted — see the header note.
struct XrProjectionLayerProbe {
    bool attempted = false;
    bool layer_built = false;
    uint32_t view_count = 0;
    std::vector<SwapchainEyeInputs> eyes;
    // Always false in M19.15: images are unwritten until the
    // clear leg. Kept explicit so no summary can imply a
    // submission that did not happen.
    bool layer_submitted = false;
    XrLocateViewsProbe locate_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Runs the whole leg: the M19.14 locate-views probe with an
// observer that, while the reference space is still alive
// inside the begun frame, builds and validates the projection
// layer from the located views and the frame's per-eye
// swapchains/extents. Standalone, the layer is not
// submitted; the frame ends with zero layers as in M19.13
// (M19.18 submits it over cleared images).
// `path` overrides the Vulkan loader name (harness honesty
// check). Without the OpenXR SDK at build time, or with no
// runtime answering, this is named not-attempted — never a
// faked layer.
XrProjectionLayerProbe probe_xr_projection_layer(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "");

// One human line for the mirror status area / console, e.g.
// "OpenXR projection layer built (probe): 2 views, 2064x2208
// per eye, not submitted by the standalone projection leg",
// "OpenXR projection layer not attempted: <first
// blocker> (+N more)", or "OpenXR projection layer failed:
// <reason>".
std::string xr_projection_layer_summary(
    const XrProjectionLayerProbe& probe);

}  // namespace lpoculus
