// xr_touch_actions_probe.h — M19.29: Touch controller
// OpenXR action set, suggested bindings, sync + reads;
// M19.30: the live leg as a reusable XrTouchSession so
// the Filament frame leg (sustained --vr) syncs/reads
// Touch in its own session instead of a second one.
//
// The M3 pure input seam (xr_input.h) has existed since the
// early milestones, but nothing ever called the real OpenXR
// action APIs. This leg closes that gap in the established
// probe shape: a pure action plan (one action set, nine
// actions covering ControllerState, suggested bindings for
// /interaction_profiles/oculus/touch_controller) that is
// re-validated before use, then a live leg riding the
// M19.13 frame cycle — session hooks create the action set,
// actions, bindings and attach them before the READY wait
// (attach must precede xrBeginSession), aim action spaces
// and a LOCAL/VIEW reference space are created alongside,
// and the frame observer xrSyncActions + reads every action
// per hand + xrLocateSpace on the aim space inside each
// begun frame, converting the reads into xr_input
// ControllerState and feeding an InputSession. Teardown
// destroys reference space, aim spaces, actions (reverse
// order) and the action set on every path; a partial setup
// failure rolls back by name and the frame leg continues
// empty rather than faking input.
//
// Binding paths verified against the Oculus Touch profile
// table (Unity OpenXR plugin docs, cross-checked Dec 21,
// 2026): aim/pose, thumbstick, thumbstick/click,
// trigger/value, squeeze/value, a/click + b/click (right
// only), x/click + y/click (left only). The profile has NO
// trigger/click component, so kButtonTrigger is derived in
// the pure conversion from the analog trigger value at
// kTouchTriggerClickThreshold — named, not invented as a
// binding. Enum values and struct layouts verified against
// the pinned OpenXR SDK 1.1.65 headers.
//
// Pure half (plan builder/validator, read conversion,
// summary) needs no OpenXR headers so the harness pins it.
// The live half needs LINKPOINT_OCULUS_HAVE_OPENXR; without
// the SDK, or with no runtime answering, it returns
// not-attempted with the reason named.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until
// a Rift runtime with Touch controllers answers.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_frame_probe.h"
#include "linkpoint_oculus/xr_input.h"
#include "linkpoint_oculus/xr_locate_views_probe.h"
#include "linkpoint_oculus/xr_probe.h"

namespace lpoculus {

// OpenXR enum values, spelled as plain numbers (verified
// against the pinned 1.1.65 headers, M19.29).
constexpr int32_t kXrTypeActionStateBoolean = 23;
constexpr int32_t kXrTypeActionStateFloat = 24;
constexpr int32_t kXrTypeActionStateVector2f = 25;
constexpr int32_t kXrTypeActionStatePose = 27;
constexpr int32_t kXrTypeActionSetCreateInfo = 28;
constexpr int32_t kXrTypeActionCreateInfo = 29;
constexpr int32_t kXrTypeActionSpaceCreateInfo = 38;
constexpr int32_t kXrTypeSpaceLocation = 42;
constexpr int32_t kXrTypeInteractionProfileSuggestedBinding = 51;
constexpr int32_t kXrTypeActionStateGetInfo = 58;
constexpr int32_t kXrTypeSessionActionSetsAttachInfo = 60;
constexpr int32_t kXrTypeActionsSyncInfo = 61;

// XrActionType values.
constexpr int32_t kActionTypeBooleanInput = 1;
constexpr int32_t kActionTypeFloatInput = 2;
constexpr int32_t kActionTypeVector2fInput = 3;
constexpr int32_t kActionTypePoseInput = 4;

// xrSyncActions success code when the session is not the
// focused one: states read inactive, not an error.
constexpr int32_t kXrSessionNotFocused = 8;

// Name limits (XR_MAX_*_SIZE, including the NUL).
constexpr size_t kMaxActionSetNameSize = 64;
constexpr size_t kMaxActionNameSize = 64;
constexpr size_t kMaxLocalizedNameSize = 128;

// The one interaction profile this leg suggests bindings
// for, and the two subaction paths.
constexpr const char* kTouchInteractionProfile =
    "/interaction_profiles/oculus/touch_controller";
constexpr const char* kLeftHandPath = "/user/hand/left";
constexpr const char* kRightHandPath = "/user/hand/right";

// Hand masks for action definitions.
constexpr uint32_t kHandMaskLeft = 1u << 0;
constexpr uint32_t kHandMaskRight = 1u << 1;
constexpr uint32_t kHandMaskBoth = kHandMaskLeft | kHandMaskRight;

// The Touch profile has no trigger/click; kButtonTrigger
// is derived at this analog threshold in conversion.
constexpr double kTouchTriggerClickThreshold = 0.75;

// Bounded frame count for the probe leg, matching the
// M19.19/M19.25 sustained probe legs.
constexpr uint32_t kXrTouchActionsProbeFrames = 30;

// Mirrors, spelled locally; size asserts pin the 64-bit ABI
// (all sizes verified against the pinned 1.1.65 headers).
struct ActionSetCreateInfoMirror {
    int32_t type = kXrTypeActionSetCreateInfo;
    const void* next = nullptr;
    char action_set_name[64] = {};
    char localized_action_set_name[128] = {};
    uint32_t priority = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionSetCreateInfoMirror) == 216,
              "XrActionSetCreateInfo ABI is 216 bytes");

