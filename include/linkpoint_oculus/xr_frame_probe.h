// xr_frame_probe.h — M19.13: one bounded frame cycle;
// M19.19: the same cycle as a bounded multi-frame loop;
// M19.28: sustained VR run options (--vr / --vr-frames N)
// so a first hardware test lasts long enough to see.
//
// M19.12 created one swapchain per eye inside the session and
// destroyed them without ever beginning the session. This leg
// runs inside those swapchains (swapchain-observer hook): poll
// session-state events (bounded — a startup probe must never
// hang waiting for a wearer), xrBeginSession on READY with the
// primary-stereo configuration, then exactly one frame cycle:
// xrWaitFrame, xrBeginFrame, and — only when the runtime says
// shouldRender — xrAcquireSwapchainImage +
// xrWaitSwapchainImage (finite timeout) +
// xrReleaseSwapchainImage per eye, then xrEndFrame — with zero
// layers unless a frame-end layer provider (M19.18) hands over
// layers whose images were actually written and released.
// Finally xrRequestExitSession, a bounded
// wait for STOPPING, and xrEndSession when it arrives; if it
// does not, that is named and session destruction proceeds —
// never an unbounded wait, never a faked frame.
//
// Pure half (mirrors, inputs builder, state-action decision,
// summary) needs no OpenXR/Vulkan headers so the harness pins
// it. The live half needs LINKPOINT_OCULUS_HAVE_OPENXR; without
// the SDK it returns not-attempted with the reason named.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL until a
// Rift runtime answers.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_swapchain_probe.h"

