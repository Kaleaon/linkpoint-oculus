// probe_harness.cpp — M1 verification harness (no headset, no SDK).
//
// Proves, on any platform with a C++17 compiler:
//   * the XR math matches the linkpoint-base XR seam's published
//     test vectors (XR-SEAM-PARAMETERS.md T1-T3 + projection centre);
//   * the session state machine follows the seam graph, including
//     illegal-call behaviour;
//   * the shipped probe returns the honest no-runtime answer;
//   * BaseBridge reports kNotLinked (not a fake success) when the
//     linkpoint-base library is absent, and a login request can be
//     assembled in the exact ABI shape.
// This is a LINK / LOGIC CHECK ONLY: no login is performed, no
// OpenXR call runs, no socket is opened.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/xr_math.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_session.h"

namespace {
int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }
bool near3(const double v[3], double x, double y, double z) {
    return near(v[0], x) && near(v[1], y) && near(v[2], z);
}

}  // namespace

int main() {
    using namespace lpoculus;

    // --- T1: identity pose splits the eyes along +Y ----------------
    {
        const double head[3] = {0.0, 0.0, 0.0};
        const double identity[4] = {0.0, 0.0, 0.0, 1.0};
        EyeView left, right;
        check(eye_view(head, identity, 0, kDefaultIpdMeters, &left), "T1 left ok");
        check(eye_view(head, identity, 1, kDefaultIpdMeters, &right), "T1 right ok");
        check(near3(left.eye, 0.0, -0.032, 0.0), "T1 left eye (0,-0.032,0)");
        check(near3(right.eye, 0.0, 0.032, 0.0), "T1 right eye (0,0.032,0)");
        check(near3(left.target, 1.0, -0.032, 0.0), "T1 left looks +X");
        check(near3(left.up, 0.0, 0.0, 1.0), "T1 up +Z");
    }
    // --- T2: 90-degree yaw about Z ----------------------------------
    {
        const double s = std::sqrt(2.0) / 2.0;
        const double yaw[4] = {0.0, 0.0, s, s};
        const double head[3] = {10.0, 20.0, 1.7};
        EyeView left, right;
        check(eye_view(head, yaw, 0, kDefaultIpdMeters, &left), "T2 left ok");
        check(eye_view(head, yaw, 1, kDefaultIpdMeters, &right), "T2 right ok");
        check(near3(left.eye, 10.032, 20.0, 1.7), "T2 left eye");
        check(near3(right.eye, 9.968, 20.0, 1.7), "T2 right eye");
        check(near3(left.target, 10.032, 21.0, 1.7), "T2 forward +Y");
    }
    // --- T3: IPD 0 collapses both eyes to the head ------------------
    {
        const double head[3] = {1.0, 2.0, 3.0};
        const double identity[4] = {0.0, 0.0, 0.0, 1.0};
        EyeView left, right;
        check(eye_view(head, identity, 0, 0.0, &left), "T3 left ok");
        check(eye_view(head, identity, 1, 0.0, &right), "T3 right ok");
        check(near3(left.eye, 1.0, 2.0, 3.0) && near3(right.eye, 1.0, 2.0, 3.0),
              "T3 eyes at head");
    }
    // --- Bad input is refused, never a crash ------------------------
    {
        const double head[3] = {0.0, 0.0, 0.0};
        const double identity[4] = {0.0, 0.0, 0.0, 1.0};
        EyeView v;
        check(!eye_view(head, identity, 0, -0.01, &v), "negative IPD refused");
        check(!eye_view(head, identity, 2, 0.064, &v), "bad eye refused");
        check(!eye_view(nullptr, identity, 0, 0.064, &v), "NULL head refused");
    }
    // --- Projection: centre ray of a symmetric FOV lands at NDC 0 ---
    {
        const double a = 0.7853981633974483;  // 45 degrees
        const Fov fov{-a, a, a, -a};
        double m[16];
        check(fov_to_projection(fov, 0.1, 100.0, m), "projection builds");
        double ndc[3];
        check(project(m, 0.0, 0.0, -1.0, ndc), "project runs");
        check(near(ndc[0], 0.0) && near(ndc[1], 0.0), "centre projects to 0,0");
        check(!fov_to_projection(fov, 0.0, 100.0, m), "near=0 refused");
        check(!fov_to_projection(fov, 10.0, 1.0, m), "far<near refused");
    }
    // --- Session graph ----------------------------------------------
    {
        XrSession s;
        check(s.state() == SessionState::kIdle, "starts IDLE");
        check(!s.begin_session(), "begin from IDLE illegal");
        ProbeResult present;
        present.kind = ProbeKind::kPresent;
        present.runtime_name = "Test Runtime";
        check(s.probe_runtime(present), "probe legal from IDLE");
        check(s.state() == SessionState::kReady, "present -> READY");
        check(s.runtime_name() == "Test Runtime", "runtime name kept");
        check(!s.probe_runtime(present), "second probe illegal");
        check(s.begin_session(), "begin legal from READY");
        check(s.state() == SessionState::kSessionRunning, "RUNNING");
        check(s.end_session(), "end legal from RUNNING");
        check(s.state() == SessionState::kSessionStopped, "STOPPED");
        check(s.reset() && s.state() == SessionState::kIdle, "reset -> IDLE");

        XrSession absent;
        check(absent.probe_runtime(probe_openxr_runtime()), "stub probe runs");
        check(absent.state() == SessionState::kNoRuntime,
              "no-runtime lands NO_RUNTIME (this machine has no runtime)");
        check(absent.reset() && absent.state() == SessionState::kIdle,
              "NO_RUNTIME reset -> IDLE");

        XrSession failing;
        ProbeResult err;
        err.kind = ProbeKind::kError;
        err.reason = "probe blew up";
        check(failing.probe_runtime(err), "error probe legal");
        check(failing.state() == SessionState::kError, "error latches ERROR");
        check(failing.last_error() == "probe blew up", "last_error kept");
    }
    // --- Probe honesty ----------------------------------------------
    {
        const ProbeResult p = probe_openxr_runtime();
#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
        check(p.kind != ProbeKind::kAbsent || p.has_xr_result,
              "SDK build: an absent answer carries a real XrResult");
#else
        check(p.kind == ProbeKind::kAbsent, "stub probe is Absent");
        check(!p.has_xr_result, "stub probe invents no XrResult code");
        check(std::strcmp(p.reason.c_str(),
                          "No XR runtime found on this device") == 0,
              "stub probe reason matches the seam contract");
#endif
    }
    // --- Base bridge honesty + login request shape -------------------
    {
        BaseBridge base;
        check(!base.loaded(), "bridge starts unloaded");
        check(!base.load("/nonexistent/linkpoint_base.dll"),
              "missing DLL load fails honestly");
        LpLoginRequest req{};
        req.grid_key = kGridLocal;
        req.grid_login_url = "http://127.0.0.1:9000/";
        req.username = "Test User";
        req.password = "not-a-real-password";
        req.start = "last";
        req.mfa_token = "";
        req.mfa_hash = "";
        req.device_id = "probe-harness";
        req.platform = "Windows";
        req.platform_version = "10";
        req.viewer_version = "0.1.0";
        req.tos_accepted = 0;    // never hardcoded — the user accepts in-app
        req.critical_read = 0;
        LpLoginResult result{};
        std::string error, code;
        check(base.login(req, &result, &error, &code) ==
                  BaseBridge::Status::kNotLinked,
              "login without DLL is kNotLinked, not a fake success");
        base.logout();  // must be a safe no-op
        check(true, "logout without DLL is a no-op");
    }

    std::printf("probe_harness: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
