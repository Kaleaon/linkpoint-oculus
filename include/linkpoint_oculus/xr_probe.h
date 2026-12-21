// xr_probe.h — native OpenXR runtime probe for linkpoint-oculus.
//
// Mirrors the base XR seam's probe contract (LpXrProbeResult in
// linkpoint_base.h): a probe returns a kind, never crashes, and never
// invents a native result code. has_xr_result is 0 unless a real
// OpenXR call produced the code.
//
// M19.3: a present probe also reports the stereo capabilities M2
// session creation will need — the view configurations offered,
// whether primary-stereo is among them, that configuration's
// per-view recommended/max image rects, its environment blend
// modes, and whether XR_KHR_vulkan_enable is offered. Reporting
// only: the probe enables no extension and creates no session, so
// nothing here proves a session can start (that still needs the
// graphics-requirements call and a real runtime —
// UNVERIFIED-ON-HEADSET).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

enum class ProbeKind : int32_t {
    kPresent = 0,        // LP_XR_PROBE_PRESENT
    kAbsent = 1,         // LP_XR_PROBE_ABSENT
    kLoaderMissing = 2,  // LP_XR_PROBE_LOADER_MISSING
    kError = 3,          // LP_XR_PROBE_ERROR
};

// OpenXR enum values, spelled as plain numbers so the pure
// selection helpers below (and the harness) need no SDK headers.
// Verified against the pinned 1.1.65 headers (M19.2/M19.3).
constexpr int32_t kViewConfigPrimaryMono = 1;    // XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO
constexpr int32_t kViewConfigPrimaryStereo = 2;  // XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO
constexpr int32_t kBlendModeOpaque = 1;          // XR_ENVIRONMENT_BLEND_MODE_OPAQUE
constexpr int32_t kBlendModeAdditive = 2;        // XR_ENVIRONMENT_BLEND_MODE_ADDITIVE
constexpr int32_t kBlendModeAlphaBlend = 3;      // XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND
constexpr int32_t kNoViewConfig = 0;  // no usable configuration selected
constexpr int32_t kNoBlendMode = 0;   // no usable blend mode selected

// One view of the selected configuration, as the runtime reported
// it (XrViewConfigurationView). Zeroes mean "not reported", never
// a guessed size.
struct ProbeViewInfo {
    uint32_t recommended_width = 0;
    uint32_t recommended_height = 0;
    uint32_t max_width = 0;
    uint32_t max_height = 0;
    uint32_t recommended_sample_count = 0;
    uint32_t max_sample_count = 0;
};

struct ProbeResult {
    ProbeKind kind = ProbeKind::kAbsent;
    std::string runtime_name;  // set only for kPresent
    std::string system_name;   // headset/system name, only for kPresent
    std::string reason;        // human text for absent / missing / error
    bool has_xr_result = false;
    int32_t xr_result = 0;
    // M19.3 stereo capabilities; populated only for kPresent when
    // the runtime answered the enumerations. Empty/zero/false is
    // "not reported", not a claim about the hardware.
    std::vector<int32_t> view_configuration_types;
    int32_t selected_view_configuration = kNoViewConfig;
    std::vector<ProbeViewInfo> views;  // views of the selected config
    std::vector<int32_t> blend_modes;  // for the selected config
    int32_t selected_blend_mode = kNoBlendMode;
    bool vulkan_enable_supported = false;  // XR_KHR_vulkan_enable offered
    // Why capability enumeration stopped short, when it did; empty
    // when every enumeration answered (or none was attempted).
    std::string capability_reason;
};

// The viewer is stereo or it is not VR: select primary-stereo when
// offered, otherwise select nothing — a mono-only runtime is
// reported as such, never silently accepted as a stereo session.
int32_t choose_view_configuration(const int32_t* offered, size_t count);
// Opaque is the only blend a Rift-class viewer composites with;
// additive/alpha are passthrough modes. Select opaque when
// offered, otherwise nothing.
int32_t choose_blend_mode(const int32_t* offered, size_t count);

// True only when a present probe selected primary-stereo with at
// least two reported views — the minimum M2 can build a session
// on. Capability data alone never upgrades an absent/error probe.
bool probe_supports_stereo(const ProbeResult& probe);

// One human line for the mirror status area, e.g. "stereo, 2
// views, recommended 2064x2208 per eye, opaque blend,
// XR_KHR_vulkan_enable available". Says plainly when stereo or
// the Vulkan extension was not reported.
std::string probe_capability_summary(const ProbeResult& probe);

// Probes for an OpenXR runtime and a head-mounted display system.
// With LINKPOINT_OCULUS_HAVE_OPENXR (a real OpenXR SDK at build
// time) this creates an instance, asks for the HMD system, reads
// its name, and enumerates the M19.3 stereo capabilities above.
// Without the SDK it returns the honest shipped-stub answer:
// kAbsent, "No XR runtime found on this device", no code —
// exactly lp_xr_probe_no_runtime's behaviour.
ProbeResult probe_openxr_runtime();

}  // namespace lpoculus