namespace lpoculus {

// OpenXR enum values, spelled as plain numbers (verified
// against the pinned 1.1.65 headers, M19.13).
constexpr int32_t kXrTypeSessionBeginInfo = 10;
constexpr int32_t kXrTypeFrameEndInfo = 12;
constexpr int32_t kXrTypeEventDataBuffer = 16;
constexpr int32_t kXrTypeEventDataSessionStateChanged = 18;
constexpr int32_t kXrTypeFrameWaitInfo = 33;
constexpr int32_t kXrTypeFrameState = 44;
constexpr int32_t kXrTypeFrameBeginInfo = 46;
constexpr int32_t kXrTypeSwapchainImageAcquireInfo = 55;
constexpr int32_t kXrTypeSwapchainImageWaitInfo = 56;
constexpr int32_t kXrTypeSwapchainImageReleaseInfo = 57;

// XrSessionState values.
constexpr int32_t kXrSessionStateUnknown = 0;
constexpr int32_t kXrSessionStateIdle = 1;
constexpr int32_t kXrSessionStateReady = 2;
constexpr int32_t kXrSessionStateSynchronized = 3;
constexpr int32_t kXrSessionStateVisible = 4;
constexpr int32_t kXrSessionStateFocused = 5;
constexpr int32_t kXrSessionStateStopping = 6;
constexpr int32_t kXrSessionStateLossPending = 7;
constexpr int32_t kXrSessionStateExiting = 8;

// Bounded waits: the event poll runs at most this many times
// with this sleep between polls (500 ms total per phase), and
// xrWaitSwapchainImage gets a finite 1 s timeout — never
// XR_INFINITE_DURATION in a startup probe. M19.28: a
// sustained run's READY wait gets the longer bound below
// (30 s to don the headset); the STOPPING wait and every
// probe run keep the short bound.
constexpr uint32_t kFrameProbeMaxEventPolls = 50;
constexpr uint32_t kSustainedReadyMaxEventPolls = 3000;
constexpr uint32_t kFrameProbeEventPollSleepMs = 10;
constexpr int64_t kFrameProbeImageWaitTimeoutNs = 1000000000;

// M19.19: a startup probe loop is bounded by frame count,
// never by wall-clock hope. 90 frames is about a second at
// Rift refresh rates — long enough to prove the cycle
// sustains (swapchain image rotation, repeated acquire/
// release, state churn), short enough to stay a probe. This
// stays the probe bound: a target past it is a sustained
// run (M19.28) and earns the longer READY wait above.
constexpr uint32_t kFrameProbeMaxFrames = 90;

// M19.28 sustained VR run: --vr sustains the Filament frame
// leg for about a minute at 90 Hz; --vr-frames N picks the
// count explicitly, capped at ten minutes at 90 Hz. The
// no-argument startup probe sustains kVrRunProbeFrames
// (pinned equal to kXrLayerSubmitProbeFrames by the
// harness) and is not a sustained run.
constexpr uint32_t kVrRunProbeFrames = 30;
constexpr uint32_t kSustainedVrDefaultFrames = 5400;
constexpr uint32_t kSustainedVrMaxFrames = 54000;
// M19.59: --vr-seconds N names a sustained run by duration
// instead of frame arithmetic, converted at the Rift's
// 90 Hz (a Rift S at 80 Hz runs proportionally longer in
// wall time — the frame count, named in the summary, is
// what is actually bounded). The cap is the frame cap:
// 600 s x 90 = kSustainedVrMaxFrames.
constexpr uint32_t kSustainedVrFramesPerSecond = 90;
constexpr uint32_t kSustainedVrMaxSeconds = 600;
// M19.60: --vr-minutes N is the same duration naming at
// minute granularity (1..10 min; 10 x 60 x 90 = frame cap).
constexpr uint32_t kSustainedVrMaxMinutes = 10;

// Pure guard for a loop target: 1..kSustainedVrMaxFrames.
// Returns every problem by name; empty = the loop may run.
std::vector<std::string> validate_frame_loop_target(
    uint32_t max_frames);

// READY-wait poll bound for a loop target: sustained
// targets (past the probe bound) wait up to
// kSustainedReadyMaxEventPolls so the wearer can don the
// headset; probe targets keep kFrameProbeMaxEventPolls.
uint32_t frame_ready_max_event_polls(uint32_t max_frames);

// Parsed startup run options (M19.28). `sustained` means an
// explicit --vr / --vr-frames was given: startup skips the
// intermediate probe legs and runs only the Filament frame
// leg for `frames`. `help` (M19.55) means --help / -h was
// given with no parse error: startup prints usage and exits
// before diagnostics, probing, or DLL loading, even when a
// sustained flag is also present. `version` (M19.56) is the
// same shape for --version / -V; help wins when both are
// given. `probe` (M19.58) means --probe was given explicitly:
// the same 30-frame probe run as no arguments, named as
// chosen rather than defaulted; it cannot combine with a
// sustained flag. `vr_seconds` (M19.59) is the explicit
// --vr-seconds count when that flag chose the frame count,
// else 0, so the summary can name the conversion.
// `vr_minutes` (M19.60) is the same for --vr-minutes.
// `vr` / `vr_frames` (M19.62) record which of those flags
// chose a sustained run, so the summary names its source
// like the duration forms do. On any
// parse error `error` names it and the options fall back to
// the probe run (not sustained, not help, not version, not
// explicit probe, vr/vr_frames/vr_seconds/vr_minutes 0,
// kVrRunProbeFrames) — a typo
// never silently long-runs.
struct VrRunOptions {
    bool sustained = false;
    bool help = false;
    bool version = false;
    bool probe = false;
    bool vr = false;
    uint32_t vr_frames = 0;
    // M19.80: fractional durations (0.5 minutes) are
    // recorded as typed, so these are not integers.
    double vr_seconds = 0;
    double vr_minutes = 0;
    uint32_t frames = kVrRunProbeFrames;
    std::string error;
};

// Pure parser over argv-style arguments (program name
// excluded): no args = probe run; --probe = the same probe
// run, explicitly chosen (M19.58; combining it with --vr /
// --vr-frames is a named conflict, help/version still win
// over it); --vr = sustained at
// kSustainedVrDefaultFrames; --vr-frames N (or the equals
// form --vr-frames=N, M19.57 — the same flag, duplicates
// counted across both forms) = sustained at N
// (1..kSustainedVrMaxFrames, even at or below the probe
// bound — explicit means sustained); --vr-seconds N (or
// --vr-seconds=N, M19.59) = sustained at N x
// kSustainedVrFramesPerSecond frames (1..600 s; combining
// it with --vr-frames is a named conflict — two explicit
// counts — while --vr may combine and the explicit count
// wins); --vr-minutes N (or --vr-minutes=N, M19.60) =
// sustained at N x 60 x kSustainedVrFramesPerSecond frames
// (1..10 min; combining it with --vr-frames or
// --vr-seconds is a named conflict, --vr may combine);
// a bare -- ends option parsing (M19.61): every argument
// after it is ignored, never parsed as an option, so
// "-- --vr" is a probe run and "--" alone is the same as
// no arguments; options before it keep their effect and
// errors/help/version before it keep their precedence;
// --help / -h = usage
// only; --version / -V = version only; the short flags
// combine into one cluster ("-hV" is "-h -V", M19.64 —
// any other letter makes the whole argument unknown,
// never partially honoured, and a repeated letter is the
// same named duplicate as the long form). --vr and --vr-frames
// may combine (the explicit count wins); help and version
// may combine with either and with each other (help wins
// over version, both win over a run — no run starts). A
// repeated flag, an unknown argument, a
// missing/non-numeric/zero/over-cap value is a named error
// with probe fallback. An unknown argument close to a
// known long flag names it ("did you mean '--vr'?",
// M19.63) — the suggestion never runs the flag it names,
// the probe fallback still applies. An equals value on a
// flag that takes none ("--vr=true", M19.65) is a named
// takes-no-value error, never honoured and never answered
// with a suggestion of the flag already spelled right.
// Flags are case-sensitive (M19.66): a case-mangled known
// flag ("--VR", "--Help", "--Vr-Frames=60", "-H", "-v")
// stays unknown with probe fallback, and the suggestion
// names the exact known spelling. A long flag may be
// abbreviated to an unambiguous prefix (M19.67):
// "--vr-f=60" is "--vr-frames=60" and "--hel" is
// "--help" (an exact flag always wins, so "--vr" is
// itself); an ambiguous prefix ("--vr-", "--v") is a
// named error listing the candidates, with probe
// fallback, never a guess. Expansion precedes dispatch,
// so duplicates/conflicts/precedence see the full flag.
// A value flag followed by another option
// ("--vr-frames --help", M19.68) is a named missing
// value with probe fallback — the option after it is
// not honoured, and it is not reported as a bad count;
// a negative number keeps its not-a-count error. A
// bare word, number, filename, "-", or empty argument
// (M19.69) is a positional, and none are accepted: it
// is named as unexpected with probe fallback (a bare
// flag name such as "vr" suggests '--vr', never runs
// it); after "--" it stays ignored. The Windows slash
// form of a known flag (M19.72) is the same flag:
// "/vr", "/vr-frames=60", "/?" for help, "/h", "/V",
// "/hV" — conversion precedes abbreviation and
// dispatch, so duplicates/conflicts/precedence see the
// full spelling; "/VR" converts to "--VR" and stays
// unknown with its suggestion, and a slash word that
// is no flag ("/tmp") keeps its positional error. The
// colon form of a value flag (M19.73) is the same flag
// as the equals form: "--vr-frames:60" and
// "/vr-frames:60" are "--vr-frames=60", conversion
// precedes abbreviation and dispatch (so "--vr:true"
// is the takes-no-value error and "--VR:60" stays
// unknown with its suggestion), and a bare colon word
// ("12:30") keeps its positional error. The
// single-dash form of a long flag (M19.74) is the same
// flag: "-vr", "-help", "-vr-frames=60",
// "-vr-frames:60" — conversion precedes abbreviation
// and dispatch (so "-vr:true" is the takes-no-value
// error and "-VR" stays unknown with its suggestion),
// the short forms ("-h", "-V", "-hV") are unchanged,
// and a single-dash word that is no flag ("-bogus")
// keeps its unknown error.
VrRunOptions parse_vr_run_args(
    const std::vector<std::string>& args);

// Splits a Windows wWinMain command line into ASCII
// arguments for parse_vr_run_args (M19.70 — moved out of
// the Windows-only entry point so the quoting rules are
// harness-pinned on every platform, not only exercised
// on a real Windows box): whitespace (space/tab)
// separates, double quotes group (an empty pair is an
// empty argument, which the parser then names), an
// unterminated quote groups to the end, and any
// control or non-ASCII character becomes '?' so it
// parses as an unknown argument and is named, never
// silently dropped. Backslash runs follow the Windows
// CommandLineToArgvW rules (M19.71): 2n backslashes
// before a quote are n literal backslashes and the
// quote still groups, 2n+1 are n literal backslashes
// and a literal quote; backslashes before anything
// else stay literal, all of them.
std::vector<std::string> split_vr_run_command_line(
    const std::wstring& command_line);

// One human line naming the chosen mode, e.g. "VR run:
// sustained, 5400 frames (--vr)", "VR run: sustained, 60
// frames (--vr-frames 60)", "VR run: probe, 30 frames
// (no --vr)", "VR run: probe, 30 frames (--probe)",
// "VR run: help requested (no probe or VR
// run)", "VR run: version requested (no probe or VR
// run)", "VR run: sustained, 5400 frames (--vr-seconds 60
// at 90 Hz)", "VR run: sustained, 5400 frames
// (--vr-minutes 1 at 90 Hz)", or "VR run: probe, 30 frames
// (argument error:
// <error>)".
std::string vr_run_options_summary(const VrRunOptions& options);

// Pure usage text for --help / -h (M19.55): every accepted
// argument, the frame bounds, and the error fallback, so
// the first Windows run can check invocation without
// starting diagnostics, probes, or a VR session.
std::string vr_run_usage_text();

// The one app version string (M19.56), matching the CMake
// project VERSION; diagnostics reporting and --version both
// read it so a hardware-run report names the same build.
inline constexpr const char* kLinkpointOculusVersion =
    "0.1.0";

// Pure version text for --version / -V (M19.56): one line,
// "linkpoint-oculus <version>", so the first Windows run
// can name its build without starting diagnostics, probes,
// or a VR session.
std::string vr_run_version_text();

// Mirrors, spelled locally; size asserts pin the 64-bit ABI
// (all sizes verified against the pinned 1.1.65 headers).
struct SessionBeginInfoMirror {
    int32_t type = kXrTypeSessionBeginInfo;
    const void* next = nullptr;
    int32_t primary_view_configuration_type =
        kViewConfigPrimaryStereo;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SessionBeginInfoMirror) == 24,
              "XrSessionBeginInfo ABI is 24 bytes on 64-bit");

