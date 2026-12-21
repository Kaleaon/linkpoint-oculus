// xr_locate_views_probe.h — M19.14: reference space +
// xrLocateViews inside the bounded frame cycle.
//
// M19.13 ran one frame cycle and submitted zero layers. A
// projection layer needs located views first, so this leg runs
// inside that begun frame (frame-observer hook; empty =
// M19.13 unchanged): enumerate reference spaces (bounded),
// prefer LOCAL with VIEW as the named fallback (anything else
// blocks by name — STAGE is not guessed into a seated viewer),
// xrCreateReferenceSpace with the identity pose, then
// xrLocateViews for primary-stereo at the frame's predicted
// display time. Returned views are validated (exactly two,
// orientation-valid flag, finite position, finite normalized
// orientation quaternion, finite FOV with left<right and
// down<up) and the reference space is destroyed before the
// observer returns — before xrEndFrame and session teardown on
// every path. Still zero layers submitted, nothing rendered.
//
// Pure half (mirrors, inputs builder, view validation, summary)
// needs no OpenXR/Vulkan headers so the harness pins it. The
// live half needs LINKPOINT_OCULUS_HAVE_OPENXR; without the SDK
// it returns not-attempted with the reason named.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift runtime answers.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_frame_probe.h"
#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

// OpenXR enum values, spelled as plain numbers (verified
// against the pinned 1.1.65 headers, M19.14).
constexpr int32_t kXrTypeViewLocateInfo = 6;
constexpr int32_t kXrTypeView = 7;
constexpr int32_t kXrTypeViewState = 11;
constexpr int32_t kXrTypeReferenceSpaceCreateInfo = 37;

// XrReferenceSpaceType values.
constexpr int32_t kNoReferenceSpace = 0;
constexpr int32_t kReferenceSpaceView = 1;
constexpr int32_t kReferenceSpaceLocal = 2;
constexpr int32_t kReferenceSpaceStage = 3;

// XrViewStateFlags bits.
constexpr uint64_t kViewStateOrientationValidBit = 0x1;
constexpr uint64_t kViewStatePositionValidBit = 0x2;
constexpr uint64_t kViewStateOrientationTrackedBit = 0x4;
constexpr uint64_t kViewStatePositionTrackedBit = 0x8;

// Bounded enumeration: a runtime reporting more reference
// spaces than this is named truncated, never allocated for.
constexpr uint32_t kLocateViewsMaxReferenceSpaces = 16;
// Locate capacity above the expected two so a runtime
// returning the wrong count is detected, not truncated to 2.
constexpr uint32_t kLocateViewsCapacity = 4;

// Mirrors, spelled locally; size asserts pin the 64-bit ABI
// (all sizes verified against the pinned 1.1.65 headers).
struct QuaternionMirror {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;  // identity by default
};
static_assert(sizeof(QuaternionMirror) == 16,
              "XrQuaternionf ABI is 16 bytes");

struct Vector3Mirror {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};
static_assert(sizeof(Vector3Mirror) == 12,
              "XrVector3f ABI is 12 bytes");

struct PoseMirror {
    QuaternionMirror orientation;
    Vector3Mirror position;
};
static_assert(sizeof(PoseMirror) == 28,
              "XrPosef ABI is 28 bytes");

struct FovMirror {
    float angle_left = 0.0f;
    float angle_right = 0.0f;
    float angle_up = 0.0f;
    float angle_down = 0.0f;
};
static_assert(sizeof(FovMirror) == 16, "XrFovf ABI is 16 bytes");

// Identity pose in the reference space: the viewer origin is
// wherever the runtime puts LOCAL/VIEW, no offset guessed.
struct ReferenceSpaceCreateInfoMirror {
    int32_t type = kXrTypeReferenceSpaceCreateInfo;
    const void* next = nullptr;
    int32_t reference_space_type = kNoReferenceSpace;
    PoseMirror pose_in_reference_space;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ReferenceSpaceCreateInfoMirror) == 48,
              "XrReferenceSpaceCreateInfo ABI is 48 bytes");

struct ViewLocateInfoMirror {
    int32_t type = kXrTypeViewLocateInfo;
    const void* next = nullptr;
    int32_t view_configuration_type = kViewConfigPrimaryStereo;
    int64_t display_time = 0;
    void* space = nullptr;  // XrSpace
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ViewLocateInfoMirror) == 40,
              "XrViewLocateInfo ABI is 40 bytes on 64-bit");

struct ViewStateMirror {
    int32_t type = kXrTypeViewState;
    void* next = nullptr;
    uint64_t view_state_flags = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ViewStateMirror) == 24,
              "XrViewState ABI is 24 bytes on 64-bit");

struct ViewMirror {
    int32_t type = kXrTypeView;
    void* next = nullptr;
    PoseMirror pose;
    FovMirror fov;
};
static_assert(sizeof(void*) != 8 || sizeof(ViewMirror) == 64,
              "XrView ABI is 64 bytes on 64-bit");

