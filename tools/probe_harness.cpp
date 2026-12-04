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
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/xr_math.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_session.h"

using namespace lpoculus;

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

// Waits for a LoginController callback; records whether it fired,
// what it carried, and which thread it ran on.
struct CallbackWaiter {
    std::mutex mutex;
    std::condition_variable cv;
    bool fired = false;
    LoginOutcome outcome;
    std::thread::id thread_id;

    void operator()(const LoginOutcome& o) {
        std::lock_guard<std::mutex> lock(mutex);
        fired = true;
        outcome = o;
        thread_id = std::this_thread::get_id();
        cv.notify_all();
    }

    bool wait(int ms) {
        std::unique_lock<std::mutex> lock(mutex);
        return cv.wait_for(lock, std::chrono::milliseconds(ms),
                           [this] { return fired; });
    }
};

LpLoginRequest mock_request(const char* username, const char* password) {
    LpLoginRequest req{};
    req.grid_key = kGridLocal;
    req.grid_login_url = "http://127.0.0.1:9000/";
    req.username = username;
    req.password = password;
    req.start = "last";
    req.mfa_token = "";
    req.mfa_hash = "";
    req.device_id = "probe-harness";
    req.platform = "Windows";
    req.platform_version = "10";
    req.viewer_version = "0.1.0";
    req.tos_accepted = 0;
    req.critical_read = 0;
    return req;
}

}  // namespace

int main(int argc, char** argv) {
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

    // --- Login controller against the mock base library -------------
    // tools/mock_base.cpp answers without a grid or a network; the
    // harness binary takes its path as argv[1] (CMake passes it).
    // Without it these tests are skipped, not faked.
    if (argc < 2) {
        std::printf("no mock base path given — login-controller tests "
                    "skipped\n");
    } else {
        BaseBridge mock;
        check(mock.load(argv[1]), "mock base library loads");
        check(mock.base_version() == "0.1.0-mock", "mock version is 0.1.0-mock");
        const std::thread::id main_id = std::this_thread::get_id();

        // Success: outcome arrives, on the worker thread, with the
        // mock result filled in.
        {
            LoginController ctl(mock);
            CallbackWaiter waiter;
            check(ctl.start(mock_request("Test User", "not-a-real-password"),
                            std::ref(waiter)),
                  "login start accepted");
            check(ctl.state() == LoginController::State::kRunning,
                  "login state is running");
            check(waiter.wait(5000), "success callback fired");
            check(waiter.outcome.status == BaseBridge::Status::kOk,
                  "success outcome is kOk");
            check(std::strcmp(waiter.outcome.result.first_name, "Test") == 0,
                  "success result carries first_name");
            check(waiter.outcome.result.sim_port == 9000,
                  "success result carries sim_port 9000");
            check(waiter.thread_id != main_id,
                  "callback ran on the worker thread, not main");
            check(ctl.state() == LoginController::State::kSucceeded,
                  "state is succeeded after kOk");
            ctl.join();
        }
        // Failure: bad password comes back as kFailed with the
        // mock's error code.
        {
            LoginController ctl(mock);
            CallbackWaiter waiter;
            check(ctl.start(mock_request("Test User", "wrong-password"),
                            std::ref(waiter)),
                  "failing login start accepted");
            check(waiter.wait(5000), "failure callback fired");
            check(waiter.outcome.status == BaseBridge::Status::kFailed,
                  "failure outcome is kFailed");
            check(waiter.outcome.error_code == "auth",
                  "failure error_code is auth");
            check(ctl.state() == LoginController::State::kFailed,
                  "state is failed after kFailed");
            ctl.join();
        }
        // Slow login: the request strings live in a scope that dies
        // before the worker finishes (start must have copied them);
        // a second start is refused while running; cancel() waits
        // for the worker and suppresses the callback.
        {
            LoginController ctl(mock);
            CallbackWaiter waiter;
            {
                const std::string user = "slow-user";
                const std::string pass = "not-a-real-password";
                check(ctl.start(mock_request(user.c_str(), pass.c_str()),
                                std::ref(waiter)),
                      "slow login start accepted");
            }  // user/pass die here; the worker must still succeed
            check(!ctl.start(mock_request("Test User", "not-a-real-password"),
                             std::ref(waiter)),
                  "second start refused while running");
            ctl.cancel();
            check(ctl.state() == LoginController::State::kCancelled,
                  "state is cancelled after cancel()");
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            check(!waiter.fired,
                  "cancelled run delivers no callback");
        }
        // A controller reuses cleanly after a finished run.
        {
            LoginController ctl(mock);
            CallbackWaiter waiter;
            check(ctl.start(mock_request("Test User", "wrong-password"),
                            std::ref(waiter)),
                  "reuse: first start accepted");
            check(waiter.wait(5000), "reuse: first callback fired");
            CallbackWaiter waiter2;
            check(ctl.start(mock_request("Test User", "not-a-real-password"),
                            std::ref(waiter2)),
                  "reuse: second start accepted after finish");
            check(waiter2.wait(5000), "reuse: second callback fired");
            check(waiter2.outcome.status == BaseBridge::Status::kOk,
                  "reuse: second run succeeds");
            check(ctl.state() == LoginController::State::kSucceeded,
                  "reuse: state is succeeded");
            ctl.join();
        }
        // Not linked: start is refused, no callback, honest state.
        {
            BaseBridge unloaded;
            LoginController ctl(unloaded);
            CallbackWaiter waiter;
            check(!ctl.start(mock_request("Test User", "not-a-real-password"),
                            std::ref(waiter)),
                  "start refused when base is not linked");
            check(ctl.state() == LoginController::State::kNotLinked,
                  "state is not-linked");
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            check(!waiter.fired, "not-linked run fires no callback");
        }
    }

    std::printf("probe_harness: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
