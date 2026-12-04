// xr_swapchain.h — M2 stereo swapchain + frame-loop scaffolding.
//
// The least-proven seam in SCOPE.md: Filament rendering into OpenXR
// Vulkan swapchain images. This header is the half that IS provable
// on the Linux dev VM — the runtime-independent logic the shell must
// get right before any pixels exist:
//   * swapchain format negotiation (pick from what the runtime
//     actually enumerates — the runtime is the authority, never the
//     shell's wish list);
//   * per-eye frames: pose + FOV from xrLocateViews, projection via
//     the xr_math seam, view matrix from the eye pose;
//   * the OpenXR per-frame call order as a state machine
//     (begin -> acquire -> wait -> render -> release -> end);
//   * swapchain image layout (one image per eye, or one wide image
//     split side-by-side).
// The Filament half — handing the acquired VkImage to Filament — is
// NOT in this module: it needs the Filament 1.81 headers and a
// Windows build to prove, and is documented in docs/M2-SPIKE.md as
// the next chunk. Nothing here calls OpenXR or Filament; the SDK
// build wires these helpers to the real xr* calls, the stub build
// uses them only through the harness.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves the real calls.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

// Vulkan format codes (VkFormat values) the shell prefers, in order.
// sRGB first: the Rift runtime's swapchain is expected to be sRGB,
// and the linear fallbacks exist only so a runtime that enumerates
// no sRGB format still gets a working swapchain. These are just
// numbers here — choose_swapchain_format only ever returns a code
// the runtime itself enumerated.
inline constexpr int64_t kVkFormatR8G8B8A8Srgb = 43;    // VK_FORMAT_R8G8B8A8_SRGB
inline constexpr int64_t kVkFormatB8G8B8R8A8Srgb = 50;  // VK_FORMAT_B8G8B8R8A8_SRGB
inline constexpr int64_t kVkFormatR8G8B8A8Unorm = 37;   // VK_FORMAT_R8G8B8A8_UNORM
inline constexpr int64_t kVkFormatB8G8B8R8A8Unorm = 44; // VK_FORMAT_B8G8B8R8A8_UNORM
inline constexpr int64_t kNoFormat = 0;

// Preferred order, as passed to choose_swapchain_format.
inline constexpr int64_t kPreferredFormats[] = {
    kVkFormatR8G8B8A8Srgb, kVkFormatB8G8B8R8A8Srgb,
    kVkFormatR8G8B8A8Unorm, kVkFormatB8G8B8R8A8Unorm,
};
inline constexpr size_t kPreferredFormatCount = 4;

// First preferred format that the runtime actually supports, or
// kNoFormat when nothing matches. NULL / empty lists are kNoFormat,
// never a crash.
int64_t choose_swapchain_format(const int64_t* supported, size_t supported_count,
                                const int64_t* preferred, size_t preferred_count);

// Swapchain image size from xrEnumerateViewConfigurationViews'
// recommended sizes. Valid: each side 1..4096. The shell never asks
// for more than the runtime recommends (upscaling is the runtime's
// job, not ours).
inline constexpr uint32_t kMaxSwapchainDimension = 4096;
bool valid_extent(uint32_t width, uint32_t height);

enum class SwapchainLayout : int32_t {
    kPerEyeImages = 0,        // one swapchain image per eye, full size
    kSingleImageSideBySide = 1,  // one wide image; left half / right half
};

struct ImageRect {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t width = 0;
    uint32_t height = 0;
};

// The sub-rectangle of the swapchain image one eye renders into.
// Per-eye images: the whole image for either eye. Side-by-side:
// the width must be even (clean halves) and eye 0 takes the left
// half, eye 1 the right. Bad eye / bad layout / NULL out is false.
bool eye_subrect(int eye, SwapchainLayout layout, uint32_t width, uint32_t height,
                 ImageRect* out);

struct SwapchainConfig {
    int64_t format = kNoFormat;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t image_count = 0;  // shell policy: 2..8 (double-buffered minimum)
    SwapchainLayout layout = SwapchainLayout::kPerEyeImages;
};

// format != kNoFormat, valid extent, image_count 2..8.
bool valid_swapchain_config(const SwapchainConfig& cfg);

// View matrix from a head pose (row-major double[16], OpenGL view
// space: the eye's forward maps to -Z, right to +X, up to +Y).
// eye: 0 = left, 1 = right; the IPD offset follows the xr_math seam
// (left = head - IPD/2 * right). The live path does NOT use this —
// xrLocateViews hands the shell per-eye poses verbatim, and the
// runtime already applied the wearer's IPD. This is for the
// flat-fallback / harness path where only the head pose is known.
bool eye_view_matrix(const double head_position[3], const double head_orientation[4],
                     int eye, double ipd_meters, double out[16]);

// View matrix from a single pose (position + orientation), no IPD
// offset — the per-eye pose the runtime returned, used verbatim.
bool view_matrix_from_pose(const double position[3], const double orientation[4],
                           double out[16]);

// One eye's frame: the pose + FOV xrLocateViews returned, with the
// projection (xr_math seam) and view matrices built from them.
// near/far follow fov_to_projection's rules (near > 0, far > near).
struct EyeFrame {
    double position[3] = {0.0, 0.0, 0.0};
    double orientation[4] = {0.0, 0.0, 0.0, 1.0};
    Fov fov{};
    double projection[16] = {};
    double view[16] = {};
    bool valid = false;
};

bool build_eye_frame(const double position[3], const double orientation[4],
                     const Fov& fov, double near_m, double far_m, EyeFrame* out);

// Frame loop: mirrors the OpenXR per-frame call order exactly.
//   begin_frame (xrWaitFrame + xrBeginFrame)
//     -> acquire_image (xrAcquireSwapchainImage)
//     -> wait_image (xrWaitSwapchainImage) — render happens here
//     -> release_image (xrReleaseSwapchainImage)
//     -> end_frame (xrEndFrame)
// A call out of order returns false, leaves the state alone, and
// sets last_error. abort_frame() abandons a frame in progress
// (begin..release) back to IDLE without counting it — the recovery
// path when a frame fails partway (e.g. xrWaitFrame returned
// XR_ERROR, or the render leg threw). end_frame() is the only path
// that increments frame_index().
enum class FrameState : int32_t {
    kIdle = 0,
    kFrameBegun = 1,
    kImageAcquired = 2,
    kImageReady = 3,
    kImageReleased = 4,
};

class FrameLoop {
public:
    bool begin_frame();     // kIdle -> kFrameBegun
    bool acquire_image();   // kFrameBegun -> kImageAcquired
    bool wait_image();      // kImageAcquired -> kImageReady
    bool release_image();   // kImageReady -> kImageReleased
    bool end_frame();       // kImageReleased -> kIdle, frame_index++
    bool abort_frame();     // kFrameBegun..kImageReleased -> kIdle, no count

    FrameState state() const { return state_; }
    uint64_t frame_index() const { return frame_index_; }
    const std::string& last_error() const { return last_error_; }

    static const char* state_name(FrameState s);

private:
    FrameState state_ = FrameState::kIdle;
    uint64_t frame_index_ = 0;
    std::string last_error_;
};

}  // namespace lpoculus
