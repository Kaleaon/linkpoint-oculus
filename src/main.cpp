// main.cpp — linkpoint-oculus entry point (M1 skeleton).
//
// Startup order (never crash, always tell the truth on the mirror):
//   1. Probe for an OpenXR runtime / headset (xr_probe).
//   2. Try to load the linkpoint-base DLL (base_bridge) — absence is
//      reported, not hidden.
//   3. Open the desktop mirror window with both results in the
//      status area. On non-Windows builds (the Linux harness) the
//      same two results are printed to stdout instead.
#include <cstdio>
#include <string>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_session.h"

#if defined(_WIN32)
#include "linkpoint_oculus/mirror_window.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

std::string probe_summary(const lpoculus::ProbeResult& probe,
                          const lpoculus::XrSession& session) {
    if (probe.kind == lpoculus::ProbeKind::kPresent) {
        return "Headset: " +
               (probe.system_name.empty() ? std::string("OpenXR HMD")
                                          : probe.system_name) +
               " — runtime: " + probe.runtime_name +
               " — XR state: " +
               lpoculus::XrSession::state_name(session.state());
    }
    return "XR: " + probe.reason + " — the viewer still opens in flat "
           "mirror mode; nothing is faked.";
}

std::string base_summary(const lpoculus::BaseBridge& base) {
    if (base.loaded()) return "linkpoint-base: linked, version " + base.base_version();
    return "linkpoint-base: not linked (" + base.last_error() +
           ") — login is unavailable in this build.";
}

}  // namespace

#if defined(_WIN32)
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    lpoculus::BaseBridge base;
    base.load("");
    lpoculus::XrSession session;
    const lpoculus::ProbeResult probe = lpoculus::probe_openxr_runtime();
    session.probe_runtime(probe);
    return lpoculus::run_mirror_window(base, probe_summary(probe, session),
                                       base_summary(base));
}
#else
int main() {
    lpoculus::BaseBridge base;
    base.load("");
    lpoculus::XrSession session;
    const lpoculus::ProbeResult probe = lpoculus::probe_openxr_runtime();
    session.probe_runtime(probe);
    std::printf("%s\n%s\n", probe_summary(probe, session).c_str(),
                base_summary(base).c_str());
    return 0;
}
#endif