struct ActionCreateInfoMirror {
    int32_t type = kXrTypeActionCreateInfo;
    const void* next = nullptr;
    char action_name[64] = {};
    int32_t action_type = 0;
    uint32_t count_subaction_paths = 0;
    const uint64_t* subaction_paths = nullptr;  // XrPath array
    char localized_action_name[128] = {};
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionCreateInfoMirror) == 224,
              "XrActionCreateInfo ABI is 224 bytes");

struct ActionSuggestedBindingMirror {
    void* action = nullptr;  // XrAction
    uint64_t binding = 0;    // XrPath
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionSuggestedBindingMirror) == 16,
              "XrActionSuggestedBinding ABI is 16 bytes");

struct InteractionProfileSuggestedBindingMirror {
    int32_t type = kXrTypeInteractionProfileSuggestedBinding;
    const void* next = nullptr;
    uint64_t interaction_profile = 0;  // XrPath
    uint32_t count_suggested_bindings = 0;
    const ActionSuggestedBindingMirror* suggested_bindings =
        nullptr;
};
static_assert(
    sizeof(void*) != 8 ||
        sizeof(InteractionProfileSuggestedBindingMirror) == 40,
    "XrInteractionProfileSuggestedBinding ABI is 40 bytes");

struct SessionActionSetsAttachInfoMirror {
    int32_t type = kXrTypeSessionActionSetsAttachInfo;
    const void* next = nullptr;
    uint32_t count_action_sets = 0;
    const void* const* action_sets = nullptr;  // XrActionSet array
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SessionActionSetsAttachInfoMirror) == 32,
              "XrSessionActionSetsAttachInfo ABI is 32 bytes");

struct ActionSpaceCreateInfoMirror {
    int32_t type = kXrTypeActionSpaceCreateInfo;
    const void* next = nullptr;
    void* action = nullptr;         // XrAction
    uint64_t subaction_path = 0;    // XrPath
    PoseMirror pose_in_action_space;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionSpaceCreateInfoMirror) == 64,
              "XrActionSpaceCreateInfo ABI is 64 bytes");

struct ActiveActionSetMirror {
    void* action_set = nullptr;   // XrActionSet
    uint64_t subaction_path = 0;  // XrPath, 0 = all
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActiveActionSetMirror) == 16,
              "XrActiveActionSet ABI is 16 bytes");

struct ActionsSyncInfoMirror {
    int32_t type = kXrTypeActionsSyncInfo;
    const void* next = nullptr;
    uint32_t count_active_action_sets = 0;
    const ActiveActionSetMirror* active_action_sets = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionsSyncInfoMirror) == 32,
              "XrActionsSyncInfo ABI is 32 bytes");

struct ActionStateGetInfoMirror {
    int32_t type = kXrTypeActionStateGetInfo;
    const void* next = nullptr;
    void* action = nullptr;      // XrAction
    uint64_t subaction_path = 0;  // XrPath
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionStateGetInfoMirror) == 32,
              "XrActionStateGetInfo ABI is 32 bytes");

struct ActionStateBooleanMirror {
    int32_t type = kXrTypeActionStateBoolean;
    void* next = nullptr;
    uint32_t current_state = 0;
    uint32_t changed_since_last_sync = 0;
    int64_t last_change_time = 0;
    uint32_t is_active = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionStateBooleanMirror) == 40,
              "XrActionStateBoolean ABI is 40 bytes");