struct FrameWaitInfoMirror {
    int32_t type = kXrTypeFrameWaitInfo;
    const void* next = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(FrameWaitInfoMirror) == 16,
              "XrFrameWaitInfo ABI is 16 bytes on 64-bit");

struct FrameStateMirror {
    int32_t type = kXrTypeFrameState;
    void* next = nullptr;
    int64_t predicted_display_time = 0;
    int64_t predicted_display_period = 0;
    uint32_t should_render = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(FrameStateMirror) == 40,
              "XrFrameState ABI is 40 bytes on 64-bit");

struct FrameBeginInfoMirror {
    int32_t type = kXrTypeFrameBeginInfo;
    const void* next = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(FrameBeginInfoMirror) == 16,
              "XrFrameBeginInfo ABI is 16 bytes on 64-bit");

// layers stays null with layer_count 0: the empty frame. A
// frame-end layer provider (M19.18) may set layer_count and
// point layers at an array of layer-struct pointers that stay
// alive until xrEndFrame returns.
struct FrameEndInfoMirror {
    int32_t type = kXrTypeFrameEndInfo;
    const void* next = nullptr;
    int64_t display_time = 0;
    int32_t environment_blend_mode = kBlendModeOpaque;
    uint32_t layer_count = 0;
    const void* layers = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(FrameEndInfoMirror) == 40,
              "XrFrameEndInfo ABI is 40 bytes on 64-bit");

