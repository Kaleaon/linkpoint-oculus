// xr_probe.h — native OpenXR runtime probe for linkpoint-oculus.
//
// Mirrors the base XR seam's probe contract (LpXrProbeResult in
// linkpoint_base.h): a probe returns a kind, never crashes, and never
// invents a native result code. has_xr_result is 0 unless a real
// OpenXR call produced the code.
#pragma once

#include <cstdint>
#include <string>

namespace lpoculus {

enum class ProbeKind : int32_t {
    kPresent = 0,        // LP_XR_PROBE_PRESENT
    kAbsent = 1,         // LP_XR_PROBE_ABSENT
    kLoaderMissing = 2,  // LP_XR_PROBE_LOADER_MISSING
    kError = 3,          // LP_XR_PROBE_ERROR
};

struct ProbeResult {
    ProbeKind kind = ProbeKind::kAbsent;
    std::string runtime_name;  // set only for kPresent
    std::string system_name;   // headset/system name, only for kPresent
    std::string reason;        // human text for absent / missing / error
    bool has_xr_result = false;
    int32_t xr_result = 0;
};

// Probes for an OpenXR runtime and a head-mounted display system.
// With LINKPOINT_OCULUS_HAVE_OPENXR (a real OpenXR SDK at build
// time) this creates an instance, asks for the HMD system and reads
// its name. Without the SDK it returns the honest shipped-stub
// answer: kAbsent, "No XR runtime found on this device", no code —
// exactly lp_xr_probe_no_runtime's behaviour.
ProbeResult probe_openxr_runtime();

}  // namespace lpoculus
