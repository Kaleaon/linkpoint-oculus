// xr_probe.cpp — see xr_probe.h. Two builds:
//
//  * LINKPOINT_OCULUS_HAVE_OPENXR: real probe against the OpenXR
//    loader (xrCreateInstance / xrGetSystem / xrGetSystemProperties).
//    Windows + Rift is the target. First compiled against the
//    real SDK (1.1.65) Dec 20, 2026 (M19.2): locally on Linux and
//    in CI on windows-latest, where it links the Khronos loader
//    and answers honestly absent on a runner with no runtime.
//    UNVERIFIED-ON-HEADSET until it runs against a Rift runtime.
//  * otherwise: the honest no-runtime stub, same contract as the
//    base seam's lp_xr_probe_no_runtime.
#include "linkpoint_oculus/xr_probe.h"

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#include <cstring>
#endif

namespace lpoculus {

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

ProbeResult probe_openxr_runtime() {
    ProbeResult out;
    XrInstance instance = XR_NULL_HANDLE;
    XrInstanceCreateInfo create_info{XR_TYPE_INSTANCE_CREATE_INFO};
    create_info.applicationInfo = {"Linkpoint Oculus", 1, "linkpoint-base", 1,
                                   XR_CURRENT_API_VERSION};
    std::strncpy(create_info.applicationInfo.applicationName, "Linkpoint Oculus",
                 XR_MAX_APPLICATION_NAME_SIZE - 1);
    std::strncpy(create_info.applicationInfo.engineName, "linkpoint-base",
                 XR_MAX_ENGINE_NAME_SIZE - 1);
    XrResult rc = xrCreateInstance(&create_info, &instance);
    if (XR_FAILED(rc)) {
        out.kind = (rc == XR_ERROR_RUNTIME_UNAVAILABLE ||
                    rc == XR_ERROR_RUNTIME_FAILURE)
                       ? ProbeKind::kAbsent
                       : ProbeKind::kError;
        out.reason = "xrCreateInstance failed";
        out.has_xr_result = true;
        out.xr_result = static_cast<int32_t>(rc);
        return out;
    }
    XrSystemGetInfo get_info{XR_TYPE_SYSTEM_GET_INFO};
    get_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XrSystemId system_id = XR_NULL_SYSTEM_ID;
    rc = xrGetSystem(instance, &get_info, &system_id);
    if (XR_SUCCEEDED(rc)) {
        XrSystemProperties props{XR_TYPE_SYSTEM_PROPERTIES};
        if (XR_SUCCEEDED(xrGetSystemProperties(instance, system_id, &props))) {
            out.system_name = props.systemName;
        }
        XrInstanceProperties instance_props{XR_TYPE_INSTANCE_PROPERTIES};
        if (XR_SUCCEEDED(xrGetInstanceProperties(instance, &instance_props))) {
            out.runtime_name = instance_props.runtimeName;
        }
        out.kind = ProbeKind::kPresent;
        out.has_xr_result = true;
        out.xr_result = static_cast<int32_t>(XR_SUCCESS);
    } else {
        out.kind = ProbeKind::kAbsent;
        out.reason = "No head-mounted display system found";
        out.has_xr_result = true;
        out.xr_result = static_cast<int32_t>(rc);
    }
    xrDestroyInstance(instance);
    return out;
}

#else  // no OpenXR SDK at build time

ProbeResult probe_openxr_runtime() {
    ProbeResult out;
    out.kind = ProbeKind::kAbsent;
    out.reason = "No XR runtime found on this device";
    out.has_xr_result = false;  // no native probe ran — no code invented
    return out;
}

#endif

}  // namespace lpoculus
