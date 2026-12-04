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
//     assembled in the exact ABI shape;
//   * the ToS / critical-message acceptance gate follows the family
//     TPV contract (terms-URL table, per-grid persisted acceptance,
//     session-only critical record, controller refusal).
// This is a LINK / LOGIC CHECK ONLY: no login is performed, no
// OpenXR call runs, no socket is opened.
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

#include <filesystem>
#include <fstream>
#include <map>
#include <vector>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/diagnostics.h"
#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/tos_acceptance.h"
#include "linkpoint_oculus/xr_math.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_session.h"
#include "linkpoint_oculus/xr_swapchain.h"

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
    // The mock-login tests exercise the worker thread, not the ToS
    // gate — they carry an acceptance, as the mirror window would
    // only start a login after the user ticked the box. The gate
    // itself is pinned separately (start refused with
    // tos_accepted == 0, state kTosNotAccepted).
    req.tos_accepted = 1;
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
    // --- M2 stereo swapchain spike --------------------------------
    {
        // Format negotiation: first preferred format the runtime
        // actually supports wins; nothing matching is kNoFormat.
        const int64_t supported[] = {kVkFormatR8G8B8A8Unorm,
                                     kVkFormatB8G8B8R8A8Srgb};
        check(choose_swapchain_format(supported, 2, kPreferredFormats,
                                      kPreferredFormatCount) ==
                  kVkFormatB8G8B8R8A8Srgb,
              "m2: sRGB preferred over UNORM when both supported");
        const int64_t only_unorm[] = {kVkFormatR8G8B8A8Unorm};
        check(choose_swapchain_format(only_unorm, 1, kPreferredFormats,
                                      kPreferredFormatCount) ==
                  kVkFormatR8G8B8A8Unorm,
              "m2: UNORM fallback when no sRGB enumerated");
        const int64_t exotic[] = {9999};
        check(choose_swapchain_format(exotic, 1, kPreferredFormats,
                                      kPreferredFormatCount) == kNoFormat,
              "m2: unknown format is kNoFormat");
        check(choose_swapchain_format(nullptr, 0, kPreferredFormats,
                                      kPreferredFormatCount) == kNoFormat,
              "m2: NULL supported is kNoFormat");
        check(choose_swapchain_format(supported, 2, nullptr, 0) == kNoFormat,
              "m2: empty preferred is kNoFormat");
        check(choose_swapchain_format(supported, 0, kPreferredFormats,
                                      kPreferredFormatCount) == kNoFormat,
              "m2: empty supported is kNoFormat");
        // Extents: 1..4096 each side.
        check(valid_extent(1024, 1024), "m2: 1024x1024 extent valid");
        check(valid_extent(4096, 4096), "m2: 4096 extent valid");
        check(!valid_extent(0, 1024), "m2: zero width refused");
        check(!valid_extent(1024, 4097), "m2: 4097 height refused");
        // Sub-rects: per-eye is the whole image; side-by-side splits
        // cleanly; odd widths refuse the split.
        ImageRect r;
        check(eye_subrect(0, SwapchainLayout::kPerEyeImages, 1024, 768, &r) &&
                  r.x == 0 && r.y == 0 && r.width == 1024 && r.height == 768,
              "m2: per-eye left is the whole image");
        check(eye_subrect(1, SwapchainLayout::kPerEyeImages, 1024, 768, &r) &&
                  r.width == 1024,
              "m2: per-eye right is the whole image");
        check(eye_subrect(0, SwapchainLayout::kSingleImageSideBySide, 2048, 768,
                          &r) &&
                  r.x == 0 && r.width == 1024 && r.height == 768,
              "m2: side-by-side left is the left half");
        check(eye_subrect(1, SwapchainLayout::kSingleImageSideBySide, 2048, 768,
                          &r) &&
                  r.x == 1024 && r.width == 1024,
              "m2: side-by-side right is the right half");
        check(!eye_subrect(0, SwapchainLayout::kSingleImageSideBySide, 2047, 768,
                           &r),
              "m2: odd width refuses the side-by-side split");
        check(!eye_subrect(2, SwapchainLayout::kPerEyeImages, 1024, 768, &r),
              "m2: bad eye refused");
        check(!eye_subrect(0, SwapchainLayout::kPerEyeImages, 1024, 768, nullptr),
              "m2: NULL rect refused");
        // Config: format + extent + 2..8 images.
        SwapchainConfig cfg;
        cfg.format = kVkFormatR8G8B8A8Srgb;
        cfg.width = 1024;
        cfg.height = 1024;
        cfg.image_count = 3;
        check(valid_swapchain_config(cfg), "m2: sane config valid");
        cfg.format = kNoFormat;
        check(!valid_swapchain_config(cfg), "m2: no-format config refused");
        cfg.format = kVkFormatR8G8B8A8Srgb;
        cfg.image_count = 1;
        check(!valid_swapchain_config(cfg), "m2: single image refused");
        cfg.image_count = 9;
        check(!valid_swapchain_config(cfg), "m2: nine images refused");
        cfg.image_count = 8;
        check(valid_swapchain_config(cfg), "m2: eight images valid");
        cfg.width = 0;
        check(!valid_swapchain_config(cfg), "m2: zero-width config refused");
        // View matrix: identity head, forward +X maps to view -Z,
        // right +Y to view +X, up +Z to view +Y.
        {
            const double head[3] = {0.0, 0.0, 0.0};
            const double identity[4] = {0.0, 0.0, 0.0, 1.0};
            double m[16];
            check(eye_view_matrix(head, identity, 0, kDefaultIpdMeters, m),
                  "m2: left view matrix builds");
            check(near(m[0], 0.0) && near(m[1], 1.0) && near(m[2], 0.0) &&
                      near(m[3], 0.032),
                  "m2: left view row0 is right +Y, IPD shift +0.032");
            check(near(m[4], 0.0) && near(m[5], 0.0) && near(m[6], 1.0) &&
                      near(m[7], 0.0),
                  "m2: left view row1 is up +Z");
            check(near(m[8], -1.0) && near(m[9], 0.0) && near(m[10], 0.0) &&
                      near(m[11], 0.0),
                  "m2: left view row2 is -forward");
            check(near(m[15], 1.0), "m2: view matrix bottom row is 0,0,0,1");
            double mr[16];
            check(eye_view_matrix(head, identity, 1, kDefaultIpdMeters, mr),
                  "m2: right view matrix builds");
            check(near(mr[3], -0.032), "m2: right view IPD shift -0.032");
            // A point 1 m ahead of the left eye lands on the centre
            // ray: view (0,0,-1), then NDC (0,0) through the 45-degree
            // symmetric projection.
            double ndc[3];
            const double a = 0.7853981633974483;
            const Fov fov{-a, a, a, -a};
            double proj[16];
            check(fov_to_projection(fov, 0.1, 100.0, proj),
                  "m2: stereo projection builds");
            check(project(m, 1.0, -0.032, 0.0, ndc),
                  "m2: ahead-of-eye point projects through view matrix");
            check(near(ndc[0], 0.0) && near(ndc[1], 0.0) &&
                      near(ndc[2], -1.0),
                  "m2: view maps the centre ray to (0,0,-1)");
            check(project(proj, 0.0, 0.0, -1.0, ndc),
                  "m2: view-space centre projects through projection");
            check(near(ndc[0], 0.0) && near(ndc[1], 0.0) &&
                      ndc[2] > -1.0 && ndc[2] < 1.0,
                  "m2: projection keeps the centre ray at NDC 0,0");
            // 90-degree yaw about Z: forward +Y, right -X. A point
            // 1 m along +Y is dead ahead.
            const double s = std::sqrt(2.0) / 2.0;
            const double yaw[4] = {0.0, 0.0, s, s};
            double my[16];
            check(eye_view_matrix(head, yaw, 0, 0.0, my),
                  "m2: yawed view matrix builds");
            check(near(my[0], -1.0) && near(my[1], 0.0) && near(my[2], 0.0),
                  "m2: yawed view row0 is right -X");
            check(near(my[8], 0.0) && near(my[9], -1.0) && near(my[10], 0.0),
                  "m2: yawed view row2 is -forward -Y");
            check(project(my, 0.0, 1.0, 0.0, ndc),
                  "m2: yawed ahead point projects");
            check(near(ndc[0], 0.0) && near(ndc[1], 0.0),
                  "m2: yawed centre ray is NDC 0,0");
            check(!eye_view_matrix(head, identity, 2, 0.064, m),
                  "m2: bad eye refused in view matrix");
            check(!eye_view_matrix(head, identity, 0, -0.01, m),
                  "m2: negative IPD refused in view matrix");
        }
        // Per-eye frame from a runtime pose: verbatim pose kept,
        // projection matches the seam, bad near/far refused.
        {
            const double pos[3] = {1.0, 2.0, 1.7};
            const double identity[4] = {0.0, 0.0, 0.0, 1.0};
            const double a = 0.7853981633974483;
            const Fov fov{-a, a, a, -a};
            EyeFrame frame;
            check(build_eye_frame(pos, identity, fov, 0.1, 100.0, &frame),
                  "m2: eye frame builds");
            check(frame.valid, "m2: eye frame marked valid");
            check(near3(frame.position, 1.0, 2.0, 1.7),
                  "m2: eye frame keeps the runtime pose verbatim");
            check(near(frame.projection[0], 1.0),
                  "m2: eye frame projection matches the seam");
            check(!build_eye_frame(pos, identity, fov, 0.0, 100.0, &frame),
                  "m2: eye frame refuses near=0");
            check(!frame.valid, "m2: failed eye frame is not valid");
            check(!build_eye_frame(nullptr, identity, fov, 0.1, 100.0, &frame),
                  "m2: eye frame refuses NULL position");
        }
        // Frame loop: the OpenXR order, enforced; anything else is
        // refused with no state change; only end_frame counts.
        {
            FrameLoop loop;
            check(loop.state() == FrameState::kIdle, "m2: loop starts IDLE");
            check(loop.frame_index() == 0, "m2: loop frame index starts 0");
            check(!loop.acquire_image(), "m2: acquire before begin refused");
            check(!loop.wait_image(), "m2: wait before begin refused");
            check(!loop.release_image(), "m2: release before begin refused");
            check(!loop.end_frame(), "m2: end before begin refused");
            check(!loop.abort_frame(), "m2: abort with no frame refused");
            check(loop.state() == FrameState::kIdle,
                  "m2: refused calls leave IDLE");
            check(loop.begin_frame(), "m2: begin legal from IDLE");
            check(!loop.begin_frame(), "m2: second begin refused");
            check(!loop.wait_image(), "m2: wait before acquire refused");
            check(loop.acquire_image(), "m2: acquire legal after begin");
            check(!loop.end_frame(), "m2: end before release refused");
            check(loop.wait_image(), "m2: wait legal after acquire");
            check(loop.release_image(), "m2: release legal after wait");
            check(loop.end_frame(), "m2: end legal after release");
            check(loop.state() == FrameState::kIdle,
                  "m2: completed frame returns to IDLE");
            check(loop.frame_index() == 1, "m2: one completed frame counted");
            check(loop.begin_frame() && loop.acquire_image() &&
                      loop.wait_image() && loop.release_image() &&
                      loop.end_frame(),
                  "m2: second full frame runs");
            check(loop.frame_index() == 2, "m2: two completed frames counted");
            check(loop.begin_frame() && loop.acquire_image() &&
                      loop.wait_image(),
                  "m2: third frame reaches IMAGE_READY");
            check(loop.abort_frame(), "m2: abort legal mid-frame");
            check(loop.state() == FrameState::kIdle,
                  "m2: abort returns to IDLE");
            check(loop.frame_index() == 2,
                  "m2: aborted frame is not counted");
            check(!loop.last_error().empty(),
                  "m2: last_error records the refusal");
            check(std::strcmp(FrameLoop::state_name(FrameState::kImageReady),
                              "IMAGE_READY") == 0,
                  "m2: state_name IMAGE_READY");
        }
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
        // ToS gate (second half): a start that asserts no acceptance
        // is refused even when the base IS linked — no worker, no
        // callback, state kTosNotAccepted. The controller then
        // reuses cleanly for a properly accepted request.
        {
            LoginController ctl(mock);
            CallbackWaiter waiter;
            LpLoginRequest no_tos =
                mock_request("Test User", "not-a-real-password");
            no_tos.tos_accepted = 0;
            check(!ctl.start(no_tos, std::ref(waiter)),
                  "tos gate: start refused with tos_accepted == 0");
            check(ctl.state() == LoginController::State::kTosNotAccepted,
                  "tos gate: state is tos-not-accepted");
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            check(!waiter.fired, "tos gate: refused run fires no callback");
            check(std::strcmp(LoginController::state_name(
                                  LoginController::State::kTosNotAccepted),
                              "tos-not-accepted") == 0,
                  "tos gate: state_name is tos-not-accepted");
            CallbackWaiter waiter2;
            check(ctl.start(mock_request("Test User", "not-a-real-password"),
                            std::ref(waiter2)),
                  "tos gate: start accepted after refusal");
            check(waiter2.wait(5000), "tos gate: accepted run callback fired");
            check(waiter2.outcome.status == BaseBridge::Status::kOk,
                  "tos gate: accepted run succeeds");
            ctl.join();
        }
    }

    // --- ToS acceptance + critical-message record (TPV 3-gap fix) ---
    {
        // Terms-URL table: SL grids point at Linden Lab's terms;
        // every other key (and NULL / "") has none.
        check(std::strcmp(terms_url(kGridAgni), kSlTermsUrl) == 0,
              "tos: agni terms url is the SL terms page");
        check(std::strcmp(terms_url(kGridAditi), kSlTermsUrl) == 0,
              "tos: aditi terms url is the SL terms page");
        check(std::strcmp(terms_url(kGridOsgrid), "") == 0,
              "tos: osgrid has no terms url");
        check(std::strcmp(terms_url(kGridKitely), "") == 0,
              "tos: kitely has no terms url");
        check(std::strcmp(terms_url(kGridLocal), "") == 0,
              "tos: local has no terms url");
        check(std::strcmp(terms_url("custom-grid"), "") == 0,
              "tos: unknown grid has no terms url");
        check(std::strcmp(terms_url(""), "") == 0,
              "tos: blank grid has no terms url");
        check(std::strcmp(terms_url(nullptr), "") == 0,
              "tos: null grid has no terms url");
        // Disclosure wording is the Android login screen's, verbatim.
        check(std::strcmp(kNotLindenLabDisclosure,
                          "Linkpoint is an open-source third-party viewer. "
                          "It is not made by, affiliated with, or endorsed "
                          "by Linden Lab. Second Life is a trademark of "
                          "Linden Lab.") == 0,
              "tos: disclosure wording is verbatim");
        // In-memory acceptance: blank key never accepted, per-grid,
        // unchecking clears, the gate follows.
        {
            TosAcceptance tos("");
            check(!tos.tos_accepted(kGridAgni),
                  "tos: agni starts unaccepted");
            check(!tos.tos_accepted(nullptr),
                  "tos: null grid never accepted");
            check(!tos.tos_accepted(""), "tos: blank grid never accepted");
            tos.set_tos_accepted(nullptr, true);
            tos.set_tos_accepted("", true);
            check(!tos.tos_accepted(nullptr), "tos: null set is a no-op");
            check(!tos.tos_accepted(""), "tos: blank set is a no-op");
            check(!tos.can_log_in(kGridAgni),
                  "tos: gate closed before accept");
            tos.set_tos_accepted(kGridAgni, true);
            check(tos.tos_accepted(kGridAgni), "tos: agni accepted");
            check(!tos.tos_accepted(kGridAditi),
                  "tos: aditi still unaccepted");
            check(tos.can_log_in(kGridAgni), "tos: gate open for agni");
            check(!tos.can_log_in(kGridAditi), "tos: gate closed for aditi");
            tos.set_tos_accepted(kGridAgni, false);
            check(!tos.tos_accepted(kGridAgni), "tos: unchecking clears");
            check(!tos.can_log_in(kGridAgni),
                  "tos: gate closes on uncheck");
        }
        // Session-only critical record: per grid, blank-proof,
        // reset_session clears it without touching ToS.
        {
            TosAcceptance tos("");
            check(!tos.critical_shown(kGridAgni),
                  "tos: critical starts unseen");
            tos.mark_critical_shown(nullptr);
            tos.mark_critical_shown("");
            check(!tos.critical_shown(nullptr),
                  "tos: null critical never shown");
            tos.mark_critical_shown(kGridAgni);
            check(tos.critical_shown(kGridAgni),
                  "tos: agni critical shown");
            check(!tos.critical_shown(kGridAditi),
                  "tos: aditi critical unseen");
            tos.set_tos_accepted(kGridAgni, true);
            tos.reset_session();
            check(!tos.critical_shown(kGridAgni),
                  "tos: reset clears critical");
            check(tos.tos_accepted(kGridAgni),
                  "tos: reset keeps ToS acceptance");
        }
        // File persistence round-trip + malformed-line tolerance.
        const std::filesystem::path tos_tmp =
            std::filesystem::temp_directory_path() / "lpoculus_tos_harness";
        std::filesystem::remove_all(tos_tmp);
        std::filesystem::create_directories(tos_tmp);
        const std::string tos_file = (tos_tmp / "tos_accepted.txt").string();
        {
            TosAcceptance tos(tos_file);
            check(!tos.tos_accepted(kGridAgni), "tos file: starts empty");
            tos.set_tos_accepted(kGridAgni, true);
            tos.set_tos_accepted(kGridOsgrid, true);
            check(std::filesystem::exists(tos_file),
                  "tos file: written on accept");
        }
        {
            TosAcceptance reloaded(tos_file);
            check(reloaded.tos_accepted(kGridAgni),
                  "tos file: agni survives reload");
            check(reloaded.tos_accepted(kGridOsgrid),
                  "tos file: osgrid survives reload");
            check(!reloaded.tos_accepted(kGridAditi),
                  "tos file: aditi stays unaccepted");
            reloaded.set_tos_accepted(kGridAgni, false);
            check(!reloaded.tos_accepted(kGridAgni),
                  "tos file: uncheck clears in memory");
        }
        {
            TosAcceptance reloaded(tos_file);
            check(!reloaded.tos_accepted(kGridAgni),
                  "tos file: uncheck survives reload");
            check(reloaded.tos_accepted(kGridOsgrid),
                  "tos file: osgrid still accepted");
        }
        {
            // Malformed lines must never grant acceptance.
            std::ofstream junk(tos_file, std::ios::app);
            junk << "garbage-line-without-equals\n";
            junk << "=1\n";
            junk << "kitely=0\n";
            junk << "kitely=yes\n";
            junk << "aditi=1 \n";  // trailing space is not "1"
            junk.close();
            TosAcceptance reloaded(tos_file);
            check(!reloaded.tos_accepted(kGridKitely),
                  "tos file: =0/yes grant nothing");
            check(!reloaded.tos_accepted(kGridAditi),
                  "tos file: trailing space grants nothing");
            check(reloaded.tos_accepted(kGridOsgrid),
                  "tos file: good lines survive junk");
        }
        check(!TosAcceptance::default_tos_accepted_path().empty(),
              "tos: default path set");
        check(TosAcceptance::default_tos_accepted_path().find(
                  "tos_accepted.txt") != std::string::npos,
              "tos: default path named");
        std::filesystem::remove_all(tos_tmp);
    }

    // --- Diagnostics (family spec: buffer/redactor/reporter/queue) --
    // No network: the reporter posts through a fake HttpPostFn.
    const std::filesystem::path diag_tmp =
        std::filesystem::temp_directory_path() / "lpoculus_diag_harness";
    std::filesystem::remove_all(diag_tmp);
    std::filesystem::create_directories(diag_tmp);
    {
        // LogBuffer: capacity wrap, tail order.
        LogBuffer buf;
        for (int i = 0; i < 305; ++i) buf.add("L" + std::to_string(i));
        check(buf.size() == 300, "diag: buffer caps at 300");
        const std::vector<std::string> tail = buf.tail(200);
        check(tail.size() == 200, "diag: tail(200) returns 200");
        check(tail.front() == "L105", "diag: tail starts at L105");
        check(tail.back() == "L304", "diag: tail ends at L304");
        check(buf.tail(0).empty(), "diag: tail(0) is empty");
        check(buf.tail(500).size() == 300, "diag: tail(500) returns all 300");
        buf.clear();
        check(buf.size() == 0, "diag: clear empties the buffer");
    }
    {
        // LpLog format, file mirror, file tail.
        const std::filesystem::path dir = diag_tmp / "log";
        std::filesystem::create_directories(dir);
        const std::string log_file = (dir / "test.log").string();
        LpLog::set_log_file(log_file);
        LpLog::i("tag", "hello");
        LpLog::w("tag", "careful");
        LpLog::e("tag", "boom");
        const std::vector<std::string> tail = LpLog::buffer().tail(10);
        check(tail.size() == 3, "diag: LpLog writes 3 lines");
        check(tail[0] == "I/tag: hello", "diag: LpLog info format");
        check(tail[1] == "W/tag: careful", "diag: LpLog warn format");
        check(tail[2] == "E/tag: boom", "diag: LpLog error format");
        const std::vector<std::string> file_tail =
            LpLog::tail_from_log_file(log_file, 2);
        check(file_tail.size() == 2 && file_tail[0] == "W/tag: careful" &&
                  file_tail[1] == "E/tag: boom",
              "diag: log-file tail reads last lines");
        check(LpLog::tail_from_log_file((dir / "missing.log").string())
                  .empty(),
              "diag: missing log file gives empty tail");
        LpLog::set_log_file("");
        LpLog::buffer().clear();
    }
    {
        // Redactor: every shape from the Kotlin core, plus the
        // quoted-value form the core's verification caught.
        check(ReportRedactor::redact("password=hunter2") ==
                  "password=REDACTED",
              "diag: redact password=");
        check(ReportRedactor::redact("token: abc123") == "token: REDACTED",
              "diag: redact token:");
        check(ReportRedactor::redact("api_key \"sk-live-123\"") ==
                  "api_key \"REDACTED\"",
              "diag: redact api_key quoted value");
        check(ReportRedactor::redact("session-id = abc") ==
                  "session-id = REDACTED",
              "diag: redact session-id =");
        check(ReportRedactor::redact("secure-session-id=abc") ==
                  "secure-session-id=REDACTED",
              "diag: redact secure-session-id");
        check(ReportRedactor::redact("PASSWORD=Hunter2") ==
                  "PASSWORD=REDACTED",
              "diag: redact is case-insensitive");
        check(ReportRedactor::redact("Authorization: Bearer abc.def.ghi") ==
                  "Authorization: REDACTED",
              "diag: redact Authorization Bearer");
        check(ReportRedactor::redact("Authorization: Basic dXNlcjpwYXNz") ==
                  "Authorization: REDACTED",
              "diag: redact Authorization Basic");
        check(ReportRedactor::redact("ordinary log line, nothing secret") ==
                  "ordinary log line, nothing secret",
              "diag: ordinary text untouched");
        const std::map<std::string, std::string> m = {
            {"grid", "agni"}, {"password", "hunter2"}, {"session_id", "abc"}};
        const std::map<std::string, std::string> rm =
            ReportRedactor::redact_map(m);
        check(rm.at("grid") == "agni" && rm.at("password") == "REDACTED" &&
                  rm.at("session_id") == "REDACTED",
              "diag: redact_map secret keys");
        check(ReportRedactor::redact_map({{"note", "token=abc"}})
                      .at("note") == "token=REDACTED",
              "diag: redact_map redacts values too");
    }
    {
        // Report JSON: schema, kind, escaping, id extraction.
        BugReport r;
        r.id = "123-windows-1-abc";
        r.epoch_ms = 1700000000000LL;
        r.platform = "windows";
        r.app_version = "0.1.0";
        r.kind = BugReportKind::kCrash;
        r.title = "crash \"quoted\"\nnewline";
        r.detail = "back\\slash";
        r.log_tail = {"I/x: a", "E/y: b"};
        r.context = {{"grid", "agni"}};
        const std::string json = bug_report_json(r);
        check(json.find("\"schema\":1") != std::string::npos,
              "diag: JSON carries schema 1");
        check(json.find("\"kind\":\"CRASH\"") != std::string::npos,
              "diag: JSON carries kind CRASH");
        check(json.find("\\\"quoted\\\"") != std::string::npos,
              "diag: JSON escapes quotes");
        check(json.find("\\n") != std::string::npos,
              "diag: JSON escapes newline");
        check(bug_report_id_from_json(json) == "123-windows-1-abc",
              "diag: id round-trips through JSON");
        check(bug_report_id_from_json("not json").empty(),
              "diag: malformed JSON gives empty id");
        check(bug_report_id_from_json("{}").empty(),
              "diag: JSON without id gives empty id");
    }
    {
        // Reporter: capture redacts, context redacts, disable
        // queues nothing, restore dedupes, flush drops only on 2xx
        // and stops at the first failure, null HTTP keeps queued.
        bool fake_ok = true;
        int fake_posts = 0;
        HttpPostFn fake = [&](const std::string& url,
                              const std::string& body) {
            ++fake_posts;
            (void)url;
            (void)body;
            return fake_ok;
        };
        DiagnosticsReporter rep(fake, "https://example.invalid/report",
                                "windows", "0.1.0");
        LpLog::i("net", "login url has token=abc123");
        rep.set_context("grid", "agni");
        rep.set_context("password", "hunter2");
        const std::string id = rep.capture(
            BugReportKind::kError, "login failed: password=hunter2",
            "detail token=abc");
        check(!id.empty(), "diag: capture returns an id");
        check(rep.pending_count() == 1, "diag: capture queues one report");
        const std::string json = rep.report_json(id);
        check(json.find("abc123") == std::string::npos &&
                  json.find("hunter2") == std::string::npos,
              "diag: captured report carries no secret");
        check(json.find("REDACTED") != std::string::npos,
              "diag: captured report shows REDACTED");
        check(json.find("\"password\":\"REDACTED\"") != std::string::npos,
              "diag: context secret key redacted");
        check(json.find("\"grid\":\"agni\"") != std::string::npos,
              "diag: context grid kept");
        rep.set_enabled(false);
        check(rep.capture(BugReportKind::kManual, "off").empty(),
              "diag: disabled capture returns empty id");
        check(rep.pending_count() == 1,
              "diag: disabled capture queues nothing");
        rep.set_enabled(true);
        const std::vector<std::string> saved = rep.pending_json();
        rep.restore_pending(saved);
        check(rep.pending_count() == 1, "diag: restore dedupes by id");
        rep.restore_pending({"garbage"});
        check(rep.pending_count() == 1, "diag: restore skips malformed");
        const std::vector<std::string> sent = rep.flush();
        check(sent.size() == 1 && sent[0] == id,
              "diag: flush sends and returns the id");
        check(rep.pending_count() == 0, "diag: flush empties the queue");
        check(fake_posts == 1, "diag: flush posted once");
        // Failure keeps queued; a second failure stops the flush.
        const std::string id2 =
            rep.capture(BugReportKind::kError, "second");
        const std::string id3 =
            rep.capture(BugReportKind::kError, "third");
        fake_ok = false;
        check(rep.flush().empty(), "diag: failed flush sends nothing");
        check(rep.pending_count() == 2, "diag: failed flush keeps queued");
        fake_ok = true;
        check(rep.flush().size() == 2, "diag: retry flush sends both");
        (void)id2;
        (void)id3;
        // Null HTTP: capture works, flush never sends.
        DiagnosticsReporter nohttp(nullptr, "https://example.invalid/report",
                                   "windows", "0.1.0");
        check(!nohttp.capture(BugReportKind::kError, "x").empty(),
              "diag: null-HTTP capture still queues");
        check(nohttp.flush().empty() && nohttp.pending_count() == 1,
              "diag: null-HTTP flush keeps queued");
        LpLog::buffer().clear();
    }
    {
        // On-disk queue: save / load / remove, .json only.
        const std::string store_dir = (diag_tmp / "reports").string();
        check(save_report(store_dir, "1-windows-1-aaa",
                          "{\"id\":\"1-windows-1-aaa\"}"),
              "diag: save_report writes");
        check(save_report(store_dir, "2-windows-1-bbb",
                          "{\"id\":\"2-windows-1-bbb\"}"),
              "diag: save_report writes a second");
        {
            std::ofstream junk(store_dir + "/notes.txt");
            junk << "hi";
        }
        const std::vector<std::string> loaded =
            load_pending_reports(store_dir);
        check(loaded.size() == 2, "diag: load reads only .json files");
        check(bug_report_id_from_json(loaded[0]) == "1-windows-1-aaa",
              "diag: load order is capture order");
        check(remove_report(store_dir, "1-windows-1-aaa"),
              "diag: remove_report deletes");
        check(load_pending_reports(store_dir).size() == 1,
              "diag: one report left after remove");
        check(load_pending_reports((diag_tmp / "nope").string()).empty(),
              "diag: missing dir loads empty");
    }
    {
        // Crash marker: write, restore into a CRASH report from
        // the log-file tail, marker gone, second restore no-op.
        const std::string dir = (diag_tmp / "crash").string();
        std::filesystem::create_directories(dir);
        check(write_crash_marker(dir, "SIGSEGV"),
              "diag: crash marker writes");
        check(std::filesystem::exists(
                  std::filesystem::path(dir) / "crash-marker.txt"),
              "diag: marker file exists");
        DiagnosticsReporter rep(nullptr, "https://example.invalid/report",
                                "windows", "0.1.0");
        const std::string log_file = (diag_tmp / "log" / "test.log").string();
        check(restore_crash_marker(dir, log_file, rep),
              "diag: marker restores a CRASH report");
        check(rep.pending_count() == 1,
              "diag: restored CRASH report queued");
        check(!std::filesystem::exists(
                  std::filesystem::path(dir) / "crash-marker.txt"),
              "diag: marker removed after restore");
        const std::string json = rep.pending_json().front();
        check(json.find("\"kind\":\"CRASH\"") != std::string::npos,
              "diag: restored report is CRASH");
        check(json.find("SIGSEGV") != std::string::npos,
              "diag: restored report carries the signal");
        check(json.find("I/tag: hello") != std::string::npos,
              "diag: restored report carries the log-file tail");
        check(!restore_crash_marker(dir, log_file, rep),
              "diag: second restore is a no-op");
    }
    {
        // Concurrent logging caps at the buffer size, no crash.
        LogBuffer buf;
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t)
            threads.emplace_back([&buf, t] {
                for (int i = 0; i < 100; ++i)
                    buf.add("t" + std::to_string(t) + "-" +
                            std::to_string(i));
            });
        for (std::thread& th : threads) th.join();
        check(buf.size() == 300, "diag: concurrent adds cap at 300");
    }
    check(!default_report_dir().empty(), "diag: default report dir set");
    check(default_log_file().find("linkpoint-oculus.log") !=
              std::string::npos,
          "diag: default log file named");
    std::filesystem::remove_all(diag_tmp);

    std::printf("probe_harness: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