struct SwapchainImageAcquireInfoMirror {
    int32_t type = kXrTypeSwapchainImageAcquireInfo;
    const void* next = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SwapchainImageAcquireInfoMirror) == 16,
              "XrSwapchainImageAcquireInfo ABI is 16 bytes");

struct SwapchainImageWaitInfoMirror {
    int32_t type = kXrTypeSwapchainImageWaitInfo;
    const void* next = nullptr;
    int64_t timeout = kFrameProbeImageWaitTimeoutNs;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SwapchainImageWaitInfoMirror) == 24,
              "XrSwapchainImageWaitInfo ABI is 24 bytes on 64-bit");

struct SwapchainImageReleaseInfoMirror {
    int32_t type = kXrTypeSwapchainImageReleaseInfo;
    const void* next = nullptr;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(SwapchainImageReleaseInfoMirror) == 16,
              "XrSwapchainImageReleaseInfo ABI is 16 bytes");

// XrEventDataSessionStateChanged as it lands in the event
// buffer (type, next, session, state, time).
struct EventDataSessionStateChangedMirror {
    int32_t type = kXrTypeEventDataSessionStateChanged;
    const void* next = nullptr;
    void* session = nullptr;  // XrSession
    int32_t state = kXrSessionStateUnknown;
    int64_t time = 0;
};
static_assert(sizeof(void*) != 8 ||
                  sizeof(EventDataSessionStateChangedMirror) == 40,
              "XrEventDataSessionStateChanged ABI is 40 bytes");