struct ActionStateFloatMirror {
    int32_t type = kXrTypeActionStateFloat;
    void* next = nullptr;
    float current_state = 0.0f;
    uint32_t changed_since_last_sync = 0;
    int64_t last_change_time = 0;
    uint32_t is_active = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionStateFloatMirror) == 40,
              "XrActionStateFloat ABI is 40 bytes");

struct ActionStateVector2fMirror {
    int32_t type = kXrTypeActionStateVector2f;
    void* next = nullptr;
    float current_x = 0.0f;
    float current_y = 0.0f;
    uint32_t changed_since_last_sync = 0;
    int64_t last_change_time = 0;
    uint32_t is_active = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionStateVector2fMirror) == 48,
              "XrActionStateVector2f ABI is 48 bytes");

struct ActionStatePoseMirror {
    int32_t type = kXrTypeActionStatePose;
    void* next = nullptr;
    uint32_t is_active = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(ActionStatePoseMirror) == 24,
              "XrActionStatePose ABI is 24 bytes");

struct SpaceLocationMirror {
    int32_t type = kXrTypeSpaceLocation;
    void* next = nullptr;
    uint64_t location_flags = 0;
    PoseMirror pose;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SpaceLocationMirror) == 56,
              "XrSpaceLocation ABI is 56 bytes");

// One action in the plan: name, type, which hands it has
// subaction paths for, and the full suggested binding
// paths (one per hand in the mask).
struct TouchActionDef {
    std::string name;
    std::string localized_name;
    int32_t action_type = 0;
    uint32_t hand_mask = 0;
    std::vector<std::string> bindings;
};

// The pure plan the live leg will create. `blockers` is
// every reason the leg must not be attempted; empty =
// ready. build_touch_action_plan fills it from the fixed
// table and validates; a hand-built plan is re-validated
// by validate_touch_action_plan before any xr* call.
struct TouchActionPlan {
    std::string action_set_name;
    std::string localized_action_set_name;
    uint32_t priority = 0;
    std::string interaction_profile;
    std::vector<TouchActionDef> actions;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
    size_t binding_count() const {
        size_t n = 0;
        for (const TouchActionDef& a : actions)
            n += a.bindings.size();
        return n;
    }
};

TouchActionPlan build_touch_action_plan();

// Re-validates a (possibly hand-built) plan: name lengths,
// unique action names, known action types, hand masks,
// one binding per hand in the mask, binding paths under
// the matching /user/hand/* path, component shape matching
// the action type (pose -> */pose, vector2 -> thumbstick,
// float -> */value, boolean -> */click), a/b right-only
// and x/y left-only, no duplicate binding paths. Returns
// every problem by name; empty = creatable.
std::vector<std::string> validate_touch_action_plan(
    const TouchActionPlan& plan);

// Reference-space choice for locating aim poses, same
// policy as M19.14: LOCAL preferred, VIEW named fallback,
// anything else blocks by name. Returns kNoReferenceSpace
// and fills blockers when neither is enumerated (or the
// enumeration was never reported).
int32_t choose_touch_reference_space(
    const std::vector<int32_t>& enumerated_spaces,
    bool spaces_reported, std::vector<std::string>* blockers);

// One hand's raw reads after a sync, exactly as the xr*
// calls returned them (OpenXR axes: x right, y up, z back;
// aim forward -z). `*_active` is the action state's
// isActive; an inactive component converts to zeros /
// invalid pose, never to a guessed value.
struct TouchRawHand {
    bool pose_active = false;
    uint64_t location_flags = 0;
    float position[3] = {0.0f, 0.0f, 0.0f};
    float orientation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    bool thumbstick_active = false;
    float thumbstick_x = 0.0f;
    float thumbstick_y = 0.0f;
    bool trigger_active = false;
    float trigger = 0.0f;
    bool squeeze_active = false;
    float squeeze = 0.0f;
    bool thumbstick_click_active = false;
    bool thumbstick_click = false;
    // A/B on the right hand, X/Y on the left; the wrong
    // hand's pair must stay inactive/false.
    bool primary_active = false;    // A (right) / X (left)
    bool primary_click = false;
    bool secondary_active = false;  // B (right) / Y (left)
    bool secondary_click = false;
};

// Converts raw reads into xr_input ControllerState (SL
// z-up, identity forward +X: position (x,y,z) ->
// (-z,-x,y), orientation conjugated through the same
// basis change; see the .cpp). Button bits are assembled
// per hand; kButtonTrigger is derived from the analog
// trigger at kTouchTriggerClickThreshold. Refuses (false,
// problems named, *out untouched) non-finite values,
// out-of-range axes/analogs beyond a small epsilon, a
// non-normalized orientation on a valid pose, or tracked
// flags without valid flags.
bool convert_touch_hand(int hand, const TouchRawHand& raw,
                        ControllerState* out,
                        std::vector<std::string>* problems);

