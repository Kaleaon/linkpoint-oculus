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
// modes, and whether XR_KHR_vulkan_enable is offered.
//
// M19.4: when that extension is offered, the probe instance
// enables it (the spec requires the graphics-requirements call
// before any Vulkan session, and the call needs the extension
// enabled) and reports the runtime's Vulkan API version range
// via xrGetVulkanGraphicsRequirementsKHR.
//
// M19.5: with the extension enabled, the probe also asks which
// Vulkan instance/device extensions the runtime requires
// (xrGetVulkanInstanceExtensionsKHR /
// xrGetVulkanDeviceExtensionsKHR — the lists M2 must enable on
// the VkInstance/VkDevice it creates). Still no session, no
// Vulkan instance — nothing here proves a session can start
// until a real runtime answers (UNVERIFIED-ON-HEADSET).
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
    // M19.4 Vulkan graphics requirements, as XrVersion-packed
    // values (major<<48 | minor<<32 | patch) exactly as the
    // runtime reported them. Meaningful only when
    // vulkan_requirements_reported; zeroes are "not reported".
    bool vulkan_requirements_reported = false;
    uint64_t vulkan_min_api_version = 0;
    uint64_t vulkan_max_api_version = 0;
    // M19.5 required Vulkan extensions, parsed from the runtime's
    // space-separated lists. The *_reported flags distinguish
    // "runtime answered: none required" (reported, empty list)
    // from "not asked / call failed" (not reported) — M2 must
    // not treat the second as the first.
    bool vulkan_instance_extensions_reported = false;
    std::vector<std::string> vulkan_instance_extensions;
    bool vulkan_device_extensions_reported = false;
    std::vector<std::string> vulkan_device_extensions;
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

// XrVersion packing (XR_MAKE_VERSION), spelled out so the pure
// helpers need no SDK headers.
constexpr uint64_t pack_xr_version(uint32_t major, uint32_t minor,
                                   uint32_t patch) {
    return (static_cast<uint64_t>(major) << 48) |
           (static_cast<uint64_t>(minor) << 32) |
           static_cast<uint64_t>(patch);
}
// "1.3.0" for a packed XrVersion; patch is shown because the
// runtime reports it, never invented.
std::string format_xr_version(uint64_t packed);

// True only when the runtime reported a Vulkan API range that
// includes major.minor (patch ignored: a Vulkan instance asks
// for major.minor). Unreported requirements support nothing —
// session creation must not guess a version.
bool probe_vulkan_api_supported(const ProbeResult& probe,
                                uint32_t major, uint32_t minor);

// Parses a runtime extension list ("VK_KHR_a VK_EXT_b", the
// space-separated form xrGetVulkan*ExtensionsKHR returns) into
// names. Any run of whitespace separates; empty input yields an
// empty list; duplicates collapse to their first occurrence so
// counts and membership stay honest if a runtime repeats itself.
std::vector<std::string> parse_vulkan_extension_list(
    const std::string& list);
// Exact-name membership; a null/empty name is never contained
// (no substring matching — VK_KHR_external_memory must not
// match VK_KHR_external_memory_capabilities).
bool vulkan_extension_list_contains(
    const std::vector<std::string>& extensions, const char* name);
// True only when the runtime reported that list AND named the
// extension in it — i.e. M2 must enable it on the VkInstance /
// VkDevice it creates. Unreported lists require nothing we can
// name; the session gate below is what blocks that case.
bool probe_vulkan_instance_extension_required(const ProbeResult& probe,
                                              const char* name);
bool probe_vulkan_device_extension_required(const ProbeResult& probe,
                                            const char* name);

// The M2 session gate: present + primary-stereo with two views +
// opaque blend + XR_KHR_vulkan_enable + reported Vulkan
// requirements + both required-extension lists reported
// (M19.5: creating a VkInstance/VkDevice without enabling the
// extensions the runtime names is exactly the failure the
// lists exist to prevent, so "not asked" blocks like any other
// missing leg; "answered: none" does not). Every leg must have
// been answered by the runtime; any missing leg means "do not
// create the session".
bool probe_ready_for_vulkan_session(const ProbeResult& probe);

// One human line for the mirror status area, e.g. "stereo, 2
// views, recommended 2064x2208 per eye, opaque blend,
// XR_KHR_vulkan_enable available, Vulkan API 1.0.0-1.3.0,
// Vulkan extensions: 2 instance / 3 device" (names appended
// when the joined list is short). Says plainly when stereo,
// the Vulkan extension, its requirements, or its extension
// lists were not reported.
std::string probe_capability_summary(const ProbeResult& probe);

// Probes for an OpenXR runtime and a head-mounted display system.
// With LINKPOINT_OCULUS_HAVE_OPENXR (a real OpenXR SDK at build
// time) this creates an instance, asks for the HMD system, reads
// its name, and enumerates the M19.3-M19.5 capabilities above.
// Without the SDK it returns the honest shipped-stub answer:
// kAbsent, "No XR runtime found on this device", no code —
// exactly lp_xr_probe_no_runtime's behaviour.
ProbeResult probe_openxr_runtime();

}  // namespace lpoculus