// "READY", "FOCUSED", ...; unknown values named with their
// number, never guessed.
std::string xr_session_state_name(int32_t state);

// What the probe does on observing a session state. Pure so
// the harness pins every transition the live leg can take.
enum class FrameProbeAction : int32_t {
    kWaitForReady = 0,   // not begun, not READY yet: keep polling
    kBeginSession = 1,   // READY and not begun
    kRunFrame = 2,       // begun (READY..FOCUSED): run the cycle
    kEndSession = 3,     // STOPPING: xrEndSession is now legal
    kGiveUp = 4,         // LOSS_PENDING/EXITING/unknown: stop
};
FrameProbeAction frame_probe_action_for_state(int32_t state,
                                              bool session_begun);

// The pure inputs the frame cycle will take. `blockers` is
// every reason the cycle must not be attempted; empty = ready.
struct XrFrameInputs {
    int32_t view_configuration_type = kNoViewConfig;
    int32_t blend_mode = kNoBlendMode;
    uint32_t swapchain_count = 0;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the inputs from the probe and what the swapchain leg
// actually created: primary-stereo selected, opaque blend
// selected, a live session, exactly two swapchains, and at
// least one enumerated image per eye. Anything less blocks by
// name — a frame is never attempted on guessed inputs.
XrFrameInputs build_xr_frame_inputs(
    const ProbeResult& probe, bool session_present,
    uint32_t swapchains_created,
    const std::vector<uint32_t>& images_per_eye);

// Outcome of one bounded frame-cycle probe. `attempted` means
// xrBeginSession was actually called; blocked inputs, no
// runtime, and READY never arriving are not attempts (each
// named in blockers/reason/swapchain_probe).
struct XrFrameProbe {
    bool attempted = false;
    bool session_begun = false;
    bool session_ended = false;
    int32_t last_session_state = kXrSessionStateUnknown;
    bool frame_waited = false;
    bool should_render_reported = false;
    bool should_render = false;
    int64_t predicted_display_time = 0;
    int64_t predicted_display_period = 0;
    bool frame_begun = false;
    uint32_t images_acquired = 0;
    uint32_t images_waited = 0;
    uint32_t images_released = 0;
    std::vector<uint32_t> acquired_image_indices;
    bool frame_ended = false;
    // M19.19 loop aggregates. frames_target is what was
    // asked for (1 = the original single cycle); the rest
    // count what actually happened across the loop, while
    // the booleans above describe the last frame attempted
    // and images_* accumulate over every frame.
    // acquired_image_indices holds the last frame's indices.
    uint32_t frames_target = 1;
    uint32_t frames_waited = 0;
    uint32_t frames_begun = 0;
    uint32_t frames_ended = 0;
    uint32_t frames_should_render = 0;
    // Why the loop stopped before its target (session state
    // left the running set, a frame call failed); empty when
    // the target was reached.
    std::string loop_stop_reason;
    // Layers actually passed to a successful xrEndFrame
    // (M19.18), totalled across the loop (M19.19). Zero on
    // every earlier leg and on any blocked or failed
    // submission — never counted on intent alone.
    uint32_t layers_submitted = 0;
    // XrResult from the call that stopped the leg, when one did.
    bool xr_result_reported = false;
    int32_t xr_result = 0;
    // The swapchain leg's own outcome (session/swapchains).
    XrSwapchainProbe swapchain_probe;
    std::vector<std::string> blockers;
    std::string reason;
};

// Live handles handed to the frame observer inside the begun
// frame (M19.14 locate-views leg), after xrBeginFrame and
// before acquire/xrEndFrame. The observer must destroy
// anything it creates before returning.
struct XrFrameLiveHandles {
    void* instance = nullptr;  // XrInstance
    void* session = nullptr;   // XrSession
    int64_t predicted_display_time = 0;
    int32_t view_configuration_type = kNoViewConfig;
    bool should_render = false;
    // Per-eye swapchains alive around the frame (M19.15
    // projection layer), with the extents they were created
    // with and their enumerated image counts.
    std::vector<void*> swapchains;  // XrSwapchain, eye order
    std::vector<SwapchainEyeInputs> eyes;
    std::vector<uint32_t> images_per_eye;
    // Vulkan handles + per-eye VkImage lists alive around the
    // frame (M19.16/M19.17 clear legs). The frame observer
    // runs before acquire (inputs only); the acquired-images
    // observer runs after acquire+wait, when the indexed
    // images are actually handed over and writable.
    void* vk_device = nullptr;  // VkDevice
    void* vk_queue = nullptr;   // VkQueue
    int32_t graphics_queue_family = kNoQueueFamily;
    // Filament shared-context handles (M19.20), forwarded
    // from the session leg.
    void* vk_instance = nullptr;         // VkInstance
    void* vk_physical_device = nullptr;  // VkPhysicalDevice
    uint32_t graphics_queue_count = 0;
    uint64_t usage_flags = 0;
    int64_t format = kNoFormat;
    std::vector<std::vector<void*>> images;  // VkImage, per eye
};
using XrFrameObserver =
    std::function<void(const XrFrameLiveHandles&)>;

// Live acquired images handed to an observer after BOTH eyes
// were acquired and waited, before either is released
// (M19.17 clear write) — the only window in which writing
// the swapchain images is valid. `acquired_indices` is in
// eye order, indexing XrFrameLiveHandles::images per eye.
// The observer must finish any GPU work it submits (fence
// wait) before returning: release follows immediately. It
// runs only on a shouldRender frame where every acquire and
// wait succeeded; a partial acquire never reaches it.
using XrAcquiredImagesObserver = std::function<void(
    const XrFrameLiveHandles&,
    const std::vector<uint32_t>& acquired_indices)>;

// Layers handed to xrEndFrame (M19.18). `layers` points at
// layer structs (XrCompositionLayerBaseHeader mirrors) that
// must stay alive until xrEndFrame returns; `cleanup` then
// runs on every path after the xrEndFrame attempt — success,
// failure, or a blocked (null-pointer) layer list — before
// session exit, so anything the layers name (e.g. a reference
// space kept alive for the submission) is destroyed exactly
// once and never before the runtime has consumed the frame.
struct XrFrameEndSubmission {
    std::vector<const void*> layers;
    std::function<void()> cleanup;
};

// Called after acquire/wait/write/release (or immediately
// when shouldRender is false), just before xrEndFrame, with
// this frame's acquired indices and how many of this frame's
// images were actually released (per-frame, not cumulative
// across a loop). Returning zero layers keeps the empty
// frame; cleanup still runs.
using XrFrameEndLayerProvider =
    std::function<XrFrameEndSubmission(
        const XrFrameLiveHandles&,
        const std::vector<uint32_t>& acquired_indices,
        uint32_t images_released)>;

// Pure guard for a provider's layer list: every pointer
// non-null. Returns every problem by name; empty = the list
// may go to xrEndFrame. A blocked list ends the frame with
// zero layers instead — xrEndFrame still runs, because an
// un-ended begun frame wedges the runtime.
std::vector<std::string> validate_frame_end_layers(
    const std::vector<const void*>& layers);

// Session-scope hooks around the whole frame leg (M19.25
// Filament Engine): `setup` runs with both swapchains
// alive and the frame inputs validated, before the READY
// wait — the first moment the VkInstance/VkPhysicalDevice/
// VkDevice and both eyes' images are all live at once;
// `teardown` runs on every path after setup (READY never
// arriving, frame failure, orderly exit alike), still
// inside the swapchain observer, so anything setup created
// on the shared VkDevice is destroyed before the
// swapchains, session, and device are. Neither runs when
// the frame inputs block. Empty = earlier behaviour
// unchanged.
struct XrFrameSessionHooks {
    XrSwapchainObserver setup;
    std::function<void()> teardown;
};

// Runs the whole leg: the M19.12 swapchain probe with an
// observer that, while both swapchains are alive, runs the
// bounded frame cycle `max_frames` times (M19.19; default 1
// is the original single cycle, cap kSustainedVrMaxFrames
// since M19.28 — an out-of-range target blocks by name
// before any session work). Events are drained between frames; the loop stops
// early, named, if the session leaves the running states or
// a frame call fails. `frame_observer`, when set, runs inside
// the begun frame before acquire/xrEndFrame (M19.14 locate
// views); `acquired_observer`, when set, runs after both eyes
// are acquired+waited and before release (M19.17 clear write);
// `frame_end_provider`, when set, supplies the layers for
// xrEndFrame after release (M19.18 layer submission).
// Any empty = earlier behaviour unchanged. `path` overrides
// the Vulkan loader name
// (harness honesty check). Without the OpenXR SDK at build
// time, or with no runtime answering, this is named
// not-attempted — never a faked frame.
XrFrameProbe probe_xr_frame_cycle(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path = "",
    const XrFrameObserver& frame_observer = XrFrameObserver{},
    const XrAcquiredImagesObserver& acquired_observer =
        XrAcquiredImagesObserver{},
    const XrFrameEndLayerProvider& frame_end_provider =
        XrFrameEndLayerProvider{},
    uint32_t max_frames = 1,
    const XrFrameSessionHooks& session_hooks =
        XrFrameSessionHooks{});

// One human line for the mirror status area / console, e.g.
// "OpenXR frame cycle completed (probe): session begun, frame
// waited (shouldRender true, period 12500000 ns), images
// acquired/waited/released 2/2/2, frame ended, session ended",
// "OpenXR frame cycle not attempted: <first blocker> (+N
// more)", or "OpenXR frame cycle failed: <reason> (result N)".
std::string xr_frame_summary(const XrFrameProbe& probe);

}  // namespace lpoculus
