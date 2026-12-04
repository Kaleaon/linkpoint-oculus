// xr_swapchain.cpp — M2 stereo swapchain + frame-loop scaffolding.
// See the header for the contract. Pure logic: no OpenXR calls, no
// Filament calls, no sockets — the SDK build wires these helpers to
// the real xr* functions.
#include "linkpoint_oculus/xr_swapchain.h"

namespace lpoculus {

int64_t choose_swapchain_format(const int64_t* supported, size_t supported_count,
                                const int64_t* preferred, size_t preferred_count) {
    if (!supported || !preferred) return kNoFormat;
    for (size_t p = 0; p < preferred_count; ++p) {
        for (size_t s = 0; s < supported_count; ++s) {
            if (supported[s] == preferred[p]) return preferred[p];
        }
    }
    return kNoFormat;
}

bool valid_extent(uint32_t width, uint32_t height) {
    return width >= 1 && width <= kMaxSwapchainDimension &&
           height >= 1 && height <= kMaxSwapchainDimension;
}

bool eye_subrect(int eye, SwapchainLayout layout, uint32_t width, uint32_t height,
                 ImageRect* out) {
    if (!out) return false;
    if (eye != 0 && eye != 1) return false;
    if (!valid_extent(width, height)) return false;
    if (layout == SwapchainLayout::kPerEyeImages) {
        out->x = 0;
        out->y = 0;
        out->width = width;
        out->height = height;
        return true;
    }
    if (layout == SwapchainLayout::kSingleImageSideBySide) {
        // Clean halves only — an odd width has no exact split, and
        // a one-pixel seam error in stereo is a headache, not a
        // rounding choice.
        if ((width % 2) != 0) return false;
        out->x = eye == 0 ? 0 : width / 2;
        out->y = 0;
        out->width = width / 2;
        out->height = height;
        return true;
    }
    return false;
}

bool valid_swapchain_config(const SwapchainConfig& cfg) {
    if (cfg.format == kNoFormat) return false;
    if (!valid_extent(cfg.width, cfg.height)) return false;
    if (cfg.image_count < 2 || cfg.image_count > 8) return false;
    return true;
}

bool view_matrix_from_pose(const double position[3], const double orientation[4],
                           double out[16]) {
    if (!position || !orientation || !out) return false;
    if (!finite3(position)) return false;
    double forward[3], right[3], up[3];
    const double kX[3] = {1.0, 0.0, 0.0};
    const double kY[3] = {0.0, 1.0, 0.0};
    const double kZ[3] = {0.0, 0.0, 1.0};
    if (!rotate_vector(orientation, kX, forward)) return false;
    if (!rotate_vector(orientation, kY, right)) return false;
    if (!rotate_vector(orientation, kZ, up)) return false;
    // Rows are the camera basis; translation is -basis . eye.
    // View-space z is -forward (OpenGL looks down -Z).
    for (int i = 0; i < 16; ++i) out[i] = 0.0;
    out[0] = right[0];
    out[1] = right[1];
    out[2] = right[2];
    out[3] = -(right[0] * position[0] + right[1] * position[1] +
               right[2] * position[2]);
    out[4] = up[0];
    out[5] = up[1];
    out[6] = up[2];
    out[7] = -(up[0] * position[0] + up[1] * position[1] +
              up[2] * position[2]);
    out[8] = -forward[0];
    out[9] = -forward[1];
    out[10] = -forward[2];
    out[11] = forward[0] * position[0] + forward[1] * position[1] +
              forward[2] * position[2];
    out[15] = 1.0;
    return true;
}

bool eye_view_matrix(const double head_position[3], const double head_orientation[4],
                     int eye, double ipd_meters, double out[16]) {
    if (!head_position || !head_orientation || !out) return false;
    EyeView view;
    if (!eye_view(head_position, head_orientation, eye, ipd_meters, &view))
        return false;
    // eye_view gives the eye position + target; rebuild the
    // orientation from the same quaternion so the basis is exact.
    // (The eye position is the IPD-offset head position.)
    return view_matrix_from_pose(view.eye, head_orientation, out);
}

bool build_eye_frame(const double position[3], const double orientation[4],
                     const Fov& fov, double near_m, double far_m, EyeFrame* out) {
    if (!out) return false;
    out->valid = false;
    if (!position || !orientation) return false;
    if (!finite3(position)) return false;
    if (!view_matrix_from_pose(position, orientation, out->view)) return false;
    if (!fov_to_projection(fov, near_m, far_m, out->projection)) return false;
    for (int i = 0; i < 3; ++i) out->position[i] = position[i];
    for (int i = 0; i < 4; ++i) out->orientation[i] = orientation[i];
    out->fov = fov;
    out->valid = true;
    return true;
}

const char* FrameLoop::state_name(FrameState s) {
    switch (s) {
        case FrameState::kIdle: return "IDLE";
        case FrameState::kFrameBegun: return "FRAME_BEGUN";
        case FrameState::kImageAcquired: return "IMAGE_ACQUIRED";
        case FrameState::kImageReady: return "IMAGE_READY";
        case FrameState::kImageReleased: return "IMAGE_RELEASED";
    }
    return "UNKNOWN";
}

bool FrameLoop::begin_frame() {
    if (state_ != FrameState::kIdle) {
        last_error_ = "begin_frame called while not IDLE";
        return false;
    }
    state_ = FrameState::kFrameBegun;
    return true;
}

bool FrameLoop::acquire_image() {
    if (state_ != FrameState::kFrameBegun) {
        last_error_ = "acquire_image called before begin_frame";
        return false;
    }
    state_ = FrameState::kImageAcquired;
    return true;
}

bool FrameLoop::wait_image() {
    if (state_ != FrameState::kImageAcquired) {
        last_error_ = "wait_image called before acquire_image";
        return false;
    }
    state_ = FrameState::kImageReady;
    return true;
}

bool FrameLoop::release_image() {
    if (state_ != FrameState::kImageReady) {
        last_error_ = "release_image called before wait_image";
        return false;
    }
    state_ = FrameState::kImageReleased;
    return true;
}

bool FrameLoop::end_frame() {
    if (state_ != FrameState::kImageReleased) {
        last_error_ = "end_frame called before release_image";
        return false;
    }
    state_ = FrameState::kIdle;
    ++frame_index_;
    return true;
}

bool FrameLoop::abort_frame() {
    if (state_ == FrameState::kIdle) {
        last_error_ = "abort_frame called with no frame in progress";
        return false;
    }
    state_ = FrameState::kIdle;
    return true;
}

}  // namespace lpoculus