// Outcome of one Touch action probe. `attempted` means
// live setup began inside the frame leg; blocked plans,
// no runtime, and a frame leg that never reached setup
// are not attempts (each named in blockers/reason).
struct XrTouchActionsProbe {
    bool attempted = false;
    bool action_set_created = false;
    uint32_t actions_created = 0;
    uint32_t bindings_suggested = 0;
    bool bindings_accepted = false;
    bool attached = false;
    uint32_t aim_spaces_created = 0;
    int32_t reference_space_type = kNoReferenceSpace;
    bool reference_space_created = false;
    uint32_t frames_synced = 0;
    uint32_t frames_not_focused = 0;
    uint32_t frames_converted = 0;
    // M19.30: converted frames whose finished locomotion
    // intent was non-zero (move, snap turn, or teleport
    // fired; teleport merely armed does not count). The
    // standalone leg only records it; the Filament frame
    // leg applies it to the camera (M19.31).
    uint32_t frames_with_locomotion_intent = 0;
    uint64_t input_frames_finished = 0;
    bool any_hand_active = false;
    bool torn_down = false;
    // XrResult from the call that stopped the leg.
    bool xr_result_reported = false;
    int32_t xr_result = 0;
    XrFrameProbe frame_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// M19.30: the live Touch leg as a reusable component,
// so a host leg that already owns an OpenXR session (the
// Filament frame leg, sustained --vr) attaches Touch in
// THAT session instead of spinning up a second one.
//   * setup(live): from the host's session-setup hook,
//     both swapchains alive, before the READY wait —
//     create the action set/actions, suggest bindings,
//     xrAttachSessionActionSets, aim action spaces and
//     the LOCAL/VIEW reference space. A partial failure
//     rolls back by name (state() names it) and sync
//     stays a no-op; the host leg continues without
//     input rather than faking it.
//   * sync_frame(live): inside each begun frame —
//     xrSyncActions, per-hand reads + aim xrLocateSpace
//     at the predicted display time, convert, feed the
//     InputSession. Returns true only when this frame
//     converted and finished, so the host can read
//     input().locomotion() as this frame's intent and
//     never recount a stale finished frame.
//   * teardown(): from the host's teardown hook, on
//     every path — reference space, aim spaces, actions
//     (reverse), action set, before the session dies.
//     Idempotent; a no-op when setup never ran or
//     already rolled back.
// Handles hide behind a pimpl so this header stays
// SDK-free. Without the OpenXR SDK at build time every
// method is a named no-op: setup records the
// not-attempted reason, sync returns false, teardown
// does nothing — never faked controller state.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL.
class XrTouchSession {
public:
    XrTouchSession();
    ~XrTouchSession();
    XrTouchSession(const XrTouchSession&) = delete;
    XrTouchSession& operator=(const XrTouchSession&) =
        delete;

    void setup(const XrSwapchainLiveHandles& live);
    bool sync_frame(const XrFrameLiveHandles& live);
    void teardown();

    const XrTouchActionsProbe& state() const {
        return state_;
    }
    const InputSession& input() const { return input_; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    XrTouchActionsProbe state_;
    InputSession input_;
};

// Runs the whole leg standalone (probe startup): the
// M19.13 frame cycle sustained for max_frames, with an
// XrTouchSession wired into the session hooks / frame
// observer exactly as a host leg would wire it. Zero
// layers submitted (the frame leg's empty
// end frame); this leg proves input, not rendering.
// `path` overrides the Vulkan loader name (harness honesty
// check). Without the OpenXR SDK at build time, or with
// no runtime answering, this is named not-attempted —
// never faked controller state.
XrTouchActionsProbe probe_xr_touch_actions(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "",
    uint32_t max_frames = kXrTouchActionsProbeFrames);

// One human line for the mirror status area / console,
// e.g. "OpenXR Touch actions (probe): action set
// 'linkpoint_touch' attached, 9 actions, 14 bindings for
// oculus/touch_controller, synced 30 frame(s), converted
// 30, torn down", "OpenXR Touch actions not attempted:
// <first blocker> (+N more)", or "OpenXR Touch actions
// failed: <reason> (result N)".
std::string xr_touch_actions_summary(
    const XrTouchActionsProbe& probe);

}  // namespace lpoculus