// "LOCAL", "VIEW", "STAGE"; unknown values named with their
// number, never guessed.
std::string reference_space_type_name(int32_t type);

// The pure inputs reference-space creation + xrLocateViews
// will take. `blockers` is every reason the leg must not be
// attempted; empty = ready.
struct XrLocateViewsInputs {
    int32_t reference_space_type = kNoReferenceSpace;
    int32_t view_configuration_type = kNoViewConfig;
    int64_t display_time = 0;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the inputs from what the runtime enumerated
// (spaces_reported distinguishes "runtime answered" from "not
// asked / call failed"), whether a live session exists, the
// selected view configuration, and the frame's predicted
// display time. LOCAL is preferred, VIEW is the named
// fallback; neither enumerated blocks by name (the enumerated
// set is listed). Non-stereo, no session, and a zero display
// time each block by name.
XrLocateViewsInputs build_xr_locate_views_inputs(
    const std::vector<int32_t>& enumerated_spaces,
    bool spaces_reported, bool session_present,
    int32_t view_configuration_type, int64_t display_time);

// Validates xrLocateViews output: exactly two views reported
// and returned, orientation-valid flag set, per-view finite
// position, finite normalized orientation (norm within 1e-3
// of 1), finite FOV with left<right and down<up. Returns every
// problem by name; empty = the views a projection layer could
// consume.
std::vector<std::string> validate_located_views(
    uint32_t reported_view_count,
    const std::vector<ViewMirror>& views,
    uint64_t view_state_flags);

// Outcome of one reference-space + locate-views probe.
// `attempted` means xrCreateReferenceSpace was actually
// called; blocked inputs, no runtime, and a frame that never
// began are not attempts (each named in
// blockers/reason/frame_probe). A created reference space is
// always destroyed before returning.
struct XrLocateViewsProbe {
    bool attempted = false;
    bool spaces_reported = false;
    uint32_t spaces_enumerated = 0;
    int32_t chosen_space_type = kNoReferenceSpace;
    bool reference_space_created = false;
    bool reference_space_destroyed = false;
    // Live XrSpace when the caller asked to keep it alive past
    // the observer for frame-end layer submission (M19.18);
    // nullptr once destroyed here. The caller then owns
    // destroying it (the frame-end cleanup does).
    void* reference_space = nullptr;
    bool reference_space_kept_alive = false;
    bool locate_attempted = false;
    uint32_t views_reported = 0;
    uint64_t view_state_flags = 0;
    std::vector<ViewMirror> views;
    bool views_validated = false;
    // XrResult from the call that stopped the leg, when one did.
    bool xr_result_reported = false;
    int32_t xr_result = 0;
    // The frame leg's own outcome (session/swapchains/frame).
    XrFrameProbe frame_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Live located views handed to an observer while the
// reference space is still alive inside the begun frame
// (M19.15 projection layer), after validation and before
// xrDestroySpace. The observer must not keep the space or
// views past returning.
using XrLocatedViewsObserver = std::function<void(
    const XrFrameLiveHandles&, void* space,
    const std::vector<ViewMirror>& views)>;

// Runs the whole leg: the M19.13 frame cycle with a frame
// observer that, inside the begun frame, enumerates reference
// spaces, creates the chosen one, locates and validates the
// views at the predicted display time, and destroys the space
// before returning. `located_observer`, when set, runs with
// the validated views and the still-live space just before
// destruction (M19.15 projection layer); empty = M19.14
// behaviour unchanged. `acquired_observer` forwards to the
// frame leg (M19.17 clear write, after acquire+wait, before
// release); `frame_end_provider` forwards likewise (M19.18
// layer submission). `keep_reference_space_alive` defers
// xrDestroySpace to the caller — only on the validated-views
// path where the located observer ran; every other path
// still destroys here, so a kept-alive space is always one
// the caller was handed. `path` overrides the Vulkan loader name
// (harness honesty check). Without the OpenXR SDK at build
// time, or with no runtime answering, this is named
// not-attempted — never faked views.
XrLocateViewsProbe probe_xr_locate_views(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "",
    const XrLocatedViewsObserver& located_observer =
        XrLocatedViewsObserver{},
    const XrAcquiredImagesObserver& acquired_observer =
        XrAcquiredImagesObserver{},
    const XrFrameEndLayerProvider& frame_end_provider =
        XrFrameEndLayerProvider{},
    bool keep_reference_space_alive = false,
    uint32_t max_frames = 1,
    const XrFrameSessionHooks& session_hooks =
        XrFrameSessionHooks{});

// One human line for the mirror status area / console, e.g.
// "OpenXR located views (probe): LOCAL reference space created
// and destroyed, 2 views located and validated, zero layers
// submitted (nothing rendered)", "OpenXR locate views not
// attempted: <first blocker> (+N more)", or "OpenXR locate
// views failed: <reason> (result N)".
std::string xr_locate_views_summary(
    const XrLocateViewsProbe& probe);

}  // namespace lpoculus
