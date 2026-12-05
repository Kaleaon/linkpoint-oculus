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
//     session-only critical record, controller refusal);
//   * the diagnostics auto-send toggle persists across runs
//     (default ON, exact "auto_send=0" only, malformed lines
//     ignored) and the persisted value gates capture();
//   * the M4 text chat / chat bubbles follow the log rules
//     (history cap + retention, local echo, unread badge, bubble
//     lifetime / anchor / visibility — no grid traffic, no text
//     entry);
//   * the M5 in-world object picking follows the picker rules
//     (ray/sphere hit, hover + press / release / click / context /
//     deselect on the aim ray — no OpenXR calls, no grid traffic,
//     no sit / pay execution);
//   * the M5 prim transform gizmo follows the gizmo rules
//     (handle geometry, grab / drag / release, translate /
//     rotate / scale with snapping — no OpenXR calls, no grid
//     traffic, no object-update execution);
//   * the M5 inventory browser follows the inventory rules
//     (tree walk + navigation, wear / attach / rez state — no
//     OpenXR calls, no grid traffic, no inventory execution).
//   * the M5 search / directory + landmarks follow the search
//     rules (ranked results, kind filter, result snapshot,
//     landmark store + teleport target — no OpenXR calls, no
//     grid traffic, no teleport execution).
//   * the M5 avatar appearance / wearables follow the
//     appearance rules (one wearable per slot, replace on
//     wear, outfit snapshots, bake-dirty flag — no OpenXR
//     calls, no grid traffic, no appearance execution).
//   * the M5 media on a prim / MOAP follows the media rules
//     (one URL per prim, play / pause / stop, volume, seek,
//     duration, loop wrap, end-of-media — no OpenXR calls,
//     no grid traffic, no media execution).
//   * the M6 comfort settings follow the comfort rules
//     (snap / smooth turn, snap angle steps, smooth /
//     teleport locomotion, seated / standing eye heights,
//     walk speed, movement vignette — no OpenXR calls, no
//     grid traffic, no rendering).
//   * the M6 comfort settings persist across runs
//     (DiagnosticsPrefs pattern: exact key=value lines,
//     malformed lines ignored, missing file means defaults,
//     setters gate every value, write-through on success —
//     no OpenXR calls, no grid traffic, no rendering).
//   * the M6 recenter / play-space calibration follows the
//     recenter rules (yaw offset makes the rig's forward the
//     headset's forward, floor offset from the tracked eye
//     height clamped to [-1, +1] m, identity before any
//     recenter, refusals leave the calibration untouched —
//     no OpenXR calls, no grid traffic, no rendering).
//   * the M6 boundary / guardian proximity follows the
//     boundary rules (play-space rectangle, signed distance
//     to the nearest edge, three-level proximity with
//     hysteresis so the warning does not flicker — no
//     OpenXR calls, no grid traffic, no rendering).
//   * the M6 in-VR text entry follows the keyboard rules
//     (fixed 5-row key map, one-shot shift, edit buffer
//     with a cap, submit / dismiss, posting the draft to
//     the chat log as a local echo — no OpenXR calls, no
//     grid traffic, no rendering).
//   * the M6 idle / auto-away follows the idle rules
//     (idle timer from the last controller input, away
//     after a configurable threshold, auto-away clears on
//     the next input, backwards clock refused — no OpenXR
//     calls, no grid traffic, no rendering).
//   * the M7 session resume / reconnect follows the
//     resume rules (backed-off retries, reconnecting vs
//     failed, the settings and roster surviving the drop,
//     stop cancelling a run in flight — the login replay
//     runs against the mock base library, no grid, no
//     network, no sockets).
//   * the M8 toast / notification queue follows the toast
//     rules (four kinds, 5 s default lifetime, a four-toast
//     cap with the oldest dropping, a repeated kind + text
//     refreshing the live toast instead of stacking, an
//     exclusive expiry boundary, backwards-clock refusal —
//     no OpenXR calls, no rendering, no grid traffic).
//   * the M9 in-VR chat panel follows the chat panel rules
//     (the chat log as rows on the M7.1 panel pattern, the
//     Type row opening the M6 keyboard, opening the panel
//     marking the log read, message rows read-only, labels
//     truncated to 80 characters — no OpenXR calls, no
//     rendering, no grid traffic).
//   * the M9 avatar details panel follows the details rules
//     (one nearby avatar as rows on the M7.1 panel pattern —
//     name, distance, speaking state, the local mute toggle,
//     Close — opened from a friends-panel click, surviving
//     the avatar leaving with the stored name and "—" live
//     rows, the mute toggle still working after a leave — no
//     OpenXR calls, no rendering, no grid traffic).
//   * the M9 mute / block panel follows the mute panel rules
//     (the local mute set as rows on the M7.1 panel pattern —
//     unmute per avatar, unmute-all, Close, name order, muted
//     avatars who left shown by id + " (left)", display cap
//     32 — no OpenXR calls, no rendering, no grid traffic;
//     grid-side block/mute waits on the lp_* presence
//     surface in linkpoint-base).
//   * the M9 typing indicator follows the typing rules
//     (the wearer's local typing state from the keyboard
//     draft, the per-avatar typing records with expiry and
//     a cap, the typing line for the mirror window — no
//     OpenXR calls, no rendering, no grid traffic; the
//     remote feed waits on the lp_* typing surface in
//     linkpoint-base).
//   * the M9 chat scope selector follows the scope rules
//     (nearby / whisper / shout on the M7.1 panel pattern,
//     the scope the next message goes to, the whisper
//     target from the roster in ground-plane nearest order,
//     ready_to_send() false for Whisper with no listed
//     target — no OpenXR calls, no rendering, no grid
//     traffic; sending with a scope waits on the lp_* chat
//     surface in linkpoint-base).
//   * the M9 gestures / emotes follow the gesture rules
//     (one gesture at a time, one-shot vs looping, start /
//     stop / tick over an absolute clock, replace stops the
//     old gesture first, backwards-clock refusal — no OpenXR
//     calls, no rendering, no grid traffic; sending a
//     gesture to the grid waits on the lp_* animation
//     surface in linkpoint-base).
//   * the M10 canned chat phrases follow the phrase rules
//     (eight fixed quick replies on the M7.1 panel pattern,
//     a click dropping the phrase into the M6 keyboard draft
//     with a space separator or posting it straight to the
//     M4 log as a local echo, the target switchable, the
//     draft cap and the log's backwards-clock refusal
//     honoured — no OpenXR calls, no rendering, no grid
//     traffic; sending to the grid waits on the lp_* chat
//     surface in linkpoint-base).
//   * the M10 session summary follows the summary rules
//     (end-of-session stats — in-world + total play time
//     from the M8.6 clock, messages sent / received, gestures
//     played, teleports — counted as the app forwards them,
//     the counts surviving the M4 log's cap / prune, history
//     navigation never counted as a teleport — no OpenXR
//     calls, no rendering, no grid traffic).
//   * the M10 name-tag display options follow the nametag
//     rules (show / hide name tags, the distance cutoff, the
//     speaking highlight, on the M4 roster, wired to the
//     M7.1 panel pattern — no OpenXR calls, no rendering, no
//     grid traffic; the Filament leg drawing the tags is
//     Windows-gated).
//   * the M11 squeeze+trigger input routing follows the
//     router rules (one decision per gesture by the aim
//     target latched at the squeeze press — object menu,
//     UI click, or teleport — no OpenXR calls, no grid
//     traffic, no rendering).
//     (the local mute set as rows on the M7.1 pattern —
//     unmute per avatar, unmute-all, Close — name order, a
//     muted avatar who left shown by id + " (left)", the
//     display cap, unmute-all covering the whole set — no
//     OpenXR calls, no rendering, no grid traffic).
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
#include <limits>
#include <map>
#include <string>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/diagnostics.h"
#include "linkpoint_oculus/diagnostics_prefs.h"
#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/tos_acceptance.h"
#include "linkpoint_oculus/xr_appearance.h"
#include "linkpoint_oculus/xr_app.h"
#include "linkpoint_oculus/xr_boundary.h"
#include "linkpoint_oculus/xr_comfort.h"
#include "linkpoint_oculus/xr_settings.h"
#include "linkpoint_oculus/xr_settings_panel.h"
#include "linkpoint_oculus/xr_teleport_panel.h"
#include "linkpoint_oculus/xr_session_resume.h"
#include "linkpoint_oculus/xr_logout.h"
#include "linkpoint_oculus/xr_onboarding.h"
#include "linkpoint_oculus/xr_radar.h"
#include "linkpoint_oculus/xr_context_menu.h"
#include "linkpoint_oculus/xr_avatar_details.h"
#include "linkpoint_oculus/xr_chat_panel.h"
#include "linkpoint_oculus/xr_friends_panel.h"
#include "linkpoint_oculus/xr_region_panel.h"
#include "linkpoint_oculus/xr_session_clock.h"
#include "linkpoint_oculus/xr_teleport_history.h"
#include "linkpoint_oculus/xr_toast.h"
#include "linkpoint_oculus/xr_media.h"
#include "linkpoint_oculus/xr_mute_panel.h"
#include "linkpoint_oculus/xr_gesture.h"
#include "linkpoint_oculus/xr_gesture_picker.h"
#include "linkpoint_oculus/xr_typing.h"
#include "linkpoint_oculus/xr_chat_scope.h"
#include "linkpoint_oculus/xr_voice_levels.h"
#include "linkpoint_oculus/xr_mic.h"
#include "linkpoint_oculus/xr_canned_phrases.h"
#include "linkpoint_oculus/xr_help_panel.h"
#include "linkpoint_oculus/xr_chat_filter.h"
#include "linkpoint_oculus/xr_session_summary.h"
#include "linkpoint_oculus/xr_nametag.h"
#include "linkpoint_oculus/xr_nametag_panel.h"
#include "linkpoint_oculus/xr_nametag_store.h"
#include "linkpoint_oculus/xr_panel_manager.h"
#include "linkpoint_oculus/xr_play_time_session.h"
#include "linkpoint_oculus/xr_router.h"
#include "linkpoint_oculus/xr_input.h"
#include "linkpoint_oculus/xr_math.h"
#include "linkpoint_oculus/xr_pick.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/xr_recenter.h"
#include "linkpoint_oculus/xr_frame_timing.h"
#include "linkpoint_oculus/xr_idle.h"
#include "linkpoint_oculus/xr_mirror_status.h"
#include "linkpoint_oculus/xr_rig.h"
#include "linkpoint_oculus/xr_chat.h"
#include "linkpoint_oculus/xr_gizmo.h"
#include "linkpoint_oculus/xr_inventory.h"
#include "linkpoint_oculus/xr_keyboard.h"
#include "linkpoint_oculus/xr_search.h"
#include "linkpoint_oculus/xr_social.h"
#include "linkpoint_oculus/xr_ui.h"
#include "linkpoint_oculus/xr_scene.h"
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

// Harness temp dirs used to be fixed names under the system temp
// dir, so two harness processes running at once (parallel ctest,
// a loop run overlapping a manual run) removed each other's files
// mid-test. Every temp dir is now suffixed with this process's id,
// so concurrent runs are isolated from each other.
long harness_pid() {
#ifdef _WIN32
    return static_cast<long>(_getpid());
#else
    return static_cast<long>(getpid());
#endif
}

std::filesystem::path unique_harness_dir(const char* base) {
    return std::filesystem::temp_directory_path() /
           (std::string(base) + "_" + std::to_string(harness_pid()));
}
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
    // --- M2 coloured scene, both eyes --------------------------------
    {
        // mat4: identity, composition, rotation, bad input.
        double ident[16] = {};
        ident[0] = ident[5] = ident[10] = ident[15] = 1.0;
        double trans[16], prod[16];
        check(mat4_translation(1.0, 2.0, 3.0, trans),
              "scene: translation matrix builds");
        check(mat4_multiply(ident, trans, prod) &&
                  near(prod[3], 1.0) && near(prod[7], 2.0) &&
                  near(prod[11], 3.0),
              "scene: identity * T == T");
        check(mat4_multiply(trans, ident, prod) &&
                  near(prod[3], 1.0) && near(prod[7], 2.0),
              "scene: T * identity == T");
        double trans2[16];
        check(mat4_translation(4.0, 5.0, 6.0, trans2) &&
                  mat4_multiply(trans, trans2, prod) && near(prod[3], 5.0) &&
                  near(prod[7], 7.0) && near(prod[11], 9.0),
              "scene: translations compose by addition");
        double rot[16];
        const double half_pi = 1.5707963267948966;
        check(mat4_rotation_z(half_pi, rot), "scene: Z rotation builds");
        double p[3] = {1.0, 0.0, 0.0};
        double rp[3];
        check(mat4_transform_point(rot, p, rp) && near(rp[0], 0.0) &&
                  near(rp[1], 1.0) && near(rp[2], 0.0),
              "scene: 90-degree Z rotation maps +X to +Y");
        check(mat4_transform_point(trans, p, rp) && near(rp[0], 2.0) &&
                  near(rp[1], 2.0) && near(rp[2], 3.0),
              "scene: translation moves the point");
        check(!mat4_multiply(nullptr, trans, prod),
              "scene: NULL matrix refused");
        double nanm[16] = {};
        nanm[0] = std::nan("");
        check(!mat4_multiply(nanm, trans, prod),
              "scene: NaN matrix refused");
        check(!mat4_rotation_z(std::nan(""), rot),
              "scene: NaN angle refused");
        // Clear colours: spike defaults valid and deliberately
        // different per eye; bad components refused.
        SceneConfig scene;
        check(valid_scene_config(scene), "scene: default config valid");
        check(valid_clear_color(scene.clear_left) &&
                  valid_clear_color(scene.clear_right),
              "scene: default clears valid");
        check(scene.clear_left.r != scene.clear_right.r ||
                  scene.clear_left.g != scene.clear_right.g ||
                  scene.clear_left.b != scene.clear_right.b,
              "scene: left and right clears differ (eye-swap visible)");
        ClearColor bad = scene.clear_left;
        bad.r = 1.5;
        check(!valid_clear_color(bad), "scene: clear r > 1 refused");
        bad = scene.clear_left;
        bad.a = -0.1;
        check(!valid_clear_color(bad), "scene: clear alpha < 0 refused");
        bad = scene.clear_left;
        bad.g = std::nan("");
        check(!valid_clear_color(bad), "scene: NaN clear refused");
        // Cube mesh: 8 corners, 36 indices, face normals unit and
        // outward, six distinct axis normals, bad sizes refused.
        CubeMesh mesh;
        check(build_cube_mesh(0.5, &mesh), "scene: cube mesh builds");
        check(mesh.valid && near(mesh.size, 0.5), "scene: cube size kept");
        bool corners_ok = true;
        for (int i = 0; i < 8; ++i)
            for (int j = 0; j < 3; ++j)
                corners_ok = corners_ok &&
                             std::fabs(mesh.vertices[i][j]) <= 0.25;
        check(corners_ok, "scene: cube corners within +/-0.25");
        bool indices_ok = true;
        for (int i = 0; i < 36; ++i)
            indices_ok = indices_ok && mesh.indices[i] < 8;
        check(indices_ok, "scene: all 36 indices reference 8 corners");
        bool normals_ok = true;
        int distinct = 0;
        for (int t = 0; t < 12; ++t) {
            const double* n = mesh.face_normals[t];
            const double len =
                std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (!near(len, 1.0)) normals_ok = false;
            // Face centre must sit along the normal (outward).
            const double* a = mesh.vertices[mesh.indices[t * 3 + 0]];
            const double* b = mesh.vertices[mesh.indices[t * 3 + 1]];
            const double* c = mesh.vertices[mesh.indices[t * 3 + 2]];
            const double centre[3] = {(a[0] + b[0] + c[0]) / 3.0,
                                      (a[1] + b[1] + c[1]) / 3.0,
                                      (a[2] + b[2] + c[2]) / 3.0};
            if (!(n[0] * centre[0] + n[1] * centre[1] + n[2] * centre[2] >
                  0.0))
                normals_ok = false;
            bool seen = false;
            for (int u = 0; u < t; ++u)
                seen = seen || (near3(mesh.face_normals[u], n[0], n[1], n[2]));
            if (!seen) ++distinct;
        }
        check(normals_ok, "scene: face normals unit and outward");
        check(distinct == 6, "scene: six distinct face normals");
        check(near3(mesh.face_normals[0], -1.0, 0.0, 0.0),
              "scene: triangle 0 normal is -X");
        check(near3(mesh.face_normals[2], 1.0, 0.0, 0.0),
              "scene: triangle 2 normal is +X");
        check(near3(mesh.face_normals[4], 0.0, -1.0, 0.0),
              "scene: triangle 4 normal is -Y");
        check(near3(mesh.face_normals[6], 0.0, 1.0, 0.0),
              "scene: triangle 6 normal is +Y");
        check(near3(mesh.face_normals[8], 0.0, 0.0, -1.0),
              "scene: triangle 8 normal is -Z");
        check(near3(mesh.face_normals[10], 0.0, 0.0, 1.0),
              "scene: triangle 10 normal is +Z");
        check(!build_cube_mesh(0.0, &mesh), "scene: zero-size cube refused");
        check(!build_cube_mesh(-1.0, &mesh),
              "scene: negative-size cube refused");
        check(!build_cube_mesh(std::nan(""), &mesh),
              "scene: NaN-size cube refused");
        check(!build_cube_mesh(0.5, nullptr),
              "scene: NULL mesh refused");
        CubeMesh big;
        check(build_cube_mesh(2.0, &big) &&
                  near(big.vertices[6][0], 1.0) &&
                  near(big.vertices[6][1], 1.0) &&
                  near(big.vertices[6][2], 1.0),
              "scene: size-2 cube corner is (1,1,1)");
        // Scene config validation: each field can break it.
        SceneConfig bad_scene = scene;
        bad_scene.cube_size = 0.0;
        check(!valid_scene_config(bad_scene),
              "scene: zero cube size refused");
        bad_scene = scene;
        bad_scene.spin_degrees_per_frame = -1.0;
        check(!valid_scene_config(bad_scene),
              "scene: negative spin refused");
        bad_scene = scene;
        bad_scene.cube_colour[0] = 1.5;
        check(!valid_scene_config(bad_scene),
              "scene: cube colour > 1 refused");
        bad_scene = scene;
        bad_scene.cube_centre[2] = std::nan("");
        check(!valid_scene_config(bad_scene),
              "scene: NaN cube centre refused");
        bad_scene = scene;
        bad_scene.clear_right.a = 2.0;
        check(!valid_scene_config(bad_scene),
              "scene: clear alpha > 1 refused");
        // Model matrix: frame 0 is translation only; frame 90 is a
        // 90-degree yaw about world Z; frame 360 is a full turn;
        // spin 0 freezes the cube.
        double model[16];
        check(cube_model_matrix(scene, 0, model),
              "scene: frame-0 model builds");
        const double corner[3] = {0.25, 0.25, 0.25};
        double moved[3];
        check(mat4_transform_point(model, corner, moved) &&
                  near3(moved, 1.75, 0.25, 1.95),
              "scene: frame 0 puts the corner at (1.75,0.25,1.95)");
        check(cube_model_matrix(scene, 90, model),
              "scene: frame-90 model builds");
        check(mat4_transform_point(model, corner, moved) &&
                  near3(moved, 1.25, 0.25, 1.95),
              "scene: frame 90 yaws the corner to (1.25,0.25,1.95)");
        double model0[16], model360[16];
        check(cube_model_matrix(scene, 0, model0) &&
                  cube_model_matrix(scene, 360, model360),
              "scene: frame 0 and 360 models build");
        bool same = true;
        for (int i = 0; i < 16; ++i)
            same = same && near(model0[i], model360[i]);
        check(same, "scene: frame 360 is a full turn back to frame 0");
        SceneConfig still = scene;
        still.spin_degrees_per_frame = 0.0;
        double m100[16];
        check(cube_model_matrix(still, 100, m100),
              "scene: frozen model builds");
        same = true;
        for (int i = 0; i < 16; ++i) same = same && near(model0[i], m100[i]);
        check(same, "scene: spin 0 freezes the cube");
        check(!cube_model_matrix(bad_scene, 0, model),
              "scene: model refused for an invalid config");
        // Per-eye scene: view-projection from the EyeFrame, clear
        // per eye, cube centre on the centre ray with stereo
        // parallax between the eyes.
        const double a45 = 0.7853981633974483;
        const Fov fov45{-a45, a45, a45, -a45};
        const double identity[4] = {0.0, 0.0, 0.0, 1.0};
        const double left_pos[3] = {0.0, -0.032, 1.7};
        const double right_pos[3] = {0.0, 0.032, 1.7};
        EyeFrame left_frame, right_frame;
        check(build_eye_frame(left_pos, identity, fov45, 0.1, 100.0,
                              &left_frame),
              "scene: left eye frame builds");
        check(build_eye_frame(right_pos, identity, fov45, 0.1, 100.0,
                              &right_frame),
              "scene: right eye frame builds");
        EyeScene left_scene, right_scene;
        check(build_eye_scene(left_frame, 0, scene, 0, &left_scene),
              "scene: left eye scene builds");
        check(left_scene.valid && left_scene.eye == 0,
              "scene: left eye scene valid, eye 0");
        check(near(left_scene.clear.r, scene.clear_left.r) &&
                  near(left_scene.clear.g, scene.clear_left.g) &&
                  near(left_scene.clear.b, scene.clear_left.b),
              "scene: left eye gets the teal clear");
        check(build_eye_scene(right_frame, 1, scene, 0, &right_scene),
              "scene: right eye scene builds");
        check(near(right_scene.clear.r, scene.clear_right.r),
              "scene: right eye gets the amber clear");
        check(near3(right_scene.cube.colour, 0.9, 0.45, 0.1),
              "scene: cube colour is the flat orange");
        // Cube centre through each eye's view-projection: NDC x is
        // +0.032/1.5 left, -0.032/1.5 right, y is 0, depth in range.
        double mvp[16], ndc[3];
        check(mat4_multiply(left_scene.view_projection,
                            left_scene.cube.model, mvp),
              "scene: left MVP composes");
        const double origin[3] = {0.0, 0.0, 0.0};
        check(project(mvp, origin[0], origin[1], origin[2], ndc),
              "scene: cube centre projects through the left MVP");
        check(near(ndc[0], 0.032 / 1.5) && near(ndc[1], 0.0) &&
                  ndc[2] > -1.0 && ndc[2] < 1.0,
              "scene: left cube centre is NDC (+0.0213, 0)");
        check(mat4_multiply(right_scene.view_projection,
                            right_scene.cube.model, mvp),
              "scene: right MVP composes");
        check(project(mvp, origin[0], origin[1], origin[2], ndc),
              "scene: cube centre projects through the right MVP");
        check(near(ndc[0], -0.032 / 1.5) && near(ndc[1], 0.0),
              "scene: right cube centre is NDC (-0.0213, 0)");
        // A cube corner through the left MVP lands where the
        // view-space math says it should.
        check(mat4_multiply(left_scene.view_projection,
                            left_scene.cube.model, mvp),
              "scene: left MVP recomposes for the corner");
        check(project(mvp, corner[0], corner[1], corner[2], ndc),
              "scene: cube corner projects through the left MVP");
        check(near(ndc[0], 0.282 / 1.75) && near(ndc[1], 0.25 / 1.75),
              "scene: left corner is NDC (0.1611, 0.1429)");
        // Bad input is refused, never half-built.
        EyeScene bad_scene_out;
        check(!build_eye_scene(left_frame, 2, scene, 0, &bad_scene_out),
              "scene: bad eye refused");
        check(!bad_scene_out.valid,
              "scene: refused eye scene is not valid");
        EyeFrame invalid_frame;
        check(!build_eye_scene(invalid_frame, 0, scene, 0, &bad_scene_out),
              "scene: invalid eye frame refused");
        check(!build_eye_scene(left_frame, 0, bad_scene, 0, &bad_scene_out),
              "scene: invalid config refused");
        check(!build_eye_scene(left_frame, 0, scene, 0, nullptr),
              "scene: NULL eye scene refused");
        // RecordingRenderer: the begin -> draw -> end contract,
        // enforced; out-of-order calls change nothing.
        {
            RecordingRenderer rec;
            check(!rec.draw_cube(model0, scene.cube_colour),
                  "scene: draw before begin refused");
            check(!rec.end_eye(), "scene: end before begin refused");
            check(rec.eyes().empty(),
                  "scene: refused calls record nothing");
            check(!rec.begin_eye(2, scene.clear_left),
                  "scene: bad eye refused in begin");
            ClearColor bad_clear = scene.clear_left;
            bad_clear.r = 2.0;
            check(!rec.begin_eye(0, bad_clear),
                  "scene: bad clear refused in begin");
            check(rec.begin_eye(0, scene.clear_left),
                  "scene: begin left eye");
            check(!rec.begin_eye(1, scene.clear_right),
                  "scene: second begin refused while open");
            check(rec.draw_cube(model0, scene.cube_colour),
                  "scene: draw inside the eye");
            check(!rec.draw_cube(nullptr, scene.cube_colour),
                  "scene: NULL model refused in draw");
            double bad_colour[3] = {0.9, 0.45, 1.5};
            check(!rec.draw_cube(model0, bad_colour),
                  "scene: out-of-range colour refused in draw");
            check(rec.end_eye(), "scene: end eye");
            check(rec.eyes().size() == 1 && rec.eyes()[0].eye == 0 &&
                      rec.eyes()[0].cubes.size() == 1,
                  "scene: one eye recorded with one cube");
            check(!rec.last_error().empty(),
                  "scene: last_error records the refusal");
            rec.reset();
            check(rec.eyes().empty(), "scene: reset clears the record");
        }
        // render_stereo_frame: both eyes, in order, one cube each,
        // driven by the FrameLoop's render leg.
        {
            RecordingRenderer rec;
            check(render_stereo_frame(&rec, left_frame, right_frame, scene,
                                      0),
                  "scene: stereo frame renders");
            check(rec.eyes().size() == 2, "scene: two eyes rendered");
            check(rec.eyes()[0].eye == 0 && rec.eyes()[1].eye == 1,
                  "scene: eyes render left then right");
            check(near(rec.eyes()[0].clear.r, scene.clear_left.r) &&
                      near(rec.eyes()[1].clear.r, scene.clear_right.r),
                  "scene: each eye keeps its own clear");
            check(rec.eyes()[0].cubes.size() == 1 &&
                      rec.eyes()[1].cubes.size() == 1,
                  "scene: one cube per eye");
            bool models_same = true;
            for (int i = 0; i < 16; ++i)
                models_same = models_same &&
                              near(rec.eyes()[0].cubes[0].model[i],
                                   rec.eyes()[1].cubes[0].model[i]);
            check(models_same,
                  "scene: both eyes share the frame's cube model");
            check(!render_stereo_frame(nullptr, left_frame, right_frame,
                                       scene, 0),
                  "scene: NULL renderer refused");
            check(!render_stereo_frame(&rec, invalid_frame, right_frame,
                                       scene, 0),
                  "scene: invalid left frame refused");
            check(!render_stereo_frame(&rec, left_frame, right_frame,
                                       bad_scene, 0),
                  "scene: invalid config refused");
            // A later frame spins the cube: frame 1 != frame 0.
            RecordingRenderer rec1;
            check(render_stereo_frame(&rec1, left_frame, right_frame, scene,
                                      1),
                  "scene: frame 1 renders");
            bool models_differ = false;
            for (int i = 0; i < 16; ++i)
                models_differ = models_differ ||
                                !near(rec.eyes()[0].cubes[0].model[i],
                                      rec1.eyes()[0].cubes[0].model[i]);
            check(models_differ,
                  "scene: frame 1 spins the cube from frame 0");
            // Full frame through the FrameLoop: render happens at
            // IMAGE_READY, between wait and release.
            FrameLoop loop;
            RecordingRenderer frame_rec;
            check(loop.begin_frame() && loop.acquire_image() &&
                      loop.wait_image(),
                  "scene: frame reaches IMAGE_READY");
            check(loop.state() == FrameState::kImageReady,
                  "scene: state is IMAGE_READY at render time");
            check(render_stereo_frame(&frame_rec, left_frame, right_frame,
                                      scene, loop.frame_index()),
                  "scene: stereo frame renders inside the loop");
            check(frame_rec.eyes().size() == 2,
                  "scene: loop frame rendered both eyes");
            check(loop.release_image() && loop.end_frame(),
                  "scene: loop frame completes after render");
            check(loop.frame_index() == 1,
                  "scene: loop counted the rendered frame");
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
            unique_harness_dir("lpoculus_tos_harness");
        check(tos_tmp.filename().string().find(
                  std::to_string(harness_pid())) != std::string::npos,
              "tos: temp dir carries this pid");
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
        unique_harness_dir("lpoculus_diag_harness");
    check(diag_tmp.filename().string().find(
              std::to_string(harness_pid())) != std::string::npos,
          "diag: temp dir carries this pid");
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
    {
        // Diagnostics prefs: the persisted auto-send toggle.
        // In-memory: default ON (Joe's order), set flips it.
        {
            DiagnosticsPrefs prefs("");
            check(prefs.auto_send(), "prefs: default ON");
            prefs.set_auto_send(false);
            check(!prefs.auto_send(), "prefs: set off");
            prefs.set_auto_send(true);
            check(prefs.auto_send(), "prefs: set on again");
        }
        // File round-trip: fresh file starts ON, off survives a
        // reload, on survives a reload, the file holds one line.
        const std::string prefs_file =
            (diag_tmp / "diagnostics_prefs.txt").string();
        {
            DiagnosticsPrefs prefs(prefs_file);
            check(prefs.auto_send(), "prefs file: starts ON");
            prefs.set_auto_send(false);
            check(std::filesystem::exists(prefs_file),
                  "prefs file: written on set");
        }
        {
            DiagnosticsPrefs reloaded(prefs_file);
            check(!reloaded.auto_send(), "prefs file: off survives reload");
            reloaded.set_auto_send(true);
        }
        {
            DiagnosticsPrefs reloaded(prefs_file);
            check(reloaded.auto_send(), "prefs file: on survives reload");
        }
        {
            // Malformed lines must never flip the toggle: only the
            // exact "auto_send=0" disables, only "auto_send=1"
            // enables, unknown keys are ignored.
            std::ofstream junk(prefs_file, std::ios::trunc);
            junk << "garbage-line-without-equals\n";
            junk << "auto_send=yes\n";
            junk << "auto_send=0 \n";  // trailing space is not "0"
            junk << "other_key=0\n";
            junk.close();
            DiagnosticsPrefs reloaded(prefs_file);
            check(reloaded.auto_send(),
                  "prefs file: junk lines leave ON alone");
        }
        {
            std::ofstream junk(prefs_file, std::ios::trunc);
            junk << "auto_send=yes\n";
            junk << "auto_send=0\n";
            junk << "auto_send=1 \n";  // trailing space is not "1"
            junk.close();
            DiagnosticsPrefs reloaded(prefs_file);
            check(!reloaded.auto_send(),
                  "prefs file: exact 0 disables through junk");
        }
        {
            // The persisted value is what main() applies to the
            // reporter: off means capture() queues nothing, on
            // means it queues — the launch path honours the toggle.
            HttpPostFn fake = [](const std::string&,
                                 const std::string&) { return true; };
            DiagnosticsPrefs prefs(prefs_file);  // currently off
            DiagnosticsReporter rep(fake,
                                    "https://example.invalid/report",
                                    "windows", "0.1.0");
            rep.set_enabled(prefs.auto_send());
            check(rep.capture(BugReportKind::kManual, "x").empty() &&
                      rep.pending_count() == 0,
                  "prefs: persisted off gates capture");
            prefs.set_auto_send(true);
            rep.set_enabled(prefs.auto_send());
            check(!rep.capture(BugReportKind::kManual, "x").empty() &&
                      rep.pending_count() == 1,
                  "prefs: persisted on lets capture queue");
        }
        check(!DiagnosticsPrefs::default_diagnostics_prefs_path().empty(),
              "prefs: default path set");
        check(DiagnosticsPrefs::default_diagnostics_prefs_path().find(
                  "diagnostics_prefs.txt") != std::string::npos,
              "prefs: default path named");
    }
    // --- M3 Touch input seam ---------------------------------------
    {
        // A valid controller state: tracked pose, centred stick,
        // released trigger/squeeze, no buttons.
        auto valid_state = [](int hand) {
            (void)hand;
            ControllerState s{};
            s.pose.position[0] = 0.2;
            s.pose.position[1] = -0.1;
            s.pose.position[2] = 1.5;
            s.pose.orientation[3] = 1.0;
            s.pose.position_valid = true;
            s.pose.orientation_valid = true;
            s.pose.position_tracked = true;
            s.pose.orientation_tracked = true;
            return s;
        };
        check(valid_controller_state(kLeftHand, valid_state(kLeftHand)),
              "input: default left state valid");
        check(valid_controller_state(kRightHand, valid_state(kRightHand)),
              "input: default right state valid");
        {
            ControllerState bad = valid_state(kLeftHand);
            bad.thumbstick_x = std::nan("");
            check(!valid_controller_state(kLeftHand, bad),
                  "input: NaN stick refused");
            bad = valid_state(kLeftHand);
            bad.thumbstick_y = 1.01;
            check(!valid_controller_state(kLeftHand, bad),
                  "input: stick past 1 refused");
            bad = valid_state(kLeftHand);
            bad.trigger = 1.01;
            check(!valid_controller_state(kLeftHand, bad),
                  "input: trigger past 1 refused");
            bad = valid_state(kLeftHand);
            bad.squeeze = -0.01;
            check(!valid_controller_state(kLeftHand, bad),
                  "input: squeeze below 0 refused");
            bad = valid_state(kLeftHand);
            bad.buttons_down = kButtonA;  // A lives on the right hand
            check(!valid_controller_state(kLeftHand, bad),
                  "input: A on the left hand refused");
            bad = valid_state(kRightHand);
            bad.buttons_down = kButtonX;  // X lives on the left hand
            check(!valid_controller_state(kRightHand, bad),
                  "input: X on the right hand refused");
            check(!valid_controller_state(2, valid_state(kLeftHand)),
                  "input: bad hand refused");
            bad = valid_state(kLeftHand);
            bad.pose.position_tracked = true;
            bad.pose.position_valid = false;  // tracked without valid
            check(!valid_controller_state(kLeftHand, bad),
                  "input: tracked-without-valid pose refused");
            bad = valid_state(kLeftHand);
            bad.pose.position[0] = std::nan("");
            check(!valid_controller_state(kLeftHand, bad),
                  "input: NaN pose refused");
        }
        // Radial deadzone: below it reads zero, above it rescales
        // so full deflection still reads 1, direction preserved.
        {
            double out[2];
            check(apply_deadzone(0.0, 0.0, 0.15, out) && out[0] == 0.0 &&
                      out[1] == 0.0,
                  "input: deadzone centres the stick");
            check(apply_deadzone(0.1, 0.0, 0.15, out) && out[0] == 0.0,
                  "input: deadzone swallows 0.10");
            check(apply_deadzone(0.2, 0.0, 0.15, out) &&
                      near(out[0], (0.2 - 0.15) / 0.85) && out[1] == 0.0,
                  "input: deadzone rescales 0.20");
            check(apply_deadzone(1.0, 0.0, 0.15, out) && near(out[0], 1.0),
                  "input: deadzone keeps full deflection at 1");
            check(apply_deadzone(0.0, 1.0, 0.15, out) && near(out[1], 1.0),
                  "input: deadzone keeps full forward at 1");
            check(apply_deadzone(0.5, 0.5, 0.15, out) &&
                      near(out[0], out[1]) &&
                      near(std::hypot(out[0], out[1]),
                           (std::hypot(0.5, 0.5) - 0.15) / 0.85),
                  "input: deadzone keeps diagonal direction");
            check(apply_deadzone(0.5, 0.0, 0.0, out) && near(out[0], 0.5),
                  "input: zero deadzone passes through");
            check(!apply_deadzone(0.5, 0.0, 0.9, out),
                  "input: deadzone 0.9 refused");
            check(!apply_deadzone(0.5, 0.0, -0.1, out),
                  "input: negative deadzone refused");
            check(!apply_deadzone(std::nan(""), 0.0, 0.15, out),
                  "input: NaN stick refused by deadzone");
            check(!apply_deadzone(0.5, 0.0, 0.15, nullptr),
                  "input: NULL deadzone out refused");
        }
        // Aim ray: identity looks along +X, a 90-degree yaw about Z
        // looks along +Y; an invalid pose gives no ray at all.
        {
            ControllerPose pose{};
            pose.position[0] = 1.0;
            pose.position[1] = 2.0;
            pose.position[2] = 3.0;
            pose.orientation[3] = 1.0;
            pose.position_valid = true;
            pose.orientation_valid = true;
            double origin[3], dir[3];
            check(aim_ray(pose, origin, dir) &&
                      near3(origin, 1.0, 2.0, 3.0) && near3(dir, 1.0, 0.0, 0.0),
                  "input: identity aim ray is +X from the position");
            const double s = std::sqrt(2.0) / 2.0;
            pose.orientation[2] = s;
            pose.orientation[3] = s;  // 90-degree yaw about Z
            check(aim_ray(pose, origin, dir) && near3(dir, 0.0, 1.0, 0.0),
                  "input: yawed aim ray is +Y");
            pose.orientation[2] = 0.0;
            pose.orientation[3] = 1.0;
            pose.position_valid = false;
            check(!aim_ray(pose, origin, dir),
                  "input: position-invalid pose gives no ray");
            pose.position_valid = true;
            pose.orientation_valid = false;
            check(!aim_ray(pose, origin, dir),
                  "input: orientation-invalid pose gives no ray");
            pose.orientation_valid = true;
            check(!aim_ray(pose, nullptr, dir),
                  "input: NULL aim-ray origin refused");
            check(!aim_ray(pose, origin, nullptr),
                  "input: NULL aim-ray direction refused");
        }
        // Input config: the defaults are valid, the edges are not.
        {
            InputConfig cfg;
            check(valid_input_config(cfg), "input: default config valid");
            cfg.deadzone = 0.9;
            check(!valid_input_config(cfg), "input: deadzone 0.9 refused");
            cfg = InputConfig();
            cfg.snap_turn_degrees = 0.0;
            check(!valid_input_config(cfg), "input: zero snap turn refused");
            cfg = InputConfig();
            cfg.snap_turn_degrees = 181.0;
            check(!valid_input_config(cfg), "input: snap turn past 180 refused");
            cfg = InputConfig();
            cfg.snap_turn_threshold = 0.0;
            check(!valid_input_config(cfg), "input: zero snap threshold refused");
            cfg = InputConfig();
            cfg.teleport_squeeze_threshold = 1.01;
            check(!valid_input_config(cfg), "input: teleport threshold past 1 refused");
        }
        // Session ordering: begin -> each hand once -> end, or abort.
        {
            InputSession session;
            check(std::strcmp(InputSession::state_name(InputState::kIdle),
                              "IDLE") == 0,
                  "input: IDLE names itself");
            check(std::strcmp(InputSession::state_name(InputState::kSyncing),
                              "SYNCING") == 0,
                  "input: SYNCING names itself");
            check(!session.update_controller(kLeftHand, valid_state(kLeftHand)),
                  "input: update before begin refused");
            check(!session.end_frame(), "input: end before begin refused");
            check(!session.abort_frame(), "input: abort with no frame refused");
            check(session.begin_frame(), "input: begin works");
            check(!session.begin_frame(), "input: begin twice refused");
            check(!session.update_controller(2, valid_state(kLeftHand)),
                  "input: bad hand update refused");
            check(session.update_controller(kLeftHand, valid_state(kLeftHand)),
                  "input: left update works");
            check(!session.update_controller(kLeftHand, valid_state(kLeftHand)),
                  "input: same hand twice refused");
            check(!session.end_frame(),
                  "input: end before both hands refused");
            check(session.abort_frame(), "input: abort works");
            check(session.state() == InputState::kIdle,
                  "input: abort returns to IDLE");
            check(session.frame_index() == 0,
                  "input: aborted frame not counted");
            check(session.begin_frame(), "input: begin after abort works");
            check(session.update_controller(kLeftHand, valid_state(kLeftHand)),
                  "input: left update after abort works");
            check(session.update_controller(kRightHand, valid_state(kRightHand)),
                  "input: right update after abort works");
            check(session.end_frame(), "input: end after abort works");
            check(session.frame_index() == 1, "input: one frame counted");
            // A bad config refuses to begin at all.
            InputConfig bad_cfg;
            bad_cfg.deadzone = 0.95;
            InputSession bad_session(bad_cfg);
            check(!bad_session.begin_frame(),
                  "input: invalid config refuses begin");
        }
        // Edges, locomotion, snap turn, teleport — a run of frames.
        {
            InputSession session;
            auto run_frame = [&session, &valid_state](const ControllerState& left,
                                                      const ControllerState& right) {
                return session.begin_frame() &&
                       session.update_controller(kLeftHand, left) &&
                       session.update_controller(kRightHand, right) &&
                       session.end_frame();
            };
            ControllerState left = valid_state(kLeftHand);
            ControllerState right = valid_state(kRightHand);
            check(run_frame(left, right), "input: neutral frame runs");
            check(session.controller(kLeftHand).pressed == 0 &&
                      session.controller(kLeftHand).released == 0,
                  "input: first frame has no edges");
            check(session.locomotion().move_forward == 0.0 &&
                      session.locomotion().snap_turn_steps == 0 &&
                      !session.locomotion().teleport_armed &&
                      !session.locomotion().teleport_fired,
                  "input: neutral frame has zero intent");
            check(session.controller(2).pressed == 0 &&
                      session.controller(2).raw.buttons_down == 0,
                  "input: bad hand reads the default state");
            // Left stick forward + A pressed on the right.
            left.thumbstick_y = 1.0;
            right.buttons_down = kButtonA;
            check(run_frame(left, right), "input: move + A frame runs");
            check(near(session.locomotion().move_forward, 1.0) &&
                      near(session.locomotion().move_strafe, 0.0),
                  "input: left stick forward moves forward");
            check(session.controller(kRightHand).pressed == kButtonA &&
                      session.controller(kRightHand).raw.buttons_down == kButtonA,
                  "input: A press edges on the frame it lands");
            check(session.controller(kLeftHand).pressed == 0,
                  "input: left hand unaffected by A");
            // Held: no new edge, button still down.
            check(run_frame(left, right), "input: held frame runs");
            check(session.controller(kRightHand).pressed == 0 &&
                      session.controller(kRightHand).released == 0 &&
                      session.controller(kRightHand).raw.buttons_down == kButtonA,
                  "input: held A edges nothing");
            // Released: released edge only.
            right.buttons_down = 0;
            check(run_frame(left, right), "input: release frame runs");
            check(session.controller(kRightHand).pressed == 0 &&
                      session.controller(kRightHand).released == kButtonA,
                  "input: A release edges on the frame it lands");
            // Deadzoned stick moves nothing.
            left.thumbstick_y = 0.1;
            check(run_frame(left, right), "input: deadzoned frame runs");
            check(session.locomotion().move_forward == 0.0,
                  "input: deadzoned stick moves nothing");
            // Strafe: left stick right moves right.
            left.thumbstick_x = 1.0;
            left.thumbstick_y = 0.0;
            check(run_frame(left, right), "input: strafe frame runs");
            check(near(session.locomotion().move_strafe, 1.0) &&
                      near(session.locomotion().move_forward, 0.0),
                  "input: left stick right strafes right");
            left.thumbstick_x = 0.0;
            // Snap turn: fresh push right turns +45; holding does
            // not repeat; neutral re-arms; pushing left turns -45.
            right.thumbstick_x = 0.8;
            check(run_frame(left, right), "input: snap-right frame runs");
            check(session.locomotion().snap_turn_steps == 1 &&
                      near(session.locomotion().snap_turn_degrees, 45.0),
                  "input: right stick snap-turns +45");
            check(run_frame(left, right), "input: held snap frame runs");
            check(session.locomotion().snap_turn_steps == 0,
                  "input: held stick does not re-snap");
            right.thumbstick_x = -0.8;  // swung across without neutral
            check(run_frame(left, right), "input: swung snap frame runs");
            check(session.locomotion().snap_turn_steps == 0,
                  "input: swing across without neutral does not snap");
            right.thumbstick_x = 0.0;
            check(run_frame(left, right), "input: snap neutral frame runs");
            check(session.locomotion().snap_turn_steps == 0,
                  "input: neutral re-arms the snap turn");
            right.thumbstick_x = -0.8;
            check(run_frame(left, right), "input: snap-left frame runs");
            check(session.locomotion().snap_turn_steps == -1 &&
                      near(session.locomotion().snap_turn_degrees, -45.0),
                  "input: left stick snap-turns -45");
            right.thumbstick_x = 0.0;
            right.thumbstick_y = 0.0;
            // Below the snap threshold: no turn at all.
            right.thumbstick_x = 0.5;
            check(run_frame(left, right), "input: sub-threshold frame runs");
            check(session.locomotion().snap_turn_steps == 0,
                  "input: sub-threshold stick never snap-turns");
            right.thumbstick_x = 0.0;
            // Teleport: squeeze arms, trigger press fires; a held
            // trigger does not re-fire; a loose grip never fires.
            right.squeeze = 0.6;
            right.buttons_down = kButtonTrigger;
            check(run_frame(left, right), "input: teleport frame runs");
            check(session.locomotion().teleport_armed &&
                      session.locomotion().teleport_fired,
                  "input: squeezed trigger press fires teleport");
            check(run_frame(left, right), "input: held teleport frame runs");
            check(session.locomotion().teleport_armed &&
                      !session.locomotion().teleport_fired,
                  "input: held trigger does not re-fire teleport");
            right.buttons_down = 0;
            check(run_frame(left, right), "input: teleport release runs");
            right.squeeze = 0.4;  // below the 0.5 arm threshold
            right.buttons_down = kButtonTrigger;
            check(run_frame(left, right), "input: loose-grip frame runs");
            check(!session.locomotion().teleport_armed &&
                      !session.locomotion().teleport_fired,
                  "input: loose grip never fires teleport");
            check(session.frame_index() == 16,
                  "input: sixteen frames counted");
        }
    }
    // --- M3 avatar rig: locomotion intent -> feet + yaw + head pose.
    {
        // Config validation.
        check(valid_rig_config(RigConfig()), "rig: default config valid");
        RigConfig cfg;
        cfg.walk_speed_mps = 0.0;
        check(!valid_rig_config(cfg), "rig: zero walk speed refused");
        cfg = RigConfig();
        cfg.walk_speed_mps = 21.0;
        check(!valid_rig_config(cfg), "rig: walk speed past 20 refused");
        cfg = RigConfig();
        cfg.eye_height_m = 0.0;
        check(!valid_rig_config(cfg), "rig: zero eye height refused");
        cfg = RigConfig();
        cfg.eye_height_m = 3.1;
        check(!valid_rig_config(cfg), "rig: eye height past 3 refused");
        cfg = RigConfig();
        cfg.max_dt_s = 0.0;
        check(!valid_rig_config(cfg), "rig: zero max dt refused");
        cfg = RigConfig();
        cfg.ground_z_m = std::nan("");
        check(!valid_rig_config(cfg), "rig: NaN ground refused");

        // Defaults + reset.
        AvatarRig rig;
        check(near3(rig.feet(), 0.0, 0.0, 0.0) && near(rig.yaw_degrees(), 0.0),
              "rig: default feet at origin, yaw 0");
        double hp[3], hq[4];
        check(rig.head_pose(hp, hq) && near3(hp, 0.0, 0.0, 1.6) &&
                  near(hq[0], 0.0) && near(hq[1], 0.0) && near(hq[2], 0.0) &&
                  near(hq[3], 1.0),
              "rig: default head pose is eye height, identity quat");
        const double start[3] = {10.0, -5.0, 0.0};
        check(rig.reset(start, 450.0) && near3(rig.feet(), 10.0, -5.0, 0.0) &&
                  near(rig.yaw_degrees(), 90.0),
              "rig: reset normalises yaw 450 to 90");
        check(!rig.reset(nullptr, 0.0) && near3(rig.feet(), 10.0, -5.0, 0.0),
              "rig: NULL reset refused, feet unchanged");
        const double nan_feet[3] = {std::nan(""), 0.0, 0.0};
        check(!rig.reset(nan_feet, 0.0) && near3(rig.feet(), 10.0, -5.0, 0.0),
              "rig: NaN reset refused, feet unchanged");
        RigConfig bad_cfg;
        bad_cfg.walk_speed_mps = 0.0;
        AvatarRig bad_rig(bad_cfg);
        check(!bad_rig.reset(start, 0.0) && !bad_rig.head_pose(hp, hq) &&
                  !bad_rig.last_error().empty(),
              "rig: bad config refuses reset and head pose");

        // Smooth move, one fresh rig per direction so each
        // expectation is absolute.
        auto moved_rig = [](double yaw, double fwd, double strafe,
                            double dt) {
            // max_dt_s raised for the test so a 1 s step is not
            // clamped; the clamp itself is tested separately below.
            RigConfig rc;
            rc.max_dt_s = 1.0;
            AvatarRig r(rc);
            const double origin[3] = {0.0, 0.0, 0.0};
            r.reset(origin, yaw);
            LocomotionIntent intent;
            intent.move_forward = fwd;
            intent.move_strafe = strafe;
            r.apply_intent(intent, dt, nullptr);
            return r;
        };
        check(near3(moved_rig(0.0, 1.0, 0.0, 1.0).feet(), 3.0, 0.0, 0.0),
              "rig: forward at yaw 0 moves +X at walk speed");
        check(near3(moved_rig(0.0, 0.0, 1.0, 1.0).feet(), 0.0, 3.0, 0.0),
              "rig: strafe at yaw 0 moves +Y (seam right)");
        check(near3(moved_rig(90.0, 1.0, 0.0, 1.0).feet(), 0.0, 3.0, 0.0),
              "rig: forward at yaw 90 moves +Y");
        check(near3(moved_rig(90.0, 0.0, 1.0, 1.0).feet(), -3.0, 0.0, 0.0),
              "rig: strafe at yaw 90 moves -X");
        check(near3(moved_rig(0.0, 1.0, 1.0, 1.0).feet(), 3.0, 3.0, 0.0),
              "rig: diagonal stick moves on both axes");
        check(near3(moved_rig(0.0, 0.5, 0.0, 1.0).feet(), 1.5, 0.0, 0.0),
              "rig: half stick for 1 s moves half a speed-second");
        {
            // Default config: a 10 s stalled frame still moves at
            // most max_dt_s (0.25 s) of walk speed.
            AvatarRig r;
            const double origin[3] = {0.0, 0.0, 0.0};
            check(r.reset(origin, 0.0), "rig: clamp setup resets");
            LocomotionIntent intent;
            intent.move_forward = 1.0;
            check(r.apply_intent(intent, 10.0, nullptr) &&
                      near3(r.feet(), 0.75, 0.0, 0.0),
                  "rig: stalled-frame dt clamps to max_dt_s");
        }
        check(moved_rig(0.0, 1.0, 0.0, 1.0).frames_applied() == 1,
              "rig: one applied frame counted");

        // Refusals leave the rig untouched.
        {
            AvatarRig r;
            const double origin[3] = {1.0, 2.0, 0.0};
            check(r.reset(origin, 30.0), "rig: refusal setup resets");
            LocomotionIntent intent;
            intent.move_forward = 1.0;
            check(!r.apply_intent(intent, 0.0, nullptr) &&
                      near3(r.feet(), 1.0, 2.0, 0.0) &&
                      near(r.yaw_degrees(), 30.0),
                  "rig: zero dt refused, pose unchanged");
            check(!r.apply_intent(intent, std::nan(""), nullptr) &&
                      near3(r.feet(), 1.0, 2.0, 0.0),
                  "rig: NaN dt refused, pose unchanged");
            intent.move_forward = std::nan("");
            check(!r.apply_intent(intent, 1.0, nullptr) &&
                      near3(r.feet(), 1.0, 2.0, 0.0),
                  "rig: NaN intent refused, pose unchanged");
            intent = LocomotionIntent();
            intent.snap_turn_steps = 2;
            intent.snap_turn_degrees = 90.0;
            check(!r.apply_intent(intent, 1.0, nullptr) &&
                      near(r.yaw_degrees(), 30.0),
                  "rig: snap step 2 refused, yaw unchanged");
            intent = LocomotionIntent();
            intent.teleport_fired = true;
            check(!r.apply_intent(intent, 1.0, nullptr) &&
                      near3(r.feet(), 1.0, 2.0, 0.0),
                  "rig: fired teleport with no target refused");
            const double nan_target[3] = {std::nan(""), 0.0, 0.0};
            check(!r.apply_intent(intent, 1.0, nan_target) &&
                      near3(r.feet(), 1.0, 2.0, 0.0),
                  "rig: fired teleport with NaN target refused");
            check(r.frames_applied() == 0,
                  "rig: refused frames are not counted");
        }

        // Snap turn.
        {
            AvatarRig r;
            LocomotionIntent intent;
            intent.snap_turn_steps = 1;
            intent.snap_turn_degrees = 45.0;
            check(r.apply_intent(intent, 1.0, nullptr) &&
                      near(r.yaw_degrees(), 45.0),
                  "rig: snap +1 turns +45");
            intent.snap_turn_steps = -1;
            intent.snap_turn_degrees = -45.0;  // the intent carries
            // the signed total (steps * config degrees), per xr_input.h
            check(r.apply_intent(intent, 1.0, nullptr) &&
                      near(r.yaw_degrees(), 0.0),
                  "rig: snap -1 turns back -45");
            const double origin[3] = {0.0, 0.0, 0.0};
            check(r.reset(origin, 350.0), "rig: snap wrap setup resets");
            intent.snap_turn_steps = 1;
            intent.snap_turn_degrees = 45.0;
            check(r.apply_intent(intent, 1.0, nullptr) &&
                      near(r.yaw_degrees(), 35.0),
                  "rig: yaw 350 + 45 wraps to 35");
            intent.snap_turn_steps = 1;
            intent.snap_turn_degrees = 0.0;
            check(r.apply_intent(intent, 1.0, nullptr) &&
                      near(r.yaw_degrees(), 35.0),
                  "rig: zero-degree snap leaves yaw alone");
        }

        // Teleport target from the aim ray.
        {
            AvatarRig r;
            double target[3];
            const double origin[3] = {1.0, 2.0, 5.0};
            const double down[3] = {0.0, 0.0, -1.0};
            check(r.teleport_target_from_ray(origin, down, target) &&
                      near3(target, 1.0, 2.0, 0.0),
                  "rig: straight-down ray targets straight below");
            const double angled[3] = {1.0, 0.0, -1.0};
            const double origin2[3] = {0.0, 0.0, 4.0};
            check(r.teleport_target_from_ray(origin2, angled, target) &&
                      near3(target, 4.0, 0.0, 0.0),
                  "rig: angled ray targets the ground intersection");
            const double up[3] = {0.0, 0.0, 1.0};
            check(!r.teleport_target_from_ray(origin, up, target),
                  "rig: upward ray has no teleport target");
            const double flat[3] = {1.0, 0.0, 0.0};
            check(!r.teleport_target_from_ray(origin, flat, target),
                  "rig: ground-parallel ray has no teleport target");
            const double below[3] = {0.0, 0.0, -1.0};
            const double down_ray[3] = {0.0, 0.0, -1.0};
            check(!r.teleport_target_from_ray(below, down_ray, target),
                  "rig: ray from below ground has no target");
            check(!r.teleport_target_from_ray(nullptr, down, target) &&
                      !r.teleport_target_from_ray(origin, down, nullptr),
                  "rig: NULL ray or out refused");
            const double nan_dir[3] = {0.0, 0.0, std::nan("")};
            check(!r.teleport_target_from_ray(origin, nan_dir, target),
                  "rig: non-finite ray refused");
        }

        // Teleport application.
        {
            AvatarRig r;
            const double origin[3] = {1.0, 2.0, 0.0};
            check(r.reset(origin, 0.0), "rig: teleport setup resets");
            LocomotionIntent intent;
            intent.teleport_fired = true;
            const double target[3] = {10.0, 20.0, 0.0};
            check(r.apply_intent(intent, 1.0, target) &&
                      near3(r.feet(), 10.0, 20.0, 0.0),
                  "rig: fired teleport moves the feet to the target");
            const double high_target[3] = {-5.0, -5.0, 5.0};
            check(r.apply_intent(intent, 1.0, high_target) &&
                      near3(r.feet(), -5.0, -5.0, 0.0),
                  "rig: teleport forces feet z to the ground plane");
            intent.snap_turn_steps = 1;
            intent.snap_turn_degrees = 45.0;
            const double target2[3] = {0.0, 0.0, 0.0};
            check(r.apply_intent(intent, 1.0, target2) &&
                      near3(r.feet(), 0.0, 0.0, 0.0) &&
                      near(r.yaw_degrees(), 45.0),
                  "rig: snap turn still applies on a teleport frame");
            intent = LocomotionIntent();
            const double ignored[3] = {99.0, 99.0, 0.0};
            check(r.apply_intent(intent, 1.0, ignored) &&
                      near3(r.feet(), 0.0, 0.0, 0.0),
                  "rig: unfired intent ignores the supplied target");
        }

        // Head pose + xr_math integration.
        {
            AvatarRig r;
            const double origin[3] = {3.0, 0.0, 0.0};
            check(r.reset(origin, 90.0), "rig: head-pose setup resets");
            check(r.head_pose(hp, hq) && near3(hp, 3.0, 0.0, 1.6) &&
                      near(hq[0], 0.0) && near(hq[1], 0.0) &&
                      near(hq[2], 0.7071067811865476) &&
                      near(hq[3], 0.7071067811865476),
                  "rig: yaw 90 head pose is eye height + Z quat");
            double fwd[3], rgt[3];
            check(r.ground_forward(fwd) && near3(fwd, 0.0, 1.0, 0.0) &&
                      r.ground_right(rgt) && near3(rgt, -1.0, 0.0, 0.0),
                  "rig: yaw 90 forward +Y, right -X");
            check(!r.head_pose(nullptr, hq) && !r.head_pose(hp, nullptr) &&
                      !r.ground_forward(nullptr),
                  "rig: NULL head-pose out refused");
            // The rig's head pose feeds the xr_math per-eye views:
            // at yaw 0 the left eye sits half an IPD to the left
            // (-Y, the seam's left) of the head.
            AvatarRig flat;
            check(flat.head_pose(hp, hq), "rig: eye-view setup poses");
            EyeView left_eye;
            check(eye_view(hp, hq, 0, kDefaultIpdMeters, &left_eye) &&
                      near3(left_eye.eye, 0.0, -0.032, 1.6),
                  "rig: head pose drives the left eye view");
        }
    }
    // --- M3 laser-pointer UI: ray/panel hit test + pointer events.
    {
        // Panel validation.
        UiPanel panel;
        check(!valid_ui_panel(panel), "ui: default panel invalid (no id/size)");
        panel.id = 0;
        panel.width_m = 0.4;
        panel.height_m = 0.3;
        check(valid_ui_panel(panel), "ui: panel with id + size valid");
        UiPanel bad = panel;
        bad.id = -1;
        check(!valid_ui_panel(bad), "ui: negative id refused");
        bad = panel;
        bad.width_m = 0.0;
        check(!valid_ui_panel(bad), "ui: zero width refused");
        bad = panel;
        bad.height_m = std::nan("");
        check(!valid_ui_panel(bad), "ui: NaN height refused");
        bad = panel;
        bad.center[0] = std::nan("");
        check(!valid_ui_panel(bad), "ui: NaN centre refused");

        // Config validation.
        check(valid_ui_config(UiConfig()), "ui: default config valid");
        UiConfig cfg;
        cfg.max_distance_m = 0.0;
        check(!valid_ui_config(cfg), "ui: zero max distance refused");
        cfg = UiConfig();
        cfg.max_distance_m = 101.0;
        check(!valid_ui_config(cfg), "ui: max distance past 100 refused");

        // A panel facing -X (identity orientation looks along +X,
        // so a panel at x=+2 facing the origin needs a 180-degree
        // yaw about Z: quat (0,0,1,0)). Ray from the origin along
        // +X hits its centre: u=v=0.5, distance 2.
        const double yaw180[4] = {0.0, 0.0, 1.0, 0.0};
        UiPanel front;
        front.id = 1;
        front.center[0] = 2.0;
        front.orientation[0] = yaw180[0];
        front.orientation[1] = yaw180[1];
        front.orientation[2] = yaw180[2];
        front.orientation[3] = yaw180[3];
        front.width_m = 0.4;   // spans y -0.2..+0.2 (local +Y = -Y world)
        front.height_m = 0.3;  // spans z 1.45..1.75 when centred at 1.6
        front.center[1] = 0.0;
        front.center[2] = 1.6;
        const double origin[3] = {0.0, 0.0, 1.6};
        const double fwd[3] = {1.0, 0.0, 0.0};
        UiHit hit{};
        check(ray_panel_hit(origin, fwd, front, 10.0, &hit) &&
                  hit.panel_id == 1 && near(hit.distance_m, 2.0) &&
                  near(hit.u, 0.5) && near(hit.v, 0.5) &&
                  near3(hit.point, 2.0, 0.0, 1.6),
              "ui: centre hit is u=v=0.5 at 2 m");
        // Off-centre: ray angled so it lands at the panel's +Y edge
        // (world -Y, since the panel faces -X): u must be 1.
        const double edge_dir[3] = {2.0, -0.2, 0.0};
        check(ray_panel_hit(origin, edge_dir, front, 10.0, &hit) &&
                  near(hit.u, 1.0) && near(hit.v, 0.5),
              "ui: +Y edge hit is u=1");
        // Top edge: v=1.
        const double top_dir[3] = {2.0, 0.0, 0.15};
        check(ray_panel_hit(origin, top_dir, front, 10.0, &hit) &&
                  near(hit.u, 0.5) && near(hit.v, 1.0),
              "ui: top edge hit is v=1");
        // Just past the edge: no hit.
        const double past_dir[3] = {2.0, -0.21, 0.0};
        check(!ray_panel_hit(origin, past_dir, front, 10.0, &hit),
              "ui: ray past the panel edge misses");
        // Behind the origin: no hit.
        const double back[3] = {-1.0, 0.0, 0.0};
        check(!ray_panel_hit(origin, back, front, 10.0, &hit),
              "ui: ray away from the panel misses");
        // Parallel to the panel: no hit.
        const double parallel[3] = {0.0, 1.0, 0.0};
        check(!ray_panel_hit(origin, parallel, front, 10.0, &hit),
              "ui: ray parallel to the panel misses");
        // Past max distance: no hit.
        check(!ray_panel_hit(origin, fwd, front, 1.5, &hit),
              "ui: panel past max distance misses");
        // Non-unit direction still gives a metre distance.
        const double long_dir[3] = {5.0, 0.0, 0.0};
        check(ray_panel_hit(origin, long_dir, front, 10.0, &hit) &&
                  near(hit.distance_m, 2.0),
              "ui: non-unit direction still measures 2 m");
        // Refusals.
        const double nan_dir[3] = {std::nan(""), 0.0, 0.0};
        const double zero_dir[3] = {0.0, 0.0, 0.0};
        check(!ray_panel_hit(origin, nan_dir, front, 10.0, &hit) &&
                  !ray_panel_hit(origin, zero_dir, front, 10.0, &hit) &&
                  !ray_panel_hit(nullptr, fwd, front, 10.0, &hit) &&
                  !ray_panel_hit(origin, fwd, front, 10.0, nullptr) &&
                  !ray_panel_hit(origin, fwd, front, 0.0, &hit),
              "ui: bad ray / out / max distance refused");

        // Pointer: hover, press, release, click on one panel.
        UiPointer ptr;
        check(ptr.add_panel(front) && ptr.panel_count() == 1 &&
                  ptr.has_panel(1),
              "ui: panel added");
        check(!ptr.add_panel(front) && !ptr.last_error().empty(),
              "ui: duplicate panel id refused");
        check(!ptr.remove_panel(99), "ui: removing unknown id refused");
        // First frame establishes state: no events at all.
        check(ptr.update(origin, fwd, false) && ptr.events().empty() &&
                  ptr.hover().panel_id == 1 &&
                  near(ptr.hover().u, 0.5),
              "ui: first update hovers silently, no edge invented");
        // Aiming away: hover exit only.
        const double away[3] = {0.0, 1.0, 0.0};
        check(ptr.update(origin, away, false) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kHoverExit &&
                  ptr.events()[0].panel_id == 1 &&
                  ptr.hover().panel_id == -1,
              "ui: aiming away emits hover exit");
        // Back on: hover enter only.
        check(ptr.update(origin, fwd, false) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kHoverEnter &&
                  ptr.events()[0].panel_id == 1,
              "ui: aiming back emits hover enter");
        // Trigger press while hovering: press event.
        check(ptr.update(origin, fwd, true) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kPress,
              "ui: trigger press while hovering emits press");
        // Holding: no repeat events.
        check(ptr.update(origin, fwd, true) && ptr.events().empty(),
              "ui: held trigger emits nothing");
        // Release on the same panel: release + click.
        check(ptr.update(origin, fwd, false) && ptr.events().size() == 2 &&
                  ptr.events()[0].kind == UiEventKind::kRelease &&
                  ptr.events()[1].kind == UiEventKind::kClick &&
                  ptr.events()[1].panel_id == 1,
              "ui: release on the same panel emits release + click");
        // Press, drag off the panel, release: release, no click.
        check(ptr.update(origin, fwd, true) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kPress,
              "ui: drag-off setup press emits press");
        check(ptr.update(origin, away, true) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kHoverExit,
              "ui: dragging off emits hover exit only");
        check(ptr.update(origin, away, false) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kRelease &&
                  ptr.events()[0].panel_id == -1,
              "ui: release off-panel emits release, no click");
        // Press with no hover: nothing recorded, release is bare.
        check(ptr.update(origin, away, true) && ptr.events().empty(),
              "ui: press with no hover emits nothing");
        check(ptr.update(origin, away, false) && ptr.events().size() == 1 &&
                  ptr.events()[0].kind == UiEventKind::kRelease,
              "ui: release after a hoverless press is bare");

        // Nearest panel wins when two overlap the ray.
        UiPanel near_panel = front;
        near_panel.id = 2;
        near_panel.center[0] = 1.0;
        UiPointer ptr2;
        check(ptr2.add_panel(front) && ptr2.add_panel(near_panel),
              "ui: two panels added");
        check(ptr2.update(origin, fwd, false) && ptr2.hover().panel_id == 2 &&
                  near(ptr2.hover().distance_m, 1.0),
              "ui: nearer overlapping panel wins the hover");
        // Removing the hovered panel clears the hover; the next
        // update falls through to the farther panel.
        check(ptr2.remove_panel(2) && ptr2.hover().panel_id == -1,
              "ui: removing the hovered panel clears the hover");
        check(ptr2.update(origin, fwd, false) && ptr2.events().size() == 1 &&
                  ptr2.events()[0].kind == UiEventKind::kHoverEnter &&
                  ptr2.events()[0].panel_id == 1,
              "ui: next update hovers the farther panel");
        ptr2.clear_panels();
        check(ptr2.panel_count() == 0 && ptr2.hover().panel_id == -1,
              "ui: clear_panels drops the list and the hover");
        check(ptr2.update(origin, fwd, false) && ptr2.events().empty() &&
                  ptr2.hover().panel_id == -1,
              "ui: no panels means no hover");

        // Untracked controller: update_no_ray clears the hover and
        // never invents a click.
        UiPointer ptr3;
        check(ptr3.add_panel(front), "ui: no-ray setup panel added");
        check(ptr3.update(origin, fwd, false) &&
                  ptr3.hover().panel_id == 1,
              "ui: no-ray setup hovers");
        check(ptr3.update_no_ray(false) && ptr3.events().size() == 1 &&
                  ptr3.events()[0].kind == UiEventKind::kHoverExit &&
                  ptr3.hover().panel_id == -1,
              "ui: untracked controller exits the hover");
        check(ptr3.update_no_ray(true) && ptr3.events().empty(),
              "ui: untracked press emits nothing");
        check(ptr3.update_no_ray(false) && ptr3.events().size() == 1 &&
                  ptr3.events()[0].kind == UiEventKind::kRelease,
              "ui: untracked release is bare, no click");
        // Back on the ray: hover enter again.
        check(ptr3.update(origin, fwd, false) && ptr3.events().size() == 1 &&
                  ptr3.events()[0].kind == UiEventKind::kHoverEnter,
              "ui: ray back on re-enters the hover");

        // Bad ray args refuse and leave the state alone.
        check(!ptr3.update(nullptr, fwd, false) &&
                  !ptr3.update(origin, zero_dir, false) &&
                  !ptr3.update(origin, nan_dir, false) &&
                  !ptr3.last_error().empty() &&
                  ptr3.hover().panel_id == 1,
              "ui: bad ray refused, hover unchanged");
        // Bad config refuses updates.
        UiConfig bad_cfg;
        bad_cfg.max_distance_m = 0.0;
        UiPointer bad_ptr(bad_cfg);
        check(!bad_ptr.update(origin, fwd, false) &&
                  !bad_ptr.update_no_ray(false) &&
                  !bad_ptr.last_error().empty(),
              "ui: bad config refuses updates");
        // Event names.
        check(std::string(UiPointer::event_name(UiEventKind::kClick)) ==
                  "click" &&
                  std::string(UiPointer::event_name(UiEventKind::kHoverEnter)) ==
                      "hover_enter",
              "ui: event names resolve");
    }

    // --- M4 social presence -------------------------------------------
    {
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        const double kHead[3] = {0.0, 0.0, 1.6};
        const double kIdent[4] = {0.0, 0.0, 0.0, 1.0};  // looks along +X

        // Config validation.
        SocialConfig bad_cfg;
        bad_cfg.speaking_off_level = 0.3;  // == on level: invalid
        check(!valid_social_config(bad_cfg), "social: off >= on refused");
        bad_cfg = SocialConfig();
        bad_cfg.speaking_release_frames = 0;
        check(!valid_social_config(bad_cfg), "social: release 0 refused");
        bad_cfg = SocialConfig();
        bad_cfg.max_avatars = 0;
        check(!valid_social_config(bad_cfg), "social: max 0 refused");
        bad_cfg = SocialConfig();
        bad_cfg.nametag_half_fov_rad = 2.0;
        check(!valid_social_config(bad_cfg), "social: half-FOV >= pi/2 refused");
        check(valid_social_config(SocialConfig()),
              "social: default config valid");

        // Presence validation.
        check(!valid_avatar_presence(make_presence("", "A", 0, 0, 0, 0)),
              "social: empty id refused");
        check(!valid_avatar_presence(make_presence("a", "", 0, 0, 0, 0)),
              "social: empty name refused");
        AvatarPresence nan_p = make_presence("a", "A", 0, 0, 0, 0);
        nan_p.position[0] = std::nan("");
        check(!valid_avatar_presence(nan_p), "social: NaN position refused");
        check(!valid_avatar_presence(make_presence("a", "A", 0, 0, 0, 1.5)),
              "social: voice level > 1 refused");
        check(valid_avatar_presence(make_presence("a", "A", 1, 2, 0, 0.5)),
              "social: good presence valid");

        SocialRoster roster;
        // Arrival + refresh.
        check(roster.update_presence(make_presence("aaa", "Alice", 3, 0, 0, 0),
                                     0.0) &&
                  roster.count() == 1 && roster.has("aaa") &&
                  roster.events().size() == 1 &&
                  roster.events()[0].kind == SocialEventKind::kAvatarArrived &&
                  roster.events()[0].agent_id == "aaa",
              "social: arrival emits arrived");
        AvatarPresence got;
        check(roster.get("aaa", &got) && got.display_name == "Alice" &&
                  near3(got.position, 3, 0, 0) && !got.speaking &&
                  near(got.last_seen_s, 0.0),
              "social: get returns the record");
        check(!roster.get("missing", &got), "social: get unknown fails");
        // Refresh updates name/position and stamps the clock.
        check(roster.update_presence(make_presence("aaa", "Alice2", 4, 1, 0, 0),
                                     2.0) &&
                  roster.get("aaa", &got) && got.display_name == "Alice2" &&
                  near3(got.position, 4, 1, 0) && near(got.last_seen_s, 2.0) &&
                  roster.events().empty(),
              "social: silent refresh updates the record");
        // Backwards clock refuses and leaves the record alone.
        check(!roster.update_presence(make_presence("aaa", "Alice3", 9, 9, 0, 0),
                                      1.0) &&
                  !roster.last_error().empty() &&
                  roster.get("aaa", &got) && near3(got.position, 4, 1, 0),
              "social: backwards clock refused");
        // Bad updates refuse.
        check(!roster.update_presence(make_presence("aaa", "Alice", 0, 0, 0, 0),
                                      -1.0) &&
                  !roster.update_presence(make_presence("", "X", 0, 0, 0, 0),
                                          3.0),
              "social: bad now / bad record refused");
        SocialConfig bad_roster_cfg;
        bad_roster_cfg.stale_after_s = 0.0;
        SocialRoster bad_roster(bad_roster_cfg);
        check(!bad_roster.update_presence(make_presence("x", "X", 0, 0, 0, 0),
                                          0.0) &&
                  !bad_roster.last_error().empty(),
              "social: bad config refuses updates");

        // Speaking hysteresis: on at >= 0.3, off only after 5
        // consecutive updates below 0.1.
        check(roster.update_presence(make_presence("aaa", "Alice2", 4, 1, 0, 0.29),
                                     3.0) &&
                  roster.get("aaa", &got) && !got.speaking &&
                  roster.events().empty(),
              "social: 0.29 does not start speaking");
        check(roster.update_presence(make_presence("aaa", "Alice2", 4, 1, 0, 0.3),
                                     4.0) &&
                  roster.get("aaa", &got) && got.speaking &&
                  roster.events().size() == 1 &&
                  roster.events()[0].kind == SocialEventKind::kSpeakingStarted,
              "social: 0.30 starts speaking");
        // Four below-off updates: still speaking.
        bool still_speaking = true;
        for (int i = 0; i < 4; ++i) {
            still_speaking = still_speaking &&
                roster.update_presence(
                    make_presence("aaa", "Alice2", 4, 1, 0, 0.05), 5.0 + i) &&
                roster.get("aaa", &got) && got.speaking &&
                roster.events().empty();
        }
        check(still_speaking, "social: 4 below-off frames keep speaking");
        // One at-off-level update resets the count; four more
        // below-off still do not stop it.
        check(roster.update_presence(make_presence("aaa", "Alice2", 4, 1, 0, 0.1),
                                     9.0) &&
                  roster.get("aaa", &got) && got.speaking,
              "social: at-off-level update resets release count");
        for (int i = 0; i < 4; ++i) {
            still_speaking = still_speaking &&
                roster.update_presence(
                    make_presence("aaa", "Alice2", 4, 1, 0, 0.0), 10.0 + i) &&
                roster.get("aaa", &got) && got.speaking;
        }
        check(still_speaking, "social: release count restarts after reset");
        check(roster.update_presence(make_presence("aaa", "Alice2", 4, 1, 0, 0.0),
                                     14.0) &&
                  roster.get("aaa", &got) && !got.speaking &&
                  roster.events().size() == 1 &&
                  roster.events()[0].kind == SocialEventKind::kSpeakingStopped,
              "social: 5th consecutive below-off stops speaking");

        // Roster cap.
        SocialConfig tiny_cfg;
        tiny_cfg.max_avatars = 2;
        SocialRoster tiny(tiny_cfg);
        check(tiny.update_presence(make_presence("a", "A", 0, 0, 0, 0), 0.0) &&
                  tiny.update_presence(make_presence("b", "B", 1, 0, 0, 0), 0.0) &&
                  !tiny.update_presence(make_presence("c", "C", 2, 0, 0, 0), 0.0) &&
                  !tiny.last_error().empty() && tiny.count() == 2 &&
                  tiny.update_presence(make_presence("a", "A", 0, 0, 0, 0), 1.0),
              "social: cap refuses new ids, refresh still works");

        // Nearest ordering (distance ties break by id).
        SocialRoster near_roster;
        near_roster.update_presence(make_presence("far", "Far", 10, 0, 0, 0), 0.0);
        near_roster.update_presence(make_presence("mid", "Mid", 5, 0, 0, 0), 0.0);
        near_roster.update_presence(make_presence("near", "Near", 1, 0, 0, 0), 0.0);
        near_roster.update_presence(make_presence("tie-b", "TB", 0, 3, 0, 0), 0.0);
        near_roster.update_presence(make_presence("tie-a", "TA", 3, 0, 0, 0), 0.0);
        std::vector<std::string> ids;
        const double kOrigin[3] = {0.0, 0.0, 0.0};
        check(near_roster.nearest(3, kOrigin, &ids) && ids.size() == 3 &&
                  ids[0] == "near" && ids[1] == "tie-a" && ids[2] == "tie-b",
              "social: nearest sorts by distance, ties by id");
        check(near_roster.nearest(99, kOrigin, &ids) && ids.size() == 5 &&
                  ids[4] == "far",
              "social: nearest limit above count returns all");
        check(!near_roster.nearest(0, kOrigin, &ids) &&
                  !near_roster.nearest(1, nullptr, &ids),
              "social: nearest refuses limit 0 / NULL from");

        // Name-tag anchor + visibility.
        double anchor[3];
        check(near_roster.nametag_anchor("near", anchor) &&
                  near3(anchor, 1, 0, 0.35),
              "social: tag anchor is feet + head height");
        check(!near_roster.nametag_anchor("missing", anchor),
              "social: tag anchor unknown id fails");
        bool visible = false;
        check(near_roster.nametag_visible("near", kHead, kIdent, &visible) &&
                  visible,
              "social: tag ahead of the wearer is visible");
        check(near_roster.nametag_visible("far", kHead, kIdent, &visible) &&
                  visible,
              "social: tag at 10 m is visible");
        // Behind the wearer: not visible.
        SocialRoster behind_roster;
        behind_roster.update_presence(make_presence("back", "Back", -5, 0, 0, 0),
                                      0.0);
        check(behind_roster.nametag_visible("back", kHead, kIdent, &visible) &&
                  !visible,
              "social: tag behind the wearer is hidden");
        // Past the max tag distance: hidden.
        SocialRoster far_roster;
        far_roster.update_presence(make_presence("gone", "Gone", 40, 0, 0, 0),
                                   0.0);
        check(far_roster.nametag_visible("gone", kHead, kIdent, &visible) &&
                  !visible,
              "social: tag past max distance is hidden");
        // Bad head args refuse.
        const double kNanHead[3] = {0.0, 0.0, std::nan("")};
        check(!near_roster.nametag_visible("near", kNanHead, kIdent, &visible) &&
                  !near_roster.nametag_visible("near", kHead, nullptr, &visible) &&
                  !near_roster.nametag_visible("missing", kHead, kIdent, &visible),
              "social: tag visibility refuses bad args / unknown id");

        // Local mute.
        SocialRoster mute_roster;
        mute_roster.update_presence(make_presence("m1", "M1", 2, 0, 0, 0.9),
                                    0.0);
        check(mute_roster.events().size() == 2 &&
                  mute_roster.events()[1].kind ==
                      SocialEventKind::kSpeakingStarted,
              "social: loud arrival speaks");
        check(mute_roster.mute("m1") && mute_roster.is_muted("m1") &&
                  mute_roster.muted_count() == 1 &&
                  mute_roster.events().size() == 1 &&
                  mute_roster.events()[0].kind ==
                      SocialEventKind::kSpeakingStopped,
              "social: muting a speaker stops speaking");
        check(!mute_roster.mute("m1"), "social: double mute refuses");
        // Muted avatar's voice is ignored.
        check(mute_roster.update_presence(make_presence("m1", "M1", 2, 0, 0, 0.9),
                                          1.0) &&
                  mute_roster.get("m1", &got) && !got.speaking &&
                  mute_roster.events().empty(),
              "social: muted avatar never speaks");
        check(mute_roster.unmute("m1") && !mute_roster.is_muted("m1") &&
                  mute_roster.muted_count() == 0 &&
                  mute_roster.update_presence(make_presence("m1", "M1", 2, 0, 0, 0.9),
                                              2.0) &&
                  mute_roster.get("m1", &got) && got.speaking,
              "social: unmute lets speaking resume");
        check(!mute_roster.unmute("m1"), "social: double unmute refuses");
        check(!mute_roster.mute(""), "social: mute empty id refuses");
        // Muting an absent id is recorded, so a later arrival is
        // already muted.
        check(mute_roster.mute("ghost") && mute_roster.is_muted("ghost") &&
                  mute_roster.update_presence(make_presence("ghost", "G", 1, 0, 0, 0.9),
                                              3.0) &&
                  mute_roster.get("ghost", &got) && !got.speaking,
              "social: pre-muted arrival stays silent");

        // Remove: speaking avatar emits stopped then left; mute
        // survives the removal.
        SocialRoster rm_roster;
        rm_roster.update_presence(make_presence("r1", "R1", 1, 0, 0, 0.9), 0.0);
        rm_roster.mute("r1");  // stops speaking, then unmute to re-speak
        rm_roster.unmute("r1");
        rm_roster.update_presence(make_presence("r1", "R1", 1, 0, 0, 0.9), 1.0);
        rm_roster.mute("r1");
        check(rm_roster.remove_presence("r1") && rm_roster.count() == 0 &&
                  rm_roster.events().size() == 1 &&
                  rm_roster.events()[0].kind == SocialEventKind::kAvatarLeft &&
                  rm_roster.is_muted("r1"),
              "social: remove of a muted avatar is a bare left, mute kept");
        check(!rm_roster.remove_presence("r1"),
              "social: remove unknown returns false");
        SocialRoster rm2;
        rm2.update_presence(make_presence("s1", "S1", 1, 0, 0, 0.9), 0.0);
        check(rm2.remove_presence("s1") && rm2.events().size() == 2 &&
                  rm2.events()[0].kind == SocialEventKind::kSpeakingStopped &&
                  rm2.events()[1].kind == SocialEventKind::kAvatarLeft,
              "social: remove of a speaker stops then leaves");

        // Prune: stale records leave (speaking first), fresh ones
        // stay; boundary is exclusive (exactly stale_after stays).
        SocialRoster prune_roster;
        prune_roster.update_presence(make_presence("p1", "P1", 1, 0, 0, 0.9), 0.0);
        prune_roster.update_presence(make_presence("p2", "P2", 2, 0, 0, 0.0), 0.0);
        prune_roster.update_presence(make_presence("p3", "P3", 3, 0, 0, 0.0), 5.0);
        check(prune_roster.prune_stale(10.0) == 0 && prune_roster.count() == 3,
              "social: exactly-stale is not pruned");
        check(prune_roster.prune_stale(10.01) == 2 &&
                  prune_roster.count() == 1 && prune_roster.has("p3") &&
                  prune_roster.events().size() == 3 &&
                  prune_roster.events()[0].kind ==
                      SocialEventKind::kSpeakingStopped &&
                  prune_roster.events()[1].kind == SocialEventKind::kAvatarLeft &&
                  prune_roster.events()[2].kind == SocialEventKind::kAvatarLeft,
              "social: prune drops stale, speaking first");
        check(prune_roster.prune_stale(-1.0) == 0 &&
                  !prune_roster.last_error().empty(),
              "social: prune refuses negative now");
        // Event names.
        check(std::string(SocialRoster::event_name(
                    SocialEventKind::kAvatarArrived)) == "avatar_arrived" &&
                  std::string(SocialRoster::event_name(
                      SocialEventKind::kSpeakingStopped)) == "speaking_stopped",
              "social: event names resolve");
    }

    // --- M4 text chat / chat bubbles ----------------------------------
    {
        auto make_message = [](const char* id, const char* name,
                               const char* text, bool self = false) {
            ChatMessage m;
            m.agent_id = id;
            m.display_name = name;
            m.text = text;
            m.from_self = self;
            return m;
        };
        const double kHead[3] = {0.0, 0.0, 1.6};
        const double kIdent[4] = {0.0, 0.0, 0.0, 1.0};  // looks along +X

        // Config validation.
        ChatConfig bad_cfg;
        bad_cfg.max_messages = 0;
        check(!valid_chat_config(bad_cfg), "chat: max 0 refused");
        bad_cfg = ChatConfig();
        bad_cfg.max_text_chars = 0;
        check(!valid_chat_config(bad_cfg), "chat: max text 0 refused");
        bad_cfg = ChatConfig();
        bad_cfg.bubble_lifetime_s = 0.0;
        check(!valid_chat_config(bad_cfg), "chat: lifetime 0 refused");
        bad_cfg = ChatConfig();
        bad_cfg.bubble_max_distance_m = 0.0;
        check(!valid_chat_config(bad_cfg), "chat: bubble distance 0 refused");
        bad_cfg = ChatConfig();
        bad_cfg.bubble_half_fov_rad = 2.0;
        check(!valid_chat_config(bad_cfg), "chat: half-FOV >= pi/2 refused");
        bad_cfg = ChatConfig();
        bad_cfg.retention_s = 0.0;
        check(!valid_chat_config(bad_cfg), "chat: retention 0 refused");
        check(valid_chat_config(ChatConfig()), "chat: default config valid");

        // Message validation.
        check(!valid_chat_message(make_message("", "N", "hi"), 1024),
              "chat: empty id refused");
        check(!valid_chat_message(make_message("a", "", "hi"), 1024),
              "chat: empty name refused");
        check(!valid_chat_message(make_message("a", "N", ""), 1024),
              "chat: empty text refused");
        check(!valid_chat_message(make_message("a", "N", "toolong"), 3),
              "chat: text past cap refused");
        check(valid_chat_message(make_message("a", "N", "hi"), 1024),
              "chat: good message valid");

        // Post: order, stamping, local echo, unread.
        ChatLog log;
        check(log.post(make_message("a", "A", "first"), 1.0) &&
                  log.count() == 1 && log.messages()[0].posted_s == 1.0 &&
                  !log.messages()[0].from_self &&
                  log.unread_count() == 1,
              "chat: post stamps, counts unread");
        check(log.post(make_message("me", "Me", "hello", true), 2.0) &&
                  log.count() == 2 && log.messages()[1].from_self &&
                  log.messages()[1].text == "hello" &&
                  log.unread_count() == 2,
              "chat: local echo posts in order");
        log.mark_read();
        check(log.unread_count() == 0, "chat: mark_read clears unread");
        check(log.post(make_message("b", "B", "third"), 3.0) &&
                  log.unread_count() == 1,
              "chat: later post is unread again");
        // Backwards clock and bad input leave the log untouched.
        check(!log.post(make_message("c", "C", "late"), 2.5) &&
                  log.count() == 3 && !log.last_error().empty(),
              "chat: backwards clock refused");
        check(!log.post(make_message("c", "C", ""), 4.0) &&
                  log.count() == 3,
              "chat: empty text refused, log untouched");
        check(!log.post(make_message("c", "C", "x"), -1.0) &&
                  log.count() == 3,
              "chat: negative now refused");
        ChatConfig bad_log_cfg;
        bad_log_cfg.max_messages = 0;
        ChatLog bad_log(bad_log_cfg);
        check(!bad_log.post(make_message("a", "A", "hi"), 0.0),
              "chat: bad config refuses posts");

        // Cap: the oldest drops when a post passes max_messages,
        // and the read watermark slides so unread stays honest.
        ChatConfig tiny_cfg;
        tiny_cfg.max_messages = 2;
        ChatLog tiny(tiny_cfg);
        tiny.post(make_message("a", "A", "one"), 0.0);
        tiny.post(make_message("a", "A", "two"), 1.0);
        tiny.mark_read();
        check(tiny.post(make_message("a", "A", "three"), 2.0) &&
                  tiny.count() == 2 &&
                  tiny.messages()[0].text == "two" &&
                  tiny.messages()[1].text == "three" &&
                  tiny.unread_count() == 1,
              "chat: cap drops oldest, unread slides");
        // Cap drop of an unread message: unread falls with it.
        ChatLog tiny2(tiny_cfg);
        tiny2.post(make_message("a", "A", "one"), 0.0);
        tiny2.post(make_message("a", "A", "two"), 1.0);
        check(tiny2.post(make_message("a", "A", "three"), 2.0) &&
                  tiny2.count() == 2 && tiny2.unread_count() == 2,
              "chat: cap drop of unread lowers unread");
        tiny2.clear();
        check(tiny2.count() == 0 && tiny2.unread_count() == 0 &&
                  tiny2.messages().empty(),
              "chat: clear empties log and unread");

        // latest_from: newest per sender, missing sender is no error.
        ChatLog from_log;
        from_log.post(make_message("a", "A", "a1"), 0.0);
        from_log.post(make_message("b", "B", "b1"), 1.0);
        from_log.post(make_message("a", "A", "a2"), 2.0);
        ChatMessage latest;
        check(from_log.latest_from("a", &latest) && latest.text == "a2" &&
                  latest.posted_s == 2.0,
              "chat: latest_from returns newest per sender");
        check(!from_log.latest_from("ghost", &latest) &&
                  from_log.last_error().empty(),
              "chat: latest_from missing sender is no error");

        // Prune: retention boundary is exclusive (exactly-retained
        // stays), the watermark slides, backwards now refuses.
        ChatConfig ret_cfg;
        ret_cfg.retention_s = 10.0;
        ChatLog ret(ret_cfg);
        ret.post(make_message("a", "A", "old"), 0.0);
        ret.post(make_message("a", "A", "mid"), 5.0);
        ret.post(make_message("a", "A", "new"), 9.0);
        ret.mark_read();
        check(ret.prune(10.0) == 0 && ret.count() == 3,
              "chat: exactly-retained is not pruned");
        check(ret.prune(10.01) == 1 && ret.count() == 2 &&
                  ret.messages()[0].text == "mid" &&
                  ret.unread_count() == 0,
              "chat: prune drops stale, watermark slides");
        check(ret.prune(8.99) == 0 && !ret.last_error().empty(),
              "chat: prune refuses backwards now");

        // Bubbles: latest live message, anchor, lifetime boundary,
        // visibility ahead / behind / past distance / at the head.
        ChatLog bubbles;
        const double kSender[3] = {5.0, 0.0, 0.0};  // ahead, 5 m
        bubbles.post(make_message("a", "A", "hello there"), 0.0);
        ChatBubble bubble;
        check(bubbles.bubble_for("a", kSender, kHead, kIdent, 0.0, &bubble) &&
                  bubble.text == "hello there" && bubble.age_s == 0.0 &&
                  bubble.visible && near3(bubble.anchor, 5.0, 0.0, 0.35),
              "chat: bubble anchors above feet, visible ahead");
        check(bubbles.bubble_for("a", kSender, kHead, kIdent, 8.0, &bubble) &&
                  bubble.age_s == 8.0,
              "chat: bubble at exactly lifetime still shows");
        check(!bubbles.bubble_for("a", kSender, kHead, kIdent, 8.01, &bubble),
              "chat: bubble past lifetime is gone");
        check(!bubbles.bubble_for("ghost", kSender, kHead, kIdent, 0.0,
                                  &bubble),
              "chat: bubble for a silent sender is absent");
        // A newer message from the same sender replaces the bubble.
        bubbles.post(make_message("a", "A", "second line"), 4.0);
        check(bubbles.bubble_for("a", kSender, kHead, kIdent, 5.0, &bubble) &&
                  bubble.text == "second line" && bubble.age_s == 1.0,
              "chat: bubble follows the sender's latest message");
        // Another sender's message does not change this bubble.
        bubbles.post(make_message("b", "B", "other"), 5.0);
        check(bubbles.bubble_for("a", kSender, kHead, kIdent, 6.0, &bubble) &&
                  bubble.text == "second line",
              "chat: bubble ignores other senders");
        // Behind the wearer: the bubble exists but is hidden.
        const double kBehind[3] = {-5.0, 0.0, 0.0};
        check(bubbles.bubble_for("a", kBehind, kHead, kIdent, 6.0, &bubble) &&
                  !bubble.visible,
              "chat: bubble behind the wearer is hidden");
        // Past max distance: hidden.
        const double kFar[3] = {100.0, 0.0, 0.0};
        check(bubbles.bubble_for("a", kFar, kHead, kIdent, 6.0, &bubble) &&
                  !bubble.visible,
              "chat: bubble past max distance is hidden");
        // Sender at the head, feet 0.35 m below it: the anchor lands
        // exactly on the head, so the zero-distance path is visible.
        const double kAtHead[3] = {0.0, 0.0, 1.25};
        check(bubbles.bubble_for("a", kAtHead, kHead, kIdent, 6.0, &bubble) &&
                  bubble.visible,
              "chat: bubble at the head is visible");
        // Bad args refuse with an error; backwards now refuses.
        check(!bubbles.bubble_for("a", nullptr, kHead, kIdent, 6.0, &bubble) &&
                  !bubbles.last_error().empty(),
              "chat: bubble refuses NULL sender position");
        check(!bubbles.bubble_for("a", kSender, kHead, kIdent, -1.0, &bubble),
              "chat: bubble refuses negative now");
        check(!bubbles.bubble_for("a", kSender, kHead, kIdent, 3.5, &bubble) &&
                  !bubbles.last_error().empty(),
              "chat: bubble refuses backwards now");
    }

    // --- M5 object picking: ray/sphere hit + picker state machine ---
    {
        double d = 0.0;
        double p[3] = {0.0, 0.0, 0.0};
        const double kO[3] = {0.0, 0.0, 0.0};
        const double kX[3] = {1.0, 0.0, 0.0};
        const double kY[3] = {0.0, 1.0, 0.0};
        const double kUp[3] = {0.0, 0.0, 1.0};
        const double kZero[3] = {0.0, 0.0, 0.0};
        const double kC[3] = {5.0, 0.0, 0.0};
        check(ray_sphere_hit(kO, kX, kC, 1.0, 10.0, &d, p) && near(d, 4.0) &&
                  near3(p, 4.0, 0.0, 0.0),
              "pick: direct sphere hit at 4 m");
        const double kX2[3] = {2.0, 0.0, 0.0};
        check(ray_sphere_hit(kO, kX2, kC, 1.0, 10.0, &d, p) && near(d, 4.0),
              "pick: non-unit direction still measures metres");
        check(!ray_sphere_hit(kO, kY, kC, 1.0, 10.0, &d, p),
              "pick: ray past the sphere misses");
        const double kBehind[3] = {-5.0, 0.0, 0.0};
        check(!ray_sphere_hit(kO, kX, kBehind, 1.0, 10.0, &d, p),
              "pick: sphere behind the origin misses");
        check(!ray_sphere_hit(kO, kX, kC, 1.0, 3.0, &d, p),
              "pick: hit past max distance misses");
        const double kTangent[3] = {5.0, 1.0, 0.0};
        check(ray_sphere_hit(kO, kX, kTangent, 1.0, 10.0, &d, p) &&
                  near(d, 5.0) && near3(p, 5.0, 0.0, 0.0),
              "pick: grazing ray hits at the tangent");
        check(ray_sphere_hit(kC, kX, kC, 1.0, 10.0, &d, p) && near(d, 0.0) &&
                  near3(p, 5.0, 0.0, 0.0),
              "pick: origin inside the sphere hits at 0");
        check(!ray_sphere_hit(kO, kZero, kC, 1.0, 10.0, &d, p),
              "pick: zero direction refused");
        check(!ray_sphere_hit(nullptr, kX, kC, 1.0, 10.0, &d, p),
              "pick: NULL origin refused");
        check(!ray_sphere_hit(kO, kX, kC, 0.0, 10.0, &d, p),
              "pick: zero radius refused");
        check(!ray_sphere_hit(kO, kX, kC, 101.0, 10.0, &d, p),
              "pick: radius over 100 refused");
        check(!ray_sphere_hit(kO, kX, kC, 1.0, 0.0, &d, p),
              "pick: max distance 0 refused");

        PickableObject box;
        box.id = "box";
        box.center[0] = 5.0;
        box.radius_m = 1.0;
        check(valid_pickable_object(box), "pick: good object valid");
        PickableObject bad = box;
        bad.id.clear();
        check(!valid_pickable_object(bad), "pick: empty id invalid");
        bad = box;
        bad.radius_m = 0.0;
        check(!valid_pickable_object(bad), "pick: zero radius invalid");
        bad = box;
        bad.radius_m = 101.0;
        check(!valid_pickable_object(bad), "pick: radius over 100 invalid");
        bad = box;
        bad.center[1] = std::nan("");
        check(!valid_pickable_object(bad), "pick: non-finite centre invalid");
        check(valid_pick_config(PickConfig{}), "pick: default config valid");
        check(!valid_pick_config(PickConfig{0.0}),
              "pick: config max 0 invalid");
        check(!valid_pick_config(PickConfig{101.0}),
              "pick: config max over 100 invalid");

        PickableObject ball;
        ball.id = "ball";
        ball.center[0] = 5.0;
        ball.center[1] = 2.0;
        ball.radius_m = 0.5;
        ObjectPicker picker;
        check(picker.add_object(box) && picker.object_count() == 1 &&
                  picker.has_object("box"),
              "pick: add object lists it");
        check(!picker.add_object(box) && !picker.last_error().empty() &&
                  picker.object_count() == 1,
              "pick: duplicate id refused");
        check(!picker.add_object(bad) && picker.object_count() == 1,
              "pick: invalid object refused");
        check(!picker.remove_object("ghost") &&
                  !picker.last_error().empty(),
              "pick: remove missing refused");
        check(picker.add_object(ball) && picker.object_count() == 2,
              "pick: second object adds");

        // First update establishes hover + trigger state silently.
        check(picker.update(kO, kX, false, false) &&
                  picker.events().empty() &&
                  picker.hover().object_id == "box" &&
                  near(picker.hover().distance_m, 4.0),
              "pick: first update silent, hover established");
        check(picker.update(kO, kX, false, false) &&
                  picker.events().empty(),
              "pick: steady hover emits nothing");
        const double kToBall[3] = {5.0, 2.0, 0.0};
        check(picker.update(kO, kToBall, false, false) &&
                  picker.events().size() == 2 &&
                  picker.events()[0].kind == PickEventKind::kHoverExit &&
                  picker.events()[0].object_id == "box" &&
                  picker.events()[1].kind == PickEventKind::kHoverEnter &&
                  picker.events()[1].object_id == "ball" &&
                  near(picker.hover().distance_m, std::sqrt(29.0) - 0.5),
              "pick: hover moves box to ball");
        check(picker.update(kO, kToBall, true, false) &&
                  picker.events().size() == 1 &&
                  picker.events()[0].kind == PickEventKind::kPress &&
                  picker.events()[0].object_id == "ball",
              "pick: press on ball");
        check(picker.update(kO, kToBall, true, false) &&
                  picker.events().empty(),
              "pick: held trigger emits nothing");
        check(picker.update(kO, kToBall, false, false) &&
                  picker.events().size() == 2 &&
                  picker.events()[0].kind == PickEventKind::kRelease &&
                  picker.events()[1].kind == PickEventKind::kClick &&
                  picker.events()[1].object_id == "ball" &&
                  picker.selected_id() == "ball",
              "pick: release on ball clicks and selects");
        // Press on empty space deselects; the release still reports.
        check(picker.update(kO, kUp, true, false) &&
                  picker.events().size() == 2 &&
                  picker.events()[0].kind == PickEventKind::kHoverExit &&
                  picker.events()[0].object_id == "ball" &&
                  picker.events()[1].kind == PickEventKind::kDeselect &&
                  picker.events()[1].object_id == "ball" &&
                  picker.selected_id().empty(),
              "pick: press on empty space deselects");
        check(picker.update(kO, kUp, false, false) &&
                  picker.events().size() == 1 &&
                  picker.events()[0].kind == PickEventKind::kRelease &&
                  picker.events()[0].object_id.empty(),
              "pick: release on empty space reports with no id");
        check(picker.update(kO, kUp, true, false) &&
                  picker.events().empty(),
              "pick: press on empty with nothing selected is silent");
        check(picker.update(kO, kUp, false, false) &&
                  picker.events().size() == 1 &&
                  picker.events()[0].kind == PickEventKind::kRelease,
              "pick: release after empty press reports");
        // Press on one object, release on another: no click.
        check(picker.update(kO, kX, true, false) &&
                  picker.events().size() == 2 &&
                  picker.events()[0].kind == PickEventKind::kHoverEnter &&
                  picker.events()[0].object_id == "box" &&
                  picker.events()[1].kind == PickEventKind::kPress &&
                  picker.events()[1].object_id == "box",
              "pick: press on box after empty");
        check(picker.update(kO, kToBall, false, false) &&
                  picker.events().size() == 3 &&
                  picker.events()[0].kind == PickEventKind::kHoverExit &&
                  picker.events()[1].kind == PickEventKind::kHoverEnter &&
                  picker.events()[2].kind == PickEventKind::kRelease &&
                  picker.events()[2].object_id == "ball" &&
                  picker.selected_id().empty(),
              "pick: release on a different object is no click");
        // Squeeze held at the press: context, not click — decided
        // at the press, so releasing the squeeze first changes
        // nothing.
        check(picker.update(kO, kX, true, true) &&
                  picker.events().size() == 3 &&
                  picker.events()[2].kind == PickEventKind::kPress &&
                  picker.events()[2].object_id == "box",
              "pick: squeeze press on box");
        check(picker.update(kO, kX, false, false) &&
                  picker.events().size() == 2 &&
                  picker.events()[0].kind == PickEventKind::kRelease &&
                  picker.events()[1].kind == PickEventKind::kContext &&
                  picker.events()[1].object_id == "box" &&
                  picker.selected_id() == "box",
              "pick: squeeze release opens context and selects");
        // No ray: hover clears, edges tracked, nothing invented —
        // and the selection survives, because a press with no ray
        // cannot be said to land on empty space.
        check(picker.update_no_ray(false, false) &&
                  picker.events().size() == 1 &&
                  picker.events()[0].kind == PickEventKind::kHoverExit &&
                  picker.events()[0].object_id == "box" &&
                  picker.hover().object_id.empty() &&
                  picker.selected_id() == "box",
              "pick: no ray clears the hover, keeps the selection");
        check(picker.update_no_ray(true, false) &&
                  picker.events().empty(),
              "pick: no-ray press invents nothing");
        check(picker.update_no_ray(false, false) &&
                  picker.events().size() == 1 &&
                  picker.events()[0].kind == PickEventKind::kRelease &&
                  picker.events()[0].object_id.empty() &&
                  picker.selected_id() == "box",
              "pick: no-ray release reports, no click, selection kept");
        // Removing the selected object clears the selection; the
        // next update reports no spurious exit.
        check(picker.remove_object("box") &&
                  picker.selected_id().empty() &&
                  picker.hover().object_id.empty() &&
                  picker.object_count() == 1,
              "pick: removing the selected object clears selection");
        check(picker.update(kO, kX, false, false) &&
                  picker.events().empty(),
              "pick: no spurious exit after removal");
        picker.clear_objects();
        check(picker.object_count() == 0 &&
                  picker.hover().object_id.empty() &&
                  picker.selected_id().empty(),
              "pick: clear empties the list and state");

        // Nearest sphere wins; max distance gates reach.
        ObjectPicker nearest_picker;
        PickableObject far;
        far.id = "far";
        far.center[0] = 5.0;
        far.radius_m = 1.0;
        PickableObject near_obj;
        near_obj.id = "near";
        near_obj.center[0] = 3.0;
        near_obj.radius_m = 0.5;
        check(nearest_picker.add_object(far) &&
                  nearest_picker.add_object(near_obj) &&
                  nearest_picker.update(kO, kX, false, false) &&
                  nearest_picker.hover().object_id == "near" &&
                  near(nearest_picker.hover().distance_m, 2.5),
              "pick: nearest sphere wins");
        ObjectPicker short_picker(PickConfig{3.0});
        check(short_picker.add_object(box) &&
                  short_picker.update(kO, kX, false, false) &&
                  short_picker.hover().object_id.empty(),
              "pick: object past max distance is out of reach");

        // Bad update args refuse and leave the state alone.
        ObjectPicker guarded;
        check(guarded.add_object(box) &&
                  guarded.update(kO, kX, false, false) &&
                  guarded.hover().object_id == "box",
              "pick: guarded picker hovers box");
        check(!guarded.update(nullptr, kX, false, false) &&
                  !guarded.last_error().empty() &&
                  guarded.hover().object_id == "box",
              "pick: NULL ray refused, state untouched");
        check(!guarded.update(kO, kZero, false, false) &&
                  guarded.hover().object_id == "box",
              "pick: zero ray refused, state untouched");
        ObjectPicker bad_cfg(PickConfig{0.0});
        check(!bad_cfg.update(kO, kX, false, false) &&
                  !bad_cfg.last_error().empty(),
              "pick: invalid config refuses updates");

        check(std::string(ObjectPicker::event_name(
                  PickEventKind::kHoverEnter)) == "hover_enter" &&
                  std::string(ObjectPicker::event_name(
                      PickEventKind::kHoverExit)) == "hover_exit" &&
                  std::string(ObjectPicker::event_name(
                      PickEventKind::kPress)) == "press" &&
                  std::string(ObjectPicker::event_name(
                      PickEventKind::kRelease)) == "release" &&
                  std::string(ObjectPicker::event_name(
                      PickEventKind::kClick)) == "click" &&
                  std::string(ObjectPicker::event_name(
                      PickEventKind::kContext)) == "context" &&
                  std::string(ObjectPicker::event_name(
                      PickEventKind::kDeselect)) == "deselect" &&
                  std::string(ObjectPicker::event_name(
                      static_cast<PickEventKind>(99))) == "unknown",
              "pick: event names");
    }

    // --- M5 prim transform gizmo: handles + drag state machine ---
    {
        const double kO[3] = {0.0, 0.0, 0.0};
        const double kX[3] = {1.0, 0.0, 0.0};
        const double kY[3] = {0.0, 1.0, 0.0};
        const double kZ[3] = {0.0, 0.0, 1.0};
        const double kZero[3] = {0.0, 0.0, 0.0};

        // Ray/segment closest approach.
        double ray_t = 0.0;
        double seg[3] = {0.0, 0.0, 0.0};
        const double kSegA[3] = {5.0, -1.0, 0.0};
        const double kSegB[3] = {5.0, 1.0, 0.0};
        check(ray_segment_closest(kO, kX, kSegA, kSegB, &ray_t, seg) &&
                  near(ray_t, 5.0) && near3(seg, 5.0, 0.0, 0.0),
              "gizmo: ray/segment closest at 5 m");
        const double kParA[3] = {5.0, 0.0, 0.0};
        const double kParB[3] = {6.0, 0.0, 0.0};
        const double kParO[3] = {0.0, 1.0, 0.0};
        check(ray_segment_closest(kParO, kX, kParA, kParB, &ray_t, seg) &&
                  near(ray_t, 5.0) && near3(seg, 5.0, 0.0, 0.0),
              "gizmo: parallel ray/segment takes the near end");
        const double kBackA[3] = {-5.0, -1.0, 0.0};
        const double kBackB[3] = {-5.0, 1.0, 0.0};
        check(ray_segment_closest(kO, kX, kBackA, kBackB, &ray_t, seg) &&
                  near(ray_t, 0.0) && near3(seg, -5.0, 0.0, 0.0),
              "gizmo: segment behind the origin clamps the ray at 0");
        check(!ray_segment_closest(kO, kZero, kSegA, kSegB, &ray_t, seg),
              "gizmo: zero ray direction refused");
        check(!ray_segment_closest(nullptr, kX, kSegA, kSegB, &ray_t, seg),
              "gizmo: NULL ray origin refused");
        check(!ray_segment_closest(kO, kX, kSegA, kSegA, &ray_t, seg),
              "gizmo: zero-length segment refused");

        // Ray/plane hit.
        double t = 0.0;
        const double kPlane[3] = {5.0, 0.0, 0.0};
        check(ray_plane_hit(kO, kX, kPlane, kX, &t) && near(t, 5.0),
              "gizmo: ray/plane hit at 5 m");
        check(!ray_plane_hit(kO, kY, kPlane, kX, &t),
              "gizmo: ray parallel to the plane misses");
        const double kNegX[3] = {-1.0, 0.0, 0.0};
        check(!ray_plane_hit(kO, kNegX, kPlane, kX, &t),
              "gizmo: plane behind the origin misses");

        // Ray/ring hit (ring radius 0.4, tolerance 0.05, in the
        // plane through the origin perpendicular to +Z).
        double d = 0.0;
        double p[3] = {0.0, 0.0, 0.0};
        const double kRingO[3] = {0.4, 0.0, -1.0};
        check(ray_ring_hit(kRingO, kZ, kO, kZ, 0.4, 0.05, 10.0, &d, p) &&
                  near(d, 1.0) && near3(p, 0.4, 0.0, 0.0),
              "gizmo: ray on the ring hits at 1 m");
        const double kRingOff[3] = {0.2, 0.0, -1.0};
        check(!ray_ring_hit(kRingOff, kZ, kO, kZ, 0.4, 0.05, 10.0, &d, p),
              "gizmo: ray inside the ring misses");
        const double kRingEdge[3] = {0.44, 0.0, -1.0};
        check(ray_ring_hit(kRingEdge, kZ, kO, kZ, 0.4, 0.05, 10.0, &d, p) &&
                  near(d, 1.0),
              "gizmo: ray at the tolerance edge still hits");
        const double kZ2[3] = {0.0, 0.0, 2.0};
        check(ray_ring_hit(kRingO, kZ2, kO, kZ, 0.4, 0.05, 10.0, &d, p) &&
                  near(d, 1.0),
              "gizmo: non-unit direction still measures metres");
        check(!ray_ring_hit(kRingO, kZ, kO, kZero, 0.4, 0.05, 10.0, &d, p),
              "gizmo: zero ring axis refused");

        // Ray/axis-handle hit (segment origin -> +X * 0.5, radius
        // 0.05).
        const double kHandleO[3] = {0.0, 0.03, 0.0};
        check(ray_axis_handle_hit(kHandleO, kX, kO, kX, 0.5, 0.05, 10.0,
                                  &d, p) &&
                  near(d, 0.0) && near3(p, 0.0, 0.03, 0.0),
              "gizmo: ray grazing the axis handle hits at 0");
        const double kHandleFar[3] = {0.0, 0.1, 0.0};
        check(!ray_axis_handle_hit(kHandleFar, kX, kO, kX, 0.5, 0.05, 10.0,
                                   &d, p),
              "gizmo: ray outside the handle radius misses");
        const double kHandleBack[3] = {0.0, 0.03, -5.0};
        check(ray_axis_handle_hit(kHandleBack, kZ, kO, kX, 0.5, 0.05, 10.0,
                                  &d, p) &&
                  near(d, 5.0),
              "gizmo: axis handle hit at 5 m");
        check(!ray_axis_handle_hit(kHandleBack, kZ, kO, kX, 0.5, 0.05, 3.0,
                                   &d, p),
              "gizmo: axis handle past max distance misses");

        // Transform + config + handle validity.
        check(valid_prim_transform(identity_prim_transform()),
              "gizmo: identity transform valid");
        PrimTransform bad_t = identity_prim_transform();
        bad_t.scale[0] = 0.0;
        check(!valid_prim_transform(bad_t),
              "gizmo: zero scale invalid");
        bad_t = identity_prim_transform();
        bad_t.scale[1] = 65.0;
        check(!valid_prim_transform(bad_t),
              "gizmo: scale over 64 invalid");
        bad_t = identity_prim_transform();
        bad_t.rotation[3] = 0.0;
        bad_t.rotation[0] = 0.0;
        check(!valid_prim_transform(bad_t),
              "gizmo: zero rotation invalid");
        bad_t = identity_prim_transform();
        bad_t.position[2] = std::nan("");
        check(!valid_prim_transform(bad_t),
              "gizmo: non-finite position invalid");
        check(valid_gizmo_config(GizmoConfig{}),
              "gizmo: default config valid");
        GizmoConfig bad_cfg;
        bad_cfg.handle_length_m = 0.0;
        check(!valid_gizmo_config(bad_cfg),
              "gizmo: zero handle length invalid");
        bad_cfg = GizmoConfig{};
        bad_cfg.angle_snap_deg = 361.0;
        check(!valid_gizmo_config(bad_cfg),
              "gizmo: angle snap over 360 invalid");
        bad_cfg = GizmoConfig{};
        bad_cfg.min_scale = 2.0;
        bad_cfg.max_scale = 1.0;
        check(!valid_gizmo_config(bad_cfg),
              "gizmo: min scale over max scale invalid");
        GizmoHandle good_handle;
        good_handle.mode = GizmoMode::kRotate;
        good_handle.axis = GizmoAxis::kZ;
        good_handle.distance_m = 1.0;
        check(valid_gizmo_handle(good_handle),
              "gizmo: good handle valid");
        good_handle.axis = GizmoAxis::kNone;
        check(!valid_gizmo_handle(good_handle),
              "gizmo: none axis is no handle");

        // Handle picking, per mode, on a prim at the origin.
        const PrimTransform kPrim = identity_prim_transform();
        GizmoHandle handle{};
        const double kXRayO[3] = {0.4, 0.03, -1.0};
        check(gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kTranslate,
                              kXRayO, kZ, &handle) &&
                  handle.mode == GizmoMode::kTranslate &&
                  handle.axis == GizmoAxis::kX && near(handle.distance_m, 1.0),
              "gizmo: translate X handle picked");
        const double kYRayO[3] = {0.03, 0.4, -1.0};
        check(gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kTranslate,
                              kYRayO, kZ, &handle) &&
                  handle.axis == GizmoAxis::kY,
              "gizmo: translate Y handle picked");
        const double kCentreRayO[3] = {0.0, 0.0, -1.0};
        check(gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kTranslate,
                              kCentreRayO, kZ, &handle) &&
                  handle.axis == GizmoAxis::kCentre &&
                  near(handle.distance_m, 0.9),
              "gizmo: centre sphere beats the axis handles up close");
        check(gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kRotate,
                              kRingO, kZ, &handle) &&
                  handle.mode == GizmoMode::kRotate &&
                  handle.axis == GizmoAxis::kZ,
              "gizmo: rotate Z ring picked");
        const double kScaleRayO[3] = {0.5, 0.0, -1.0};
        check(gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kScale,
                              kScaleRayO, kZ, &handle) &&
                  handle.mode == GizmoMode::kScale &&
                  handle.axis == GizmoAxis::kX &&
                  near(handle.distance_m, 0.94),
              "gizmo: scale X sphere picked");
        check(gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kScale,
                              kCentreRayO, kZ, &handle) &&
                  handle.axis == GizmoAxis::kCentre,
              "gizmo: scale centre sphere picked");
        check(!gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kRotate,
                               kCentreRayO, kZ, &handle),
              "gizmo: rotate mode has no centre handle");
        const double kMissO[3] = {0.0, 0.0, -1.0};
        check(!gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kTranslate,
                               kMissO, kY, &handle),
              "gizmo: ray pointing away hits no handle");
        check(!gizmo_handle_at(kPrim, GizmoConfig{},
                               static_cast<GizmoMode>(99), kXRayO, kZ,
                               &handle),
              "gizmo: invalid mode picks nothing");
        check(!gizmo_handle_at(kPrim, GizmoConfig{}, GizmoMode::kTranslate,
                               nullptr, kZ, &handle),
              "gizmo: NULL ray picks nothing");

        // Translate along X: grab, drag +0.2, drag back to +0.1
        // (the drag is relative to the grab transform, not
        // incremental — the ray's position against the grab axis
        // line decides the offset), release. The first update
        // establishes hover + trigger state silently.
        TransformGizmo gizmo;
        check(gizmo.update(kXRayO, kZ, false) && gizmo.events().empty() &&
                  gizmo.hover().axis == GizmoAxis::kX,
              "gizmo: first update silent, X handle hovered");
        check(gizmo.update(kXRayO, kZ, false) && gizmo.events().empty(),
              "gizmo: steady hover emits nothing");
        check(gizmo.update(kXRayO, kZ, true) && gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kGrab &&
                  gizmo.events()[0].handle.axis == GizmoAxis::kX &&
                  gizmo.dragging(),
              "gizmo: press on the X handle grabs");
        const double kDragO[3] = {0.6, 0.03, -1.0};
        check(gizmo.update(kDragO, kZ, true) && gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kDrag &&
                  near(gizmo.events()[0].transform.position[0], 0.2) &&
                  near(gizmo.transform().position[0], 0.2) &&
                  near(gizmo.transform().position[1], 0.0) &&
                  near(gizmo.transform().position[2], 0.0),
              "gizmo: drag along X moves only X");
        check(gizmo.update(kDragO, kZ, true) && gizmo.events().empty(),
              "gizmo: drag with no movement emits nothing");
        const double kBackO[3] = {0.5, 0.03, -1.0};
        check(gizmo.update(kBackO, kZ, true) && gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kDrag &&
                  near(gizmo.transform().position[0], 0.1),
              "gizmo: drag back along X returns to 0.1");
        check(gizmo.update(kBackO, kZ, false) &&
                  gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kRelease &&
                  near(gizmo.events()[0].transform.position[0], 0.1) &&
                  !gizmo.dragging(),
              "gizmo: release ends the drag, transform stays");
        check(gizmo.update(kBackO, kZ, false) && gizmo.events().empty(),
              "gizmo: release with no drag is silent");

        // A press with no handle hovered grabs nothing; the
        // hover exit is still reported.
        check(gizmo.update(kMissO, kY, true) && gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kHoverExit &&
                  !gizmo.dragging(),
              "gizmo: press on empty space grabs nothing");
        check(gizmo.update(kMissO, kY, false) && gizmo.events().empty(),
              "gizmo: release after an empty press is silent");

        // Translate snap: 0.23 m of drag snaps to 0.2 m.
        GizmoConfig snap_cfg;
        snap_cfg.translate_snap_m = 0.1;
        TransformGizmo snap_gizmo(snap_cfg);
        check(snap_gizmo.update(kXRayO, kZ, false) &&
                  snap_gizmo.update(kXRayO, kZ, true) &&
                  snap_gizmo.dragging(),
              "gizmo: snap gizmo grabs X");
        const double kSnapO[3] = {0.63, 0.03, -1.0};
        check(snap_gizmo.update(kSnapO, kZ, true) &&
                  snap_gizmo.events().size() == 1 &&
                  near(snap_gizmo.transform().position[0], 0.2),
              "gizmo: translate snap rounds 0.23 to 0.2");

        // Free move on the centre sphere: the prim follows the
        // ray in the plane through the grab point.
        TransformGizmo free_gizmo;
        check(free_gizmo.update(kCentreRayO, kZ, false) &&
                  free_gizmo.hover().axis == GizmoAxis::kCentre &&
                  free_gizmo.update(kCentreRayO, kZ, true) &&
                  free_gizmo.dragging(),
              "gizmo: centre sphere grabs");
        const double kFreeO[3] = {0.2, 0.1, -1.0};
        check(free_gizmo.update(kFreeO, kZ, true) &&
                  free_gizmo.events().size() == 1 &&
                  free_gizmo.events()[0].kind == GizmoEventKind::kDrag &&
                  near3(free_gizmo.transform().position, 0.2, 0.1, 0.0),
              "gizmo: free move follows the ray in the grab plane");

        // Rotate about Z: grab the ring at +X, drag to +Y — a
        // +90 degree turn, so +X maps to +Y.
        TransformGizmo rot_gizmo;
        rot_gizmo.set_mode(GizmoMode::kRotate);
        check(rot_gizmo.update(kRingO, kZ, false) &&
                  rot_gizmo.hover().axis == GizmoAxis::kZ &&
                  rot_gizmo.update(kRingO, kZ, true) &&
                  rot_gizmo.dragging(),
              "gizmo: Z ring grabs");
        const double kRotO[3] = {0.0, 0.4, -1.0};
        double rotated[3] = {0.0, 0.0, 0.0};
        check(rot_gizmo.update(kRotO, kZ, true) &&
                  rot_gizmo.events().size() == 1 &&
                  rot_gizmo.events()[0].kind == GizmoEventKind::kDrag &&
                  rotate_vector(rot_gizmo.transform().rotation, kX,
                                rotated) &&
                  near3(rotated, 0.0, 1.0, 0.0),
              "gizmo: 90 degree Z drag maps +X to +Y");
        check(rot_gizmo.update(kRotO, kZ, false) &&
                  rot_gizmo.events().size() == 1 &&
                  rot_gizmo.events()[0].kind == GizmoEventKind::kRelease,
              "gizmo: rotate release ends the drag");

        // Angle snap: an 80 degree drag snaps to 90 at a 45
        // degree step.
        GizmoConfig angle_cfg;
        angle_cfg.angle_snap_deg = 45.0;
        TransformGizmo angle_gizmo(angle_cfg);
        angle_gizmo.set_mode(GizmoMode::kRotate);
        const double kSnap80O[3] = {0.06945927139825807, 0.393923101204719,
                                    -1.0};
        check(angle_gizmo.update(kRingO, kZ, false) &&
                  angle_gizmo.update(kRingO, kZ, true) &&
                  angle_gizmo.update(kSnap80O, kZ, true) &&
                  angle_gizmo.events().size() == 1 &&
                  rotate_vector(angle_gizmo.transform().rotation, kX,
                                rotated) &&
                  near3(rotated, 0.0, 1.0, 0.0),
              "gizmo: angle snap rounds 80 degrees to 90");

        // Scale along X: grab the sphere at 0.5 m, drag the ray
        // to 1.0 m — factor 2.
        TransformGizmo scale_gizmo;
        scale_gizmo.set_mode(GizmoMode::kScale);
        check(scale_gizmo.update(kScaleRayO, kZ, false) &&
                  scale_gizmo.hover().axis == GizmoAxis::kX &&
                  scale_gizmo.update(kScaleRayO, kZ, true) &&
                  scale_gizmo.dragging(),
              "gizmo: scale X sphere grabs");
        const double kScaleO[3] = {1.0, 0.0, -1.0};
        check(scale_gizmo.update(kScaleO, kZ, true) &&
                  scale_gizmo.events().size() == 1 &&
                  scale_gizmo.events()[0].kind == GizmoEventKind::kDrag &&
                  near3(scale_gizmo.transform().scale, 2.0, 1.0, 1.0),
              "gizmo: scale X doubles only X");
        const double kClampO[3] = {100.0, 0.0, -1.0};
        check(scale_gizmo.update(kClampO, kZ, true) &&
                  near(scale_gizmo.transform().scale[0], 64.0),
              "gizmo: scale clamps at max 64");
        check(scale_gizmo.update(kScaleRayO, kZ, false) &&
                  scale_gizmo.events().size() == 1 &&
                  scale_gizmo.events()[0].kind == GizmoEventKind::kRelease,
              "gizmo: scale release ends the drag");

        // Uniform scale on the centre sphere: the reference is
        // the controller's distance from the centre at the grab
        // (1.0 m); pulling the hand to 2.0 m doubles the prim,
        // and holding still there rescales nothing.
        TransformGizmo uni_gizmo;
        uni_gizmo.set_mode(GizmoMode::kScale);
        check(uni_gizmo.update(kCentreRayO, kZ, false) &&
                  uni_gizmo.hover().axis == GizmoAxis::kCentre &&
                  uni_gizmo.update(kCentreRayO, kZ, true) &&
                  uni_gizmo.dragging(),
              "gizmo: uniform scale grabs the centre");
        const double kUniO[3] = {0.0, 0.0, -2.0};
        check(uni_gizmo.update(kUniO, kZ, true) &&
                  uni_gizmo.events().size() == 1 &&
                  near(uni_gizmo.transform().scale[0], 2.0) &&
                  near(uni_gizmo.transform().scale[1], 2.0) &&
                  near(uni_gizmo.transform().scale[2], 2.0),
              "gizmo: uniform scale doubles all axes at 2 m");
        check(uni_gizmo.update(kUniO, kZ, true) &&
                  uni_gizmo.events().empty() &&
                  near(uni_gizmo.transform().scale[0], 2.0),
              "gizmo: holding still during uniform scale is stable");

        // No ray mid-drag: the drag ends with a release, the
        // transform stays, and no drag is invented after. The
        // prim sits at +0.1 from the first drag, so dragging the
        // ray to 0.6 m lands it at +0.3.
        check(gizmo.update(kXRayO, kZ, false) &&
                  gizmo.update(kXRayO, kZ, true) && gizmo.dragging() &&
                  gizmo.update(kDragO, kZ, true) &&
                  near(gizmo.transform().position[0], 0.3),
              "gizmo: second drag reaches 0.3");
        check(gizmo.update_no_ray(true) && gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kRelease &&
                  near(gizmo.transform().position[0], 0.3) &&
                  !gizmo.dragging(),
              "gizmo: no ray mid-drag releases, transform stays");
        check(gizmo.update_no_ray(true) && gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kHoverExit &&
                  gizmo.hover().axis == GizmoAxis::kNone,
              "gizmo: no-ray hover clears after the drag ended");
        check(gizmo.update_no_ray(false) && gizmo.events().empty(),
              "gizmo: no-ray release after the drag ended is silent");

        // Retargeting cancels a drag and clears the hover; the
        // next update re-establishes it (with an enter, since
        // the first-update silence is spent).
        PrimTransform moved = identity_prim_transform();
        moved.position[0] = 3.0;
        check(gizmo.update(kXRayO, kZ, true) && gizmo.dragging(),
              "gizmo: third drag starts");
        gizmo.set_transform(moved);
        check(!gizmo.dragging() && gizmo.hover().axis == GizmoAxis::kNone &&
                  near(gizmo.transform().position[0], 3.0),
              "gizmo: retarget cancels the drag, clears the hover");
        const double kMovedRayO[3] = {3.4, 0.03, -1.0};
        check(gizmo.update(kMovedRayO, kZ, false) &&
                  gizmo.events().size() == 1 &&
                  gizmo.events()[0].kind == GizmoEventKind::kHoverEnter &&
                  gizmo.events()[0].handle.axis == GizmoAxis::kX,
              "gizmo: hover re-enters on the retargeted prim");
        PrimTransform bad_retarget = identity_prim_transform();
        bad_retarget.scale[0] = 0.0;
        gizmo.set_transform(bad_retarget);
        check(!gizmo.last_error().empty() &&
                  near(gizmo.transform().position[0], 3.0),
              "gizmo: invalid retarget refused, transform kept");
        gizmo.cancel_drag();
        check(!gizmo.dragging(), "gizmo: cancel_drag is a no-op when idle");

        // Bad update args refuse and leave the state alone.
        TransformGizmo guarded;
        check(guarded.update(kXRayO, kZ, false) &&
                  guarded.hover().axis == GizmoAxis::kX,
              "gizmo: guarded gizmo hovers X");
        check(!guarded.update(nullptr, kZ, false) &&
                  !guarded.last_error().empty() &&
                  guarded.hover().axis == GizmoAxis::kX,
              "gizmo: NULL ray refused, state untouched");
        check(!guarded.update(kXRayO, kZero, false) &&
                  guarded.hover().axis == GizmoAxis::kX,
              "gizmo: zero ray refused, state untouched");
        GizmoConfig bad_max;
        bad_max.max_distance_m = 0.0;
        TransformGizmo bad_cfg_gizmo(bad_max);
        check(!bad_cfg_gizmo.update(kXRayO, kZ, false) &&
                  !bad_cfg_gizmo.last_error().empty(),
              "gizmo: invalid config refuses updates");

        check(std::string(TransformGizmo::event_name(
                  GizmoEventKind::kHoverEnter)) == "hover_enter" &&
                  std::string(TransformGizmo::event_name(
                      GizmoEventKind::kHoverExit)) == "hover_exit" &&
                  std::string(TransformGizmo::event_name(
                      GizmoEventKind::kGrab)) == "grab" &&
                  std::string(TransformGizmo::event_name(
                      GizmoEventKind::kRelease)) == "release" &&
                  std::string(TransformGizmo::event_name(
                      GizmoEventKind::kDrag)) == "drag" &&
                  std::string(TransformGizmo::event_name(
                      static_cast<GizmoEventKind>(99))) == "unknown",
              "gizmo: event names");
        check(std::string(TransformGizmo::mode_name(GizmoMode::kTranslate)) ==
                      "translate" &&
                  std::string(TransformGizmo::mode_name(GizmoMode::kRotate)) ==
                      "rotate" &&
                  std::string(TransformGizmo::mode_name(GizmoMode::kScale)) ==
                      "scale" &&
                  std::string(TransformGizmo::mode_name(
                      static_cast<GizmoMode>(99))) == "unknown",
              "gizmo: mode names");
        check(std::string(TransformGizmo::axis_name(GizmoAxis::kX)) == "x" &&
                  std::string(TransformGizmo::axis_name(GizmoAxis::kY)) ==
                      "y" &&
                  std::string(TransformGizmo::axis_name(GizmoAxis::kZ)) ==
                      "z" &&
                  std::string(TransformGizmo::axis_name(
                      GizmoAxis::kCentre)) == "centre" &&
                  std::string(TransformGizmo::axis_name(
                      GizmoAxis::kNone)) == "none" &&
                  std::string(TransformGizmo::axis_name(
                      static_cast<GizmoAxis>(99))) == "unknown",
              "gizmo: axis names");
    }

    // --- M5 inventory in VR: tree walk + wear state machine -------
    {
        auto inv_item = [](const char* id, const char* name,
                           InventoryItemType type, const char* parent) {
            InventoryItem item;
            item.id = id;
            item.name = name;
            item.type = type;
            item.parent_id = parent;
            return item;
        };

        // Item + config validity.
        check(valid_inventory_item(
                  inv_item("a", "Shirt", InventoryItemType::kClothing, "")),
              "inv: valid item accepted");
        check(!valid_inventory_item(
                  inv_item("", "Shirt", InventoryItemType::kClothing, "")),
              "inv: empty id refused");
        check(!valid_inventory_item(inv_item(
                  std::string(129, 'x').c_str(), "Shirt",
                  InventoryItemType::kClothing, "")),
              "inv: overlong id refused");
        check(!valid_inventory_item(
                  inv_item("a", "", InventoryItemType::kClothing, "")),
              "inv: empty name refused");
        check(!valid_inventory_item(inv_item(
                  "a", std::string(129, 'x').c_str(),
                  InventoryItemType::kClothing, "")),
              "inv: overlong name refused");
        check(!valid_inventory_item(inv_item(
                  "a", "Shirt", static_cast<InventoryItemType>(99), "")),
              "inv: unknown type refused");
        check(!valid_inventory_item(inv_item(
                  "a", "Shirt", InventoryItemType::kClothing,
                  std::string(129, 'x').c_str())),
              "inv: overlong parent refused");
        check(valid_inventory_config(InventoryConfig()),
              "inv: default config valid");
        check(!valid_inventory_config(InventoryConfig{0}),
              "inv: max 0 refused");
        check(!valid_inventory_config(InventoryConfig{65537}),
              "inv: max 65537 refused");

        // Cap: a 2-item browser refuses the third add.
        {
            InventoryBrowser capped(InventoryConfig{2});
            check(capped.add_item(inv_item("c1", "One",
                                           InventoryItemType::kFolder, "")) &&
                      capped.add_item(inv_item("c2", "Two",
                                               InventoryItemType::kFolder, "")),
                  "inv: cap allows two adds");
            check(!capped.add_item(inv_item("c3", "Three",
                                            InventoryItemType::kFolder, "")) &&
                      capped.count() == 2 &&
                      !capped.last_error().empty(),
                  "inv: third add refused at cap");
        }

        InventoryBrowser browser;
        check(browser.add_item(inv_item("inv", "My Inventory",
                                        InventoryItemType::kFolder, "")) &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kItemAdded &&
                  browser.events()[0].item_id == "inv" &&
                  browser.count() == 1,
              "inv: root folder add + event");
        check(browser.add_item(inv_item("obj", "Objects",
                                        InventoryItemType::kFolder, "")) &&
                  browser.add_item(inv_item(
                      "shirt", "Shirt", InventoryItemType::kClothing,
                      "inv")) &&
                  browser.add_item(inv_item(
                      "skin", "Skin", InventoryItemType::kBodyPart,
                      "inv")) &&
                  browser.add_item(inv_item(
                      "chair", "Chair", InventoryItemType::kObject,
                      "obj")) &&
                  browser.add_item(inv_item(
                      "box", "Box", InventoryItemType::kObject, "obj")) &&
                  browser.add_item(inv_item(
                      "tex", "Texture", InventoryItemType::kTexture,
                      "obj")) &&
                  browser.add_item(inv_item(
                      "sub", "Sub", InventoryItemType::kFolder, "inv")) &&
                  browser.add_item(inv_item(
                      "hat", "Hat", InventoryItemType::kObject, "sub")),
              "inv: tree built");
        check(!browser.add_item(inv_item("shirt", "Shirt 2",
                                         InventoryItemType::kClothing,
                                         "inv")) &&
                  browser.count() == 9,
              "inv: duplicate id refused, count unchanged");
        check(!browser.add_item(inv_item("ghost", "Ghost",
                                         InventoryItemType::kFolder,
                                         "nope")) &&
                  browser.count() == 9,
              "inv: unknown parent refused");
        check(!browser.add_item(inv_item("under-shirt", "Under",
                                         InventoryItemType::kClothing,
                                         "shirt")) &&
                  browser.count() == 9,
              "inv: non-folder parent refused");

        // children_of: folders first, then name order; root level.
        std::vector<InventoryItem> kids;
        check(browser.children_of("", &kids) && kids.size() == 2 &&
                  kids[0].id == "inv" && kids[1].id == "obj",
              "inv: root children folders first, name order");
        check(browser.children_of("obj", &kids) && kids.size() == 3 &&
                  kids[0].id == "box" && kids[1].id == "chair" &&
                  kids[2].id == "tex",
              "inv: folder children in name order");
        check(browser.children_of("inv", &kids) && kids.size() == 3 &&
                  kids[0].id == "sub" && kids[1].id == "shirt" &&
                  kids[2].id == "skin",
              "inv: folder child before items");
        std::vector<InventoryItem> untouched;
        untouched.push_back(
            inv_item("keep", "Keep", InventoryItemType::kFolder, ""));
        check(!browser.children_of("nope", &untouched) &&
                  untouched.size() == 1 && untouched[0].id == "keep",
              "inv: unknown parent leaves output alone");
        check(!browser.children_of("shirt", &kids),
              "inv: non-folder parent refused");
        check(!browser.children_of("", nullptr),
              "inv: NULL output refused");

        // path_to: breadcrumb names, root to item.
        std::vector<std::string> path;
        check(browser.path_to("hat", &path) && path.size() == 3 &&
                  path[0] == "My Inventory" && path[1] == "Sub" &&
                  path[2] == "Hat",
              "inv: nested path names");
        check(browser.path_to("inv", &path) && path.size() == 1 &&
                  path[0] == "My Inventory",
              "inv: root item path is itself");
        check(!browser.path_to("nope", &path),
              "inv: unknown path refused");

        // Reads.
        InventoryItem read_back;
        check(browser.has_item("shirt") && !browser.has_item("nope") &&
                  browser.item("shirt", &read_back) &&
                  read_back.name == "Shirt" &&
                  read_back.type == InventoryItemType::kClothing,
              "inv: has/item reads");
        check(!browser.item("nope", &read_back) &&
                  !browser.item("shirt", nullptr),
              "inv: unknown / NULL item read refused");

        // Navigation: open / up / root / visible list.
        check(browser.open_folder("inv") &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kFolderOpened &&
                  browser.current_folder() == "inv",
              "inv: open folder + event");
        check(!browser.open_folder("shirt") &&
                  browser.current_folder() == "inv",
              "inv: open non-folder refused, folder kept");
        check(!browser.open_folder("nope") &&
                  browser.current_folder() == "inv",
              "inv: open unknown refused, folder kept");
        check(browser.open_folder("sub") &&
                  browser.current_folder() == "sub" &&
                  browser.visible_items().size() == 1 &&
                  browser.visible_items()[0].id == "hat",
              "inv: open subfolder, panel list is its child");
        check(browser.go_up() && browser.current_folder() == "inv" &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kFolderOpened &&
                  browser.events()[0].item_id == "inv",
              "inv: go up to parent + event");
        check(browser.go_up() && browser.current_folder().empty() &&
                  browser.events().size() == 1 &&
                  browser.events()[0].item_id.empty(),
              "inv: go up to root, empty event id");
        check(browser.go_up() && browser.current_folder().empty() &&
                  browser.events().empty(),
              "inv: go up at root is a silent no-op");
        check(browser.go_root() && browser.events().empty(),
              "inv: go root at root is a silent no-op");
        check(browser.open_folder("obj") && browser.go_root() &&
                  browser.current_folder().empty() &&
                  browser.events().size() == 1 &&
                  browser.events()[0].item_id.empty(),
              "inv: go root from a folder + event");

        // move_item: ok, no-op, and every refusal.
        check(browser.move_item("hat", "obj") &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kItemMoved &&
                  browser.events()[0].item_id == "hat" &&
                  browser.events()[0].previous_parent_id == "sub" &&
                  browser.path_to("hat", &path) && path.size() == 2 &&
                  path[0] == "Objects" && path[1] == "Hat",
              "inv: move carries previous parent, path updates");
        check(browser.move_item("hat", "obj") && browser.events().empty(),
              "inv: move to same parent is a silent no-op");
        check(!browser.move_item("inv", "inv") &&
                  browser.item("inv", &read_back) &&
                  read_back.parent_id.empty(),
              "inv: move into itself refused");
        check(!browser.move_item("inv", "sub") &&
                  browser.item("sub", &read_back) &&
                  read_back.parent_id == "inv",
              "inv: move into a descendant refused");
        check(!browser.move_item("hat", "shirt"),
              "inv: move into a non-folder refused");
        check(!browser.move_item("hat", "nope"),
              "inv: move into unknown parent refused");
        check(!browser.move_item("nope", "obj"),
              "inv: move unknown id refused");

        // Wear: types, duplicates, unknowns; order is wear order.
        check(browser.wear("shirt") && browser.events().size() == 1 &&
                  browser.events()[0].kind == InventoryEventKind::kWorn &&
                  browser.is_worn("shirt"),
              "inv: wear clothing + event");
        check(browser.wear("skin") && browser.is_worn("skin") &&
                  browser.worn_items().size() == 2 &&
                  browser.worn_items()[0] == "shirt" &&
                  browser.worn_items()[1] == "skin",
              "inv: wear bodypart, wear order kept");
        check(!browser.wear("chair") && browser.worn_items().size() == 2,
              "inv: wear object refused");
        check(!browser.wear("tex") && browser.worn_items().size() == 2,
              "inv: wear texture refused");
        check(!browser.wear("inv") && browser.worn_items().size() == 2,
              "inv: wear folder refused");
        check(!browser.wear("shirt") && browser.worn_items().size() == 2,
              "inv: wear already-worn refused");
        check(!browser.wear("nope"),
              "inv: wear unknown refused");

        // Attach: points, replacement, moves, refusals.
        check(browser.attach("chair", 1) &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kAttached &&
                  browser.events()[0].attach_point == 1 &&
                  browser.attach_point_of("chair") == 1 &&
                  browser.is_attached("chair"),
              "inv: attach object + event with point");
        check(!browser.attach("chair", 1) &&
                  browser.attach_point_of("chair") == 1,
              "inv: attach same point refused");
        check(!browser.attach("box", 0) && !browser.attach("box", 41) &&
                  browser.attach_point_of("box") == 0,
              "inv: attach point out of range refused");
        check(!browser.attach("shirt", 2),
              "inv: attach clothing refused");
        check(!browser.attach("nope", 2),
              "inv: attach unknown refused");
        check(browser.attach("box", 1) && browser.events().size() == 2 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kDetached &&
                  browser.events()[0].item_id == "chair" &&
                  browser.events()[1].kind ==
                      InventoryEventKind::kAttached &&
                  browser.events()[1].item_id == "box" &&
                  browser.attach_point_of("box") == 1 &&
                  !browser.is_attached("chair") &&
                  browser.attached_items().size() == 1 &&
                  browser.attached_items()[0] == "box",
              "inv: occupied point detaches occupant first");
        check(browser.attach("box", 2) && browser.events().size() == 2 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kDetached &&
                  browser.events()[1].kind ==
                      InventoryEventKind::kAttached &&
                  browser.attach_point_of("box") == 2,
              "inv: move to a new point detaches + attaches");

        // Detach: worn, attached, refusals.
        check(browser.detach("shirt") &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kDetached &&
                  !browser.is_worn("shirt") && browser.is_worn("skin"),
              "inv: detach worn + event");
        check(browser.detach("box") && !browser.is_attached("box") &&
                  browser.attach_point_of("box") == 0,
              "inv: detach attached + event");
        check(!browser.detach("shirt") && !browser.detach("nope"),
              "inv: detach not-worn / unknown refused");

        // Rez: objects only, no state change beyond the event.
        check(browser.rez("chair") && browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kRezzed &&
                  browser.has_item("chair") && browser.count() == 9,
              "inv: rez object + event, item stays");
        check(!browser.rez("shirt") && !browser.rez("inv") &&
                  !browser.rez("nope"),
              "inv: rez non-object / unknown refused");

        // Remove: leaf, subtree unwear, current-folder fallback.
        check(browser.wear("shirt") && browser.open_folder("sub"),
              "inv: setup for removal tests");
        check(browser.remove_item("tex") &&
                  browser.events().size() == 1 &&
                  browser.events()[0].kind ==
                      InventoryEventKind::kItemRemoved &&
                  browser.events()[0].item_id == "tex" &&
                  !browser.has_item("tex") && browser.count() == 8,
              "inv: remove leaf + event");
        check(browser.remove_item("inv") && !browser.has_item("inv") &&
                  !browser.has_item("sub") && !browser.has_item("shirt") &&
                  !browser.has_item("skin") && !browser.is_worn("shirt") &&
                  !browser.is_worn("skin") &&
                  browser.current_folder().empty() &&
                  browser.count() == 4,
              "inv: remove folder drops subtree, unwears, resets nav");
        check(!browser.remove_item("inv") && browser.count() == 4,
              "inv: remove unknown refused, count unchanged");

        // Names.
        check(std::string(InventoryBrowser::event_name(
                  InventoryEventKind::kItemAdded)) == "item_added" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kItemRemoved)) ==
                      "item_removed" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kItemMoved)) == "item_moved" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kFolderOpened)) ==
                      "folder_opened" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kWorn)) == "worn" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kDetached)) == "detached" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kAttached)) == "attached" &&
                  std::string(InventoryBrowser::event_name(
                      InventoryEventKind::kRezzed)) == "rezzed" &&
                  std::string(InventoryBrowser::event_name(
                      static_cast<InventoryEventKind>(99))) == "unknown",
              "inv: event names");
        check(std::string(InventoryBrowser::item_type_name(
                  InventoryItemType::kFolder)) == "folder" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kObject)) == "object" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kClothing)) == "clothing" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kBodyPart)) == "bodypart" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kTexture)) == "texture" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kScript)) == "script" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kNotecard)) == "notecard" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kLandmark)) == "landmark" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kGesture)) == "gesture" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kSound)) == "sound" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kAnimation)) == "animation" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kCallingCard)) ==
                      "callingcard" &&
                  std::string(InventoryBrowser::item_type_name(
                      InventoryItemType::kOther)) == "other" &&
                  std::string(InventoryBrowser::item_type_name(
                      static_cast<InventoryItemType>(99))) == "unknown",
              "inv: item type names");
    }

    // --- M5 search / directory + landmarks ---------------------------
    {
        auto entry = [](const char* id, const char* name,
                        DirectoryEntryKind kind, const char* description,
                        const char* region, bool has_position,
                        double x, double y, double z) {
            DirectoryEntry e;
            e.id = id;
            e.name = name;
            e.kind = kind;
            e.description = description;
            e.region = region;
            e.has_position = has_position;
            e.position[0] = x;
            e.position[1] = y;
            e.position[2] = z;
            return e;
        };
        auto place = [&entry](const char* id, const char* name) {
            return entry(id, name, DirectoryEntryKind::kPlace, "", "", true,
                         128.0, 128.0, 25.0);
        };

        // Entry + config validity.
        check(valid_directory_entry(place("p1", "Caledon")),
              "search: valid entry accepted");
        check(!valid_directory_entry(
                  entry("", "Caledon", DirectoryEntryKind::kPlace, "", "",
                        false, 0.0, 0.0, 0.0)),
              "search: empty id refused");
        check(!valid_directory_entry(entry(
                  std::string(129, 'x').c_str(), "Caledon",
                  DirectoryEntryKind::kPlace, "", "", false, 0.0, 0.0, 0.0)),
              "search: overlong id refused");
        check(!valid_directory_entry(
                  entry("p1", "", DirectoryEntryKind::kPlace, "", "", false,
                        0.0, 0.0, 0.0)),
              "search: empty name refused");
        check(!valid_directory_entry(entry(
                  "p1", std::string(129, 'x').c_str(),
                  DirectoryEntryKind::kPlace, "", "", false, 0.0, 0.0, 0.0)),
              "search: overlong name refused");
        check(!valid_directory_entry(entry(
                  "p1", "Caledon", static_cast<DirectoryEntryKind>(99), "", "",
                  false, 0.0, 0.0, 0.0)),
              "search: unknown kind refused");
        check(!valid_directory_entry(entry(
                  "p1", "Caledon", DirectoryEntryKind::kPlace,
                  std::string(513, 'd').c_str(), "", false, 0.0, 0.0, 0.0)),
              "search: overlong description refused");
        check(!valid_directory_entry(entry(
                  "p1", "Caledon", DirectoryEntryKind::kPlace, "",
                  std::string(129, 'r').c_str(), false, 0.0, 0.0, 0.0)),
              "search: overlong region refused");
        check(!valid_directory_entry(entry("p1", "Caledon",
                                           DirectoryEntryKind::kPlace, "", "",
                                           true, -1.0, 128.0, 25.0)),
              "search: x below region refused");
        check(!valid_directory_entry(entry("p1", "Caledon",
                                           DirectoryEntryKind::kPlace, "", "",
                                           true, 128.0, 257.0, 25.0)),
              "search: y above region refused");
        check(!valid_directory_entry(entry("p1", "Caledon",
                                           DirectoryEntryKind::kPlace, "", "",
                                           true, 128.0, 128.0, 5000.0)),
              "search: z above range refused");
        check(!valid_directory_entry(entry("p1", "Caledon",
                                           DirectoryEntryKind::kPlace, "", "",
                                           true, 128.0, 128.0,
                                           std::nan(""))),
              "search: non-finite z refused");
        check(valid_directory_entry(entry("p1", "Caledon",
                                          DirectoryEntryKind::kPlace, "", "",
                                          false, 0.0, 0.0, 0.0)),
              "search: place without position accepted");
        check(valid_search_config(SearchConfig()),
              "search: default config valid");
        check(!valid_search_config(SearchConfig{0, 50, 128}),
              "search: max entries 0 refused");
        check(!valid_search_config(SearchConfig{10000, 0, 128}),
              "search: max results 0 refused");
        check(!valid_search_config(SearchConfig{10000, 501, 128}),
              "search: max results past cap refused");
        check(!valid_search_config(SearchConfig{10000, 50, 0}),
              "search: max query 0 refused");
        check(!valid_search_config(SearchConfig{10000, 50, 513}),
              "search: max query past cap refused");
        check(std::string(SearchDirectory::entry_kind_name(
                  DirectoryEntryKind::kPerson)) == "person" &&
                  std::string(SearchDirectory::entry_kind_name(
                      DirectoryEntryKind::kPlace)) == "place" &&
                  std::string(SearchDirectory::entry_kind_name(
                      DirectoryEntryKind::kEvent)) == "event" &&
                  std::string(SearchDirectory::entry_kind_name(
                      static_cast<DirectoryEntryKind>(99))) == "unknown",
              "search: kind names");

        // Add / remove / duplicate / cap.
        {
            SearchDirectory dir(SearchConfig{3, 50, 128});
            check(dir.add_entry(place("p1", "Caledon")) &&
                      dir.add_entry(place("p2", "Bay City")) &&
                      dir.count() == 2,
                  "search: adds count");
            check(!dir.add_entry(place("p1", "Caledon")),
                  "search: duplicate id refused");
            check(dir.add_entry(place("p3", "Caledon")) &&
                      dir.count() == 3,
                  "search: duplicate name allowed across ids");
            check(!dir.add_entry(place("p4", "Fourth")),
                  "search: cap refused");
            check(!dir.remove_entry("nope"),
                  "search: unknown remove refused");
            check(dir.remove_entry("p3") && dir.count() == 2,
                  "search: remove drops entry");
            DirectoryEntry found;
            check(dir.entry("p1", &found) && found.name == "Caledon",
                  "search: entry lookup");
            check(!dir.entry("p3", &found),
                  "search: removed entry lookup misses");
            check(dir.has_entry("p2") && !dir.has_entry("p3"),
                  "search: has_entry");
        }

        // Ranking: name matches first, then description-only;
        // name ascending, id breaks ties; case-insensitive.
        {
            SearchDirectory dir;
            dir.add_entry(entry("e1", "Zebra Club",
                                DirectoryEntryKind::kEvent,
                                "dancing at the bay", "", false, 0, 0, 0));
            dir.add_entry(entry("p1", "Bay City",
                                DirectoryEntryKind::kPlace,
                                "a shopping town", "Bay City", true, 10, 10,
                                20));
            dir.add_entry(entry("p2", "Bayview",
                                DirectoryEntryKind::kPlace, "", "Bayview",
                                true, 20, 20, 20));
            dir.add_entry(entry("a1", "Alice",
                                DirectoryEntryKind::kPerson,
                                "lives near the bay", "", false, 0, 0, 0));
            dir.add_entry(entry("a2", "bay keeper",
                                DirectoryEntryKind::kPerson, "", "", false, 0,
                                0, 0));
            check(dir.search("BAY"), "search: query runs");
            check(dir.results().size() == 5,
                  "search: all matches returned");
            check(dir.results()[0].id == "p1" &&
                      dir.results()[1].id == "p2" &&
                      dir.results()[2].id == "a2",
                  "search: name matches first, name order");
            check(dir.results()[3].id == "a1" &&
                      dir.results()[4].id == "e1",
                  "search: description-only matches last, name order");
            check(dir.search_kind("bay", DirectoryEntryKind::kPlace),
                  "search: kind-filtered query runs");
            check(dir.results().size() == 2 &&
                      dir.results()[0].id == "p1" &&
                      dir.results()[1].id == "p2",
                  "search: kind filter keeps only places");
            check(dir.search_kind("bay", DirectoryEntryKind::kPerson),
                  "search: person filter runs");
            check(dir.results().size() == 2 &&
                      dir.results()[0].id == "a2",
                  "search: person filter keeps only people");
            check(dir.search("zzz") && dir.results().empty(),
                  "search: no match is empty results, not an error");
        }

        // Query refusals leave the previous results alone.
        {
            SearchDirectory dir;
            dir.add_entry(place("p1", "Caledon"));
            check(dir.search("caledon") && dir.results().size() == 1,
                  "search: baseline search runs");
            check(!dir.search(""), "search: empty query refused");
            check(!dir.search("   \t"), "search: whitespace query refused");
            check(!dir.search(std::string(129, 'q')),
                  "search: overlong query refused");
            check(dir.results().size() == 1 &&
                      dir.results()[0].id == "p1",
                  "search: refused search leaves results alone");
        }

        // Result cap + snapshot semantics.
        {
            SearchDirectory dir(SearchConfig{100, 2, 128});
            dir.add_entry(place("p1", "Alpha Bay"));
            dir.add_entry(place("p2", "Beta Bay"));
            dir.add_entry(place("p3", "Gamma Bay"));
            check(dir.search("bay") && dir.results().size() == 2,
                  "search: results capped");
            check(dir.results()[0].id == "p1" &&
                      dir.results()[1].id == "p2",
                  "search: cap keeps the best-ranked");
            dir.add_entry(place("p0", "Aardvark Bay"));
            dir.remove_entry("p1");
            check(dir.results().size() == 2 &&
                      dir.results()[0].id == "p1",
                  "search: results are a snapshot until re-searched");
            check(dir.search("bay") && dir.results().size() == 2 &&
                      dir.results()[0].id == "p0" &&
                      dir.results()[1].id == "p2",
                  "search: re-search picks up the new entry");
        }

        // Landmark validity + config.
        auto mark = [](const char* id, const char* name,
                       const char* region, double x, double y, double z) {
            Landmark m;
            m.id = id;
            m.name = name;
            m.region = region;
            m.position[0] = x;
            m.position[1] = y;
            m.position[2] = z;
            return m;
        };
        check(valid_landmark(mark("l1", "Home", "Caledon", 128, 128, 25)),
              "search: valid landmark accepted");
        check(!valid_landmark(mark("", "Home", "Caledon", 128, 128, 25)),
              "search: landmark empty id refused");
        check(!valid_landmark(mark("l1", "", "Caledon", 128, 128, 25)),
              "search: landmark empty name refused");
        check(!valid_landmark(mark("l1", "Home", "", 128, 128, 25)),
              "search: landmark empty region refused");
        check(!valid_landmark(mark("l1", "Home", "Caledon", 300, 128, 25)),
              "search: landmark x outside region refused");
        check(!valid_landmark(mark("l1", "Home", "Caledon", 128, 128,
                                  std::nan(""))),
              "search: landmark non-finite z refused");
        check(valid_landmark_config(LandmarkConfig()),
              "search: default landmark config valid");
        check(!valid_landmark_config(LandmarkConfig{0}),
              "search: max landmarks 0 refused");
        check(!valid_landmark_config(LandmarkConfig{4097}),
              "search: max landmarks past cap refused");

        // Landmark store: add / duplicate / remove / rename / list.
        {
            LandmarkStore store(LandmarkConfig{2});
            check(store.add_landmark(mark("l1", "Home", "Caledon", 128, 128,
                                         25)) &&
                      store.add_landmark(mark("l2", "Shop", "Bay City", 10,
                                             20, 30)) &&
                      store.count() == 2,
                  "search: landmarks add and count");
            check(!store.add_landmark(mark("l1", "Other", "Caledon", 1, 1,
                                          1)),
                  "search: duplicate landmark id refused");
            check(!store.add_landmark(mark("l3", "Home", "Caledon", 1, 1, 1)),
                  "search: duplicate landmark name refused");
            check(!store.add_landmark(mark("l3", "Third", "Caledon", 1, 1,
                                          1)),
                  "search: landmark cap refused");
            check(store.landmarks().size() == 2 &&
                      store.landmarks()[0].name == "Home" &&
                      store.landmarks()[1].name == "Shop",
                  "search: landmarks listed name order");
            check(!store.remove_landmark("nope"),
                  "search: unknown landmark remove refused");
            check(store.remove_landmark("l2") && store.count() == 1,
                  "search: landmark remove drops it");
            check(store.rename_landmark("l1", "Home Base"),
                  "search: rename moves the name");
            Landmark found;
            check(store.landmark_named("Home Base", &found) &&
                      found.id == "l1",
                  "search: landmark lookup by name");
            check(!store.landmark_named("Shop", &found),
                  "search: removed landmark lookup misses");
            check(store.rename_landmark("l1", "Home Base"),
                  "search: rename to the same name is a no-op");
            store.add_landmark(mark("l2", "Shop", "Bay City", 10, 20, 30));
            check(!store.rename_landmark("l1", "Shop"),
                  "search: rename onto another name refused");
            check(!store.rename_landmark("nope", "X"),
                  "search: rename of unknown refused");
            check(!store.rename_landmark("l1", ""),
                  "search: rename to empty refused");
            check(store.landmark("l1", &found) && found.name == "Home Base",
                  "search: landmark lookup by id");
            check(!store.landmark("nope", &found),
                  "search: unknown landmark lookup misses");
            check(store.has_landmark("l1") && !store.has_landmark("nope"),
                  "search: has_landmark");
        }

        // Teleport target: the feet position the rig moves to.
        {
            LandmarkStore store;
            store.add_landmark(mark("l1", "Home", "Caledon", 100, 200, 25));
            double target[3] = {0.0, 0.0, 0.0};
            check(store.teleport_target("l1", target) &&
                      target[0] == 100.0 && target[1] == 200.0 &&
                      target[2] == 25.0,
                  "search: teleport target is the landmark position");
            target[0] = 9.0;
            check(!store.teleport_target("nope", target) &&
                      target[0] == 9.0,
                  "search: unknown teleport target refused, out untouched");
            check(!store.teleport_target("l1", nullptr),
                  "search: null teleport output refused");
        }
    }

    // --- M5 avatar appearance / wearables -------------------------
    {
        auto wear = [](const char* id, const char* name, WearableSlot slot) {
            Wearable w;
            w.id = id;
            w.name = name;
            w.slot = slot;
            return w;
        };
        // Slot names + body-part split.
        check(std::string(wearable_slot_name(WearableSlot::kShape)) ==
                  "shape",
              "appearance: shape slot named");
        check(std::string(wearable_slot_name(WearableSlot::kTattoo)) ==
                  "tattoo",
              "appearance: tattoo slot named");
        check(std::string(wearable_slot_name(
                  static_cast<WearableSlot>(99))) == "unknown",
              "appearance: unknown slot named unknown");
        check(is_body_part(WearableSlot::kShape) &&
                  is_body_part(WearableSlot::kSkin) &&
                  is_body_part(WearableSlot::kHair) &&
                  is_body_part(WearableSlot::kEyes) &&
                  !is_body_part(WearableSlot::kShirt) &&
                  !is_body_part(WearableSlot::kTattoo),
              "appearance: body parts are shape/skin/hair/eyes only");

        // Wearable validity.
        check(valid_wearable(wear("w1", "Skin", WearableSlot::kSkin)),
              "appearance: valid wearable accepted");
        check(!valid_wearable(wear("", "Skin", WearableSlot::kSkin)),
              "appearance: empty id refused");
        check(!valid_wearable(
                  wear(std::string(129, 'x').c_str(), "Skin",
                       WearableSlot::kSkin)),
              "appearance: overlong id refused");
        check(!valid_wearable(wear("w1", "", WearableSlot::kSkin)),
              "appearance: empty name refused");
        check(!valid_wearable(
                  wear("w1", "Skin", static_cast<WearableSlot>(99))),
              "appearance: unknown slot refused");

        // Config validity.
        check(valid_appearance_config(AppearanceConfig()),
              "appearance: default config valid");
        check(!valid_appearance_config(AppearanceConfig{0}),
              "appearance: max outfits 0 refused");
        check(!valid_appearance_config(AppearanceConfig{257}),
              "appearance: max outfits past cap refused");

        // Wear into empty slots; bake flag; lookups.
        {
            AvatarAppearance app;
            check(!app.needs_bake(), "appearance: fresh avatar is baked");
            check(app.wear(wear("skin1", "Skin", WearableSlot::kSkin)) &&
                      app.wear(wear("shirt1", "Shirt",
                                   WearableSlot::kShirt)) &&
                      app.count() == 2,
                  "appearance: wear into empty slots");
            check(app.needs_bake(), "appearance: wear marks dirty");
            check(app.events().size() == 1 &&
                      app.events()[0].kind == AppearanceEventKind::kWorn &&
                      app.events()[0].item_id == "shirt1" &&
                      app.events()[0].slot == WearableSlot::kShirt,
                  "appearance: wear emits one kWorn event");
            Wearable found;
            check(app.worn(WearableSlot::kSkin, &found) &&
                      found.id == "skin1" && found.name == "Skin",
                  "appearance: worn lookup by slot");
            check(!app.worn(WearableSlot::kPants, &found),
                  "appearance: empty slot lookup misses");
            check(app.is_worn("skin1") && !app.is_worn("nope"),
                  "appearance: is_worn");
            WearableSlot slot;
            check(app.slot_of("shirt1", &slot) &&
                      slot == WearableSlot::kShirt,
                  "appearance: slot_of finds the slot");
            check(!app.slot_of("nope", &slot),
                  "appearance: slot_of misses unknown id");
            std::vector<Wearable> items = app.worn_items();
            check(items.size() == 2 && items[0].slot == WearableSlot::kSkin &&
                      items[1].slot == WearableSlot::kShirt,
                  "appearance: worn_items in slot order");
            check(!app.worn(static_cast<WearableSlot>(99), &found),
                  "appearance: unknown slot lookup refused");
        }

        // Wear refusals: same id twice, same id in another slot.
        {
            AvatarAppearance app;
            app.wear(wear("skin1", "Skin", WearableSlot::kSkin));
            check(!app.wear(wear("skin1", "Skin", WearableSlot::kSkin)),
                  "appearance: wearing the same id again refused");
            check(app.count() == 1 && app.events().empty(),
                  "appearance: refused wear leaves state and events alone");
            check(!app.wear(wear("skin1", "Skin", WearableSlot::kShirt)),
                  "appearance: same id in another slot refused");
            check(!app.wear(wear("", "Skin", WearableSlot::kSkin)),
                  "appearance: invalid wearable refused");
            check(app.count() == 1, "appearance: refusals change nothing");
        }

        // Replace on wear into an occupied slot.
        {
            AvatarAppearance app;
            app.wear(wear("shirt1", "Old Shirt", WearableSlot::kShirt));
            app.mark_baked();
            check(app.wear(wear("shirt2", "New Shirt",
                               WearableSlot::kShirt)) &&
                      app.count() == 1,
                  "appearance: wear into occupied slot replaces");
            check(app.events().size() == 2 &&
                      app.events()[0].kind ==
                          AppearanceEventKind::kRemoved &&
                      app.events()[0].item_id == "shirt1" &&
                      app.events()[1].kind == AppearanceEventKind::kWorn &&
                      app.events()[1].item_id == "shirt2",
                  "appearance: replace emits removed then worn");
            Wearable found;
            check(app.worn(WearableSlot::kShirt, &found) &&
                      found.id == "shirt2",
                  "appearance: replacement is the new wearable");
            check(app.needs_bake(), "appearance: replace marks dirty");
        }

        // Remove by slot and by id.
        {
            AvatarAppearance app;
            app.wear(wear("skin1", "Skin", WearableSlot::kSkin));
            app.wear(wear("shirt1", "Shirt", WearableSlot::kShirt));
            app.mark_baked();
            check(!app.remove_slot(WearableSlot::kPants),
                  "appearance: remove from empty slot refused");
            check(!app.remove_slot(static_cast<WearableSlot>(99)),
                  "appearance: remove from unknown slot refused");
            check(!app.remove_item("nope"),
                  "appearance: remove unknown id refused");
            check(app.remove_slot(WearableSlot::kSkin) &&
                      app.count() == 1 &&
                      app.events().size() == 1 &&
                      app.events()[0].kind ==
                          AppearanceEventKind::kRemoved &&
                      app.events()[0].item_id == "skin1",
                  "appearance: remove_slot takes it off");
            check(app.needs_bake(), "appearance: remove marks dirty");
            app.mark_baked();
            check(app.remove_item("shirt1") && app.count() == 0,
                  "appearance: remove_item takes it off");
            check(app.needs_bake(), "appearance: remove_item marks dirty");
        }

        // Bake flag: mark_baked clears, wear sets again.
        {
            AvatarAppearance app;
            app.wear(wear("skin1", "Skin", WearableSlot::kSkin));
            check(app.needs_bake(), "appearance: dirty after wear");
            app.mark_baked();
            check(!app.needs_bake(), "appearance: mark_baked clears");
            app.mark_baked();
            check(!app.needs_bake(), "appearance: mark_baked idempotent");
        }

        // Outfits: save / duplicate / cap / apply / remove.
        {
            AvatarAppearance app(AppearanceConfig{2});
            app.wear(wear("skin1", "Skin", WearableSlot::kSkin));
            app.wear(wear("shirt1", "Shirt", WearableSlot::kShirt));
            check(app.save_outfit("Day") &&
                      app.outfit_count() == 1 &&
                      app.events().size() == 1 &&
                      app.events()[0].kind ==
                          AppearanceEventKind::kOutfitSaved &&
                      app.events()[0].outfit_name == "Day",
                  "appearance: save outfit");
            check(!app.save_outfit("Day"),
                  "appearance: duplicate outfit name refused");
            check(!app.save_outfit(""),
                  "appearance: empty outfit name refused");
            check(!app.save_outfit(std::string(129, 'o')),
                  "appearance: overlong outfit name refused");
            check(app.save_outfit("Night") && app.outfit_count() == 2,
                  "appearance: second outfit saves");
            check(!app.save_outfit("Third"),
                  "appearance: outfit cap refused");
            check(app.outfit_names().size() == 2 &&
                      app.outfit_names()[0] == "Day" &&
                      app.outfit_names()[1] == "Night",
                  "appearance: outfit names sorted");
            check(app.has_outfit("Day") && !app.has_outfit("Nope"),
                  "appearance: has_outfit");
            Outfit saved;
            check(app.outfit("Day", &saved) && saved.items.size() == 2 &&
                      saved.items.at(WearableSlot::kSkin).id == "skin1",
                  "appearance: outfit lookup returns the snapshot");
            check(!app.outfit("Nope", &saved),
                  "appearance: unknown outfit lookup misses");
        }

        // Saved outfits are snapshots: later wears don't change them.
        {
            AvatarAppearance app;
            app.wear(wear("shirt1", "Shirt", WearableSlot::kShirt));
            app.save_outfit("Casual");
            app.wear(wear("shirt2", "Jacket", WearableSlot::kShirt));
            Outfit saved;
            check(app.outfit("Casual", &saved) &&
                      saved.items.at(WearableSlot::kShirt).id == "shirt1",
                  "appearance: saved outfit is a snapshot");
        }

        // Apply: replaces the worn set exactly, slot order.
        {
            AvatarAppearance app;
            app.wear(wear("skin1", "Skin", WearableSlot::kSkin));
            app.wear(wear("shirt1", "Shirt", WearableSlot::kShirt));
            app.wear(wear("pants1", "Pants", WearableSlot::kPants));
            app.save_outfit("Full");
            app.remove_slot(WearableSlot::kShirt);
            app.remove_slot(WearableSlot::kPants);
            app.wear(wear("shoes1", "Shoes", WearableSlot::kShoes));
            app.mark_baked();
            check(app.apply_outfit("Full") && app.count() == 3,
                  "appearance: apply restores the snapshot");
            check(app.is_worn("skin1") && app.is_worn("shirt1") &&
                      app.is_worn("pants1") && !app.is_worn("shoes1"),
                  "appearance: apply adds missing, drops extra");
            check(app.events().size() == 4 &&
                      app.events()[0].kind ==
                          AppearanceEventKind::kWorn &&
                      app.events()[0].slot == WearableSlot::kShirt &&
                      app.events()[1].kind ==
                          AppearanceEventKind::kWorn &&
                      app.events()[1].slot == WearableSlot::kPants &&
                      app.events()[2].kind ==
                          AppearanceEventKind::kRemoved &&
                      app.events()[2].slot == WearableSlot::kShoes &&
                      app.events()[3].kind ==
                          AppearanceEventKind::kOutfitApplied,
                  "appearance: apply events in slot order");
            check(app.needs_bake(), "appearance: apply marks dirty");
            // Applying the outfit already worn: no-op success.
            app.mark_baked();
            std::size_t before = app.events().size();
            check(app.apply_outfit("Full"),
                  "appearance: re-applying the worn outfit succeeds");
            check(app.events().size() == 1 &&
                      app.events()[0].kind ==
                          AppearanceEventKind::kOutfitApplied,
                  "appearance: no-op apply emits only the applied record");
            check(!app.needs_bake(),
                  "appearance: no-op apply leaves the bake flag alone");
            (void)before;
            check(!app.apply_outfit("Nope"),
                  "appearance: unknown outfit apply refused");
            check(app.remove_outfit("Full") &&
                      app.outfit_count() == 0 &&
                      app.events().size() == 1 &&
                      app.events()[0].kind ==
                          AppearanceEventKind::kOutfitRemoved,
                  "appearance: remove outfit");
            check(!app.remove_outfit("Full"),
                  "appearance: removing an unknown outfit refused");
        }
    }

    // --- M5 media on a prim / MOAP --------------------------------------
    {
        check(std::strcmp(media_state_name(MediaState::kStopped),
                          "stopped") == 0,
              "media: stopped state named");
        check(std::strcmp(media_state_name(MediaState::kPlaying),
                          "playing") == 0,
              "media: playing state named");
        check(std::strcmp(media_state_name(MediaState::kPaused),
                          "paused") == 0,
              "media: paused state named");
        check(std::strcmp(media_state_name(
                              static_cast<MediaState>(99)),
                          "unknown") == 0,
              "media: unknown state named unknown");
        check(std::strcmp(MediaSurface::event_name(
                              MediaEventKind::kMediaSet),
                          "media_set") == 0,
              "media: media_set event named");
        check(std::strcmp(MediaSurface::event_name(
                              MediaEventKind::kEnded),
                          "ended") == 0,
              "media: ended event named");
        check(std::strcmp(MediaSurface::event_name(
                              static_cast<MediaEventKind>(99)),
                          "unknown") == 0,
              "media: unknown event named unknown");

        MediaEntry good;
        good.prim_id = "prim-1";
        good.url = "https://example.com/video.mp4";
        check(valid_media_entry(good), "media: valid entry accepted");
        good.url = "http://example.com/stream";
        check(valid_media_entry(good), "media: http url accepted");
        good.url = "ftp://example.com/video.mp4";
        check(!valid_media_entry(good), "media: ftp url refused");
        good.url = "https://";
        check(!valid_media_entry(good), "media: bare scheme refused");
        good.url = "https://example.com/video.mp4";
        good.url += std::string(2048, 'x');
        check(!valid_media_entry(good), "media: overlong url refused");
        good.url = "https://example.com/video.mp4";
        good.prim_id = "";
        check(!valid_media_entry(good), "media: empty prim id refused");
        good.prim_id = std::string(129, 'p');
        check(!valid_media_entry(good), "media: overlong prim id refused");
        good.prim_id = "prim-1";
        good.volume = 1.5;
        check(!valid_media_entry(good), "media: volume above 1 refused");
        good.volume = -0.1;
        check(!valid_media_entry(good), "media: volume below 0 refused");
        good.volume = 0.5;
        good.duration_s = 0.0;
        check(!valid_media_entry(good), "media: zero duration refused");
        good.duration_s = -2.0;
        check(!valid_media_entry(good), "media: duration below -1 refused");
        good.duration_s = 120.0;
        good.current_s = 121.0;
        check(!valid_media_entry(good),
              "media: clock past duration refused");
        good.current_s = 60.0;
        good.state = static_cast<MediaState>(99);
        check(!valid_media_entry(good), "media: unknown state refused");
        good.state = MediaState::kStopped;
        check(valid_media_entry(good), "media: entry valid again");
        check(valid_media_config(MediaConfig()),
              "media: default config valid");
        check(!valid_media_config(MediaConfig{0}),
              "media: max surfaces 0 refused");
        check(!valid_media_config(MediaConfig{257}),
              "media: max surfaces past cap refused");

        MediaSurface surf;
        check(surf.count() == 0, "media: fresh surface empty");
        check(!surf.any_playing(), "media: fresh surface idle");
        check(!surf.has_media("prim-1"), "media: unknown prim has none");
        check(surf.set_media("prim-1", "https://example.com/a.mp4"),
              "media: set media on a prim");
        check(surf.count() == 1 && surf.has_media("prim-1"),
              "media: prim now carries media");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kMediaSet &&
                  surf.events()[0].prim_id == "prim-1",
              "media: set emits one kMediaSet event");
        MediaEntry entry;
        check(surf.media("prim-1", &entry) &&
                  entry.url == "https://example.com/a.mp4" &&
                  entry.state == MediaState::kStopped &&
                  entry.volume == 1.0 && !entry.autoplay &&
                  !entry.loop && entry.duration_s == -1.0 &&
                  entry.current_s == 0.0,
              "media: fresh entry defaults");
        check(!surf.media("prim-2", &entry),
              "media: unknown prim lookup misses");
        check(!surf.set_media("", "https://example.com/a.mp4"),
              "media: empty prim id refused");
        check(!surf.set_media("prim-2", "ftp://example.com/a.mp4"),
              "media: non-http url refused");
        check(!surf.set_media("prim-2", "https://"),
              "media: bare scheme refused");
        check(surf.count() == 1, "media: refusals leave the map alone");
        check(!surf.play("prim-2"), "media: play on unknown prim refused");
        check(!surf.pause("prim-1"), "media: pause while stopped refused");
        check(!surf.stop("prim-1"), "media: stop while stopped refused");
        check(surf.play("prim-1"), "media: play from stopped");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kPlaying,
              "media: play emits kPlaying");
        check(surf.any_playing(), "media: any_playing true while playing");
        check(!surf.play("prim-1"), "media: play while playing refused");
        check(surf.tick(2.5), "media: tick advances the clock");
        check(surf.media("prim-1", &entry) && entry.current_s == 2.5,
              "media: clock advanced by the tick");
        check(surf.pause("prim-1"), "media: pause while playing");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kPaused,
              "media: pause emits kPaused");
        check(!surf.any_playing(), "media: paused is not playing");
        check(surf.tick(10.0), "media: tick while paused is a no-op");
        check(surf.media("prim-1", &entry) && entry.current_s == 2.5,
              "media: paused clock does not advance");
        check(surf.play("prim-1"), "media: resume from paused");
        check(surf.stop("prim-1"), "media: stop from playing");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kStopped,
              "media: stop emits kStopped");
        check(surf.media("prim-1", &entry) &&
                  entry.state == MediaState::kStopped &&
                  entry.current_s == 0.0,
              "media: stop resets the clock");
        check(!surf.tick(-1.0), "media: negative tick refused");
        check(!surf.tick(std::nan("")), "media: NaN tick refused");
        check(surf.media("prim-1", &entry) && entry.current_s == 0.0,
              "media: refused tick advances nothing");

        // Volume.
        check(surf.set_volume("prim-1", 0.5), "media: set volume");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind ==
                      MediaEventKind::kVolumeChanged,
              "media: volume emits kVolumeChanged");
        check(surf.media("prim-1", &entry) && entry.volume == 0.5,
              "media: volume recorded");
        check(!surf.set_volume("prim-1", 1.5),
              "media: volume above 1 refused");
        check(!surf.set_volume("prim-1", -0.1),
              "media: volume below 0 refused");
        check(!surf.set_volume("prim-2", 0.5),
              "media: volume on unknown prim refused");
        check(surf.media("prim-1", &entry) && entry.volume == 0.5,
              "media: refused volume leaves the value alone");
        check(surf.set_volume("prim-1", 0.0) &&
                  surf.set_volume("prim-1", 1.0),
              "media: volume bounds 0 and 1 accepted");

        // Replace keeps the volume, resets the rest.
        check(surf.set_volume("prim-1", 0.25), "media: volume for replace");
        check(surf.set_media("prim-1", "https://example.com/b.mp4"),
              "media: replace the url");
        check(surf.media("prim-1", &entry) &&
                  entry.url == "https://example.com/b.mp4" &&
                  entry.volume == 0.25 &&
                  entry.state == MediaState::kStopped &&
                  entry.current_s == 0.0 && entry.duration_s == -1.0,
              "media: replace keeps volume, resets playback");

        // Duration, seek, end-of-media, loop.
        check(surf.set_duration("prim-1", 10.0),
              "media: report a duration");
        check(!surf.set_duration("prim-1", 0.0),
              "media: zero duration refused");
        check(!surf.set_duration("prim-1", -2.0),
              "media: duration below -1 refused");
        check(!surf.set_duration("prim-2", 10.0),
              "media: duration on unknown prim refused");
        check(surf.seek("prim-1", 4.0), "media: seek within duration");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kSeeked &&
                  surf.events()[0].current_s == 4.0,
              "media: seek emits kSeeked with the clock");
        check(surf.seek("prim-1", 99.0), "media: seek past duration pins");
        check(surf.media("prim-1", &entry) && entry.current_s == 10.0,
              "media: seek pinned to the duration");
        check(!surf.seek("prim-1", -1.0), "media: negative seek refused");
        check(!surf.seek("prim-2", 1.0),
              "media: seek on unknown prim refused");
        check(surf.seek("prim-1", 8.0) && surf.play("prim-1"),
              "media: seek then play from 8s");
        check(surf.tick(1.0) && surf.events().empty(),
              "media: tick short of the end emits nothing");
        check(surf.media("prim-1", &entry) && entry.current_s == 9.0 &&
                  entry.state == MediaState::kPlaying,
              "media: clock at 9s, still playing");
        check(surf.tick(1.0), "media: tick to the end");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kEnded &&
                  surf.events()[0].prim_id == "prim-1" &&
                  surf.events()[0].current_s == 10.0,
              "media: reaching the end emits kEnded at the duration");
        check(surf.media("prim-1", &entry) &&
                  entry.state == MediaState::kStopped &&
                  entry.current_s == 10.0,
              "media: ended entry stops at the duration");
        check(!surf.any_playing(), "media: nothing playing after the end");

        // Loop wraps instead of ending, even on a large tick.
        check(surf.set_loop("prim-1", true), "media: loop on");
        check(surf.seek("prim-1", 9.0) && surf.play("prim-1"),
              "media: loop play from 9s");
        check(surf.tick(25.0) && surf.events().empty(),
              "media: looping tick emits no end event");
        check(surf.media("prim-1", &entry) &&
                  entry.state == MediaState::kPlaying &&
                  entry.current_s == 4.0,
              "media: loop wraps the clock (9 + 25 = 34 mod 10)");
        check(surf.set_loop("prim-1", false), "media: loop off");
        check(!surf.set_loop("prim-2", true),
              "media: loop on unknown prim refused");
        check(!surf.set_autoplay("prim-2", true),
              "media: autoplay on unknown prim refused");
        check(surf.set_autoplay("prim-1", true),
              "media: autoplay on");
        check(surf.media("prim-1", &entry) && entry.autoplay,
              "media: autoplay recorded");
        check(surf.set_duration("prim-1", 3.0),
              "media: shorter duration pins the clock");
        check(surf.media("prim-1", &entry) && entry.current_s == 3.0,
              "media: clock pinned to the shorter duration");
        check(surf.set_duration("prim-1", -1.0),
              "media: duration back to unknown");
        check(surf.tick(100.0) && surf.events().empty(),
              "media: unknown duration never ends on a tick");
        check(surf.media("prim-1", &entry) && entry.current_s == 103.0,
              "media: unknown-duration clock keeps growing");

        // Multiple prims, ids, cap, clear.
        check(surf.stop("prim-1"), "media: stop before multi-prim");
        check(surf.set_media("prim-2", "https://example.com/c.mp4"),
              "media: second prim");
        check(surf.set_media("prim-0", "https://example.com/d.mp4"),
              "media: third prim");
        check(surf.count() == 3, "media: three prims tracked");
        check(surf.media_ids().size() == 3 &&
                  surf.media_ids()[0] == "prim-0" &&
                  surf.media_ids()[1] == "prim-1" &&
                  surf.media_ids()[2] == "prim-2",
              "media: ids listed in ascending order");
        MediaSurface capped(MediaConfig{2});
        check(capped.set_media("a", "https://example.com/a.mp4") &&
                  capped.set_media("b", "https://example.com/b.mp4"),
              "media: cap of two fills");
        check(!capped.set_media("c", "https://example.com/c.mp4"),
              "media: new prim past the cap refused");
        check(capped.set_media("a", "https://example.com/a2.mp4"),
              "media: replacing within the cap still works");
        check(capped.count() == 2, "media: cap refusal adds nothing");
        check(surf.clear_media("prim-2"), "media: clear a prim");
        check(surf.events().size() == 1 &&
                  surf.events()[0].kind == MediaEventKind::kCleared,
              "media: clear emits kCleared");
        check(surf.count() == 2 && !surf.has_media("prim-2"),
              "media: cleared prim is gone");
        check(!surf.clear_media("prim-2"),
              "media: clearing an unknown prim refused");
        check(!surf.media("", &entry),
              "media: empty prim id lookup refused");
    }

    // --- M6 comfort settings ------------------------------------------
    {
        // Names.
        check(std::strcmp(turn_mode_name(TurnMode::kSnap), "snap") == 0,
              "comfort: snap turn mode named");
        check(std::strcmp(turn_mode_name(TurnMode::kSmooth), "smooth") == 0,
              "comfort: smooth turn mode named");
        check(std::strcmp(turn_mode_name(static_cast<TurnMode>(7)),
                          "unknown") == 0,
              "comfort: unknown turn mode named unknown");
        check(std::strcmp(locomotion_mode_name(LocomotionMode::kSmooth),
                          "smooth") == 0,
              "comfort: smooth locomotion named");
        check(std::strcmp(
                  locomotion_mode_name(LocomotionMode::kTeleport),
                  "teleport") == 0,
              "comfort: teleport locomotion named");
        check(std::strcmp(
                  locomotion_mode_name(static_cast<LocomotionMode>(7)),
                  "unknown") == 0,
              "comfort: unknown locomotion named unknown");
        check(std::strcmp(
                  ComfortSettings::event_name(
                      ComfortEventKind::kSettingChanged),
                  "setting_changed") == 0,
              "comfort: setting_changed event named");
        check(std::strcmp(ComfortSettings::event_name(
                              ComfortEventKind::kReset),
                          "reset") == 0,
              "comfort: reset event named");
        check(std::strcmp(ComfortSettings::event_name(
                              static_cast<ComfortEventKind>(7)),
                          "unknown") == 0,
              "comfort: unknown event named unknown");

        // Defaults.
        ComfortSettingsValues def = default_comfort_values();
        check(valid_comfort_values(def), "comfort: defaults are valid");
        check(def.turn_mode == TurnMode::kSnap,
              "comfort: default turn mode is snap");
        check(def.snap_turn_angle_deg == 45.0,
              "comfort: default snap angle is 45");
        check(def.locomotion_mode == LocomotionMode::kSmooth,
              "comfort: default locomotion is smooth");
        check(!def.seated, "comfort: default is standing");
        check(def.standing_eye_height_m == 1.7,
              "comfort: default standing height is 1.7");
        check(def.seated_eye_height_m == 1.2,
              "comfort: default seated height is 1.2");
        check(def.walk_speed_m_s == 3.0,
              "comfort: default walk speed is 3.0");
        check(def.vignette_strength == 0.0,
              "comfort: default vignette is off");

        ComfortSettings settings;
        check(settings.is_default(), "comfort: fresh settings default");
        check(settings.effective_eye_height_m() == 1.7,
              "comfort: standing eye height is effective");
        check(settings.turn_step_deg() == 45.0,
              "comfort: snap step is the snap angle");
        check(!settings.vignette_active(),
              "comfort: vignette inactive at zero strength");

        // Validation boundaries.
        ComfortSettingsValues bad = def;
        bad.snap_turn_angle_deg = 37.0;
        check(!valid_comfort_values(bad),
              "comfort: free snap angle refused");
        bad = def;
        bad.snap_turn_angle_deg = 0.0;
        check(!valid_comfort_values(bad),
              "comfort: zero snap angle refused");
        bad = def;
        bad.turn_mode = static_cast<TurnMode>(7);
        check(!valid_comfort_values(bad),
              "comfort: unknown turn mode refused");
        bad = def;
        bad.locomotion_mode = static_cast<LocomotionMode>(7);
        check(!valid_comfort_values(bad),
              "comfort: unknown locomotion refused");
        bad = def;
        bad.standing_eye_height_m = 0.9;
        check(!valid_comfort_values(bad),
              "comfort: standing height below range refused");
        bad = def;
        bad.standing_eye_height_m = 2.3;
        check(!valid_comfort_values(bad),
              "comfort: standing height above range refused");
        bad = def;
        bad.seated_eye_height_m = 0.7;
        check(!valid_comfort_values(bad),
              "comfort: seated height below range refused");
        bad = def;
        bad.seated_eye_height_m = 1.7;
        check(!valid_comfort_values(bad),
              "comfort: seated height above range refused");
        bad = def;
        bad.walk_speed_m_s = 0.4;
        check(!valid_comfort_values(bad),
              "comfort: walk speed below range refused");
        bad = def;
        bad.walk_speed_m_s = 6.1;
        check(!valid_comfort_values(bad),
              "comfort: walk speed above range refused");
        bad = def;
        bad.vignette_strength = -0.1;
        check(!valid_comfort_values(bad),
              "comfort: negative vignette refused");
        bad = def;
        bad.vignette_strength = 1.1;
        check(!valid_comfort_values(bad),
              "comfort: vignette above 1 refused");
        bad = def;
        bad.walk_speed_m_s = std::nan("");
        check(!valid_comfort_values(bad),
              "comfort: NaN walk speed refused");
        // Every offered snap angle is valid.
        for (double angle : {15.0, 30.0, 45.0, 90.0}) {
            bad = def;
            bad.snap_turn_angle_deg = angle;
            check(valid_comfort_values(bad),
                  "comfort: offered snap angle accepted");
        }

        // Turn mode + snap angle.
        check(settings.set_turn_mode(TurnMode::kSmooth),
              "comfort: smooth turn accepted");
        check(settings.events().size() == 1 &&
                  settings.events()[0].kind ==
                      ComfortEventKind::kSettingChanged &&
                  settings.events()[0].setting == "turn_mode" &&
                  settings.events()[0].value == 1.0,
              "comfort: turn mode change emits its event");
        check(settings.turn_step_deg() == 0.0,
              "comfort: smooth turning has no step");
        check(!settings.is_default(),
              "comfort: changed settings are not default");
        check(!settings.set_turn_mode(static_cast<TurnMode>(7)),
              "comfort: unknown turn mode setter refused");
        check(settings.values().turn_mode == TurnMode::kSmooth,
              "comfort: refused turn mode leaves the mode alone");
        check(settings.events().empty(),
              "comfort: refused setter emits nothing");
        check(!settings.last_error().empty(),
              "comfort: refused setter sets an error");
        check(settings.set_snap_turn_angle_deg(90.0),
              "comfort: 90 degree snap accepted");
        check(settings.turn_step_deg() == 0.0,
              "comfort: angle change does not re-snap smooth mode");
        check(settings.set_turn_mode(TurnMode::kSnap),
              "comfort: snap turn restored");
        check(settings.turn_step_deg() == 90.0,
              "comfort: snap step follows the stored angle");
        check(!settings.set_snap_turn_angle_deg(37.0),
              "comfort: free snap angle setter refused");
        check(settings.values().snap_turn_angle_deg == 90.0,
              "comfort: refused angle leaves the angle alone");
        check(!settings.set_snap_turn_angle_deg(std::nan("")),
              "comfort: NaN snap angle refused");

        // Locomotion mode + vignette.
        check(settings.set_locomotion_mode(LocomotionMode::kTeleport),
              "comfort: teleport locomotion accepted");
        check(settings.events().size() == 1 &&
                  settings.events()[0].setting == "locomotion_mode" &&
                  settings.events()[0].value == 1.0,
              "comfort: locomotion change emits its event");
        check(!settings.set_locomotion_mode(
                  static_cast<LocomotionMode>(7)),
              "comfort: unknown locomotion setter refused");
        check(settings.set_vignette_strength(0.5),
              "comfort: vignette 0.5 accepted");
        check(!settings.vignette_active(),
              "comfort: vignette inactive while teleporting");
        check(settings.set_locomotion_mode(LocomotionMode::kSmooth),
              "comfort: smooth locomotion restored");
        check(settings.vignette_active(),
              "comfort: vignette active while smooth at 0.5");
        check(settings.set_vignette_strength(0.0),
              "comfort: vignette back to off");
        check(!settings.vignette_active(),
              "comfort: vignette inactive at zero again");
        check(!settings.set_vignette_strength(1.1),
              "comfort: vignette above 1 refused");
        check(settings.values().vignette_strength == 0.0,
              "comfort: refused vignette leaves the strength alone");
        check(!settings.set_vignette_strength(-1.0),
              "comfort: negative vignette refused");

        // Seated / standing + eye heights.
        check(settings.set_seated(true), "comfort: sit down accepted");
        check(settings.events().size() == 1 &&
                  settings.events()[0].setting == "seated" &&
                  settings.events()[0].value == 1.0,
              "comfort: seated change emits its event");
        check(settings.effective_eye_height_m() == 1.2,
              "comfort: seated eye height is effective");
        check(settings.set_seated_eye_height_m(1.5),
              "comfort: seated height 1.5 accepted");
        check(settings.effective_eye_height_m() == 1.5,
              "comfort: seated height change is effective");
        check(!settings.set_seated_eye_height_m(1.7),
              "comfort: seated height above range refused");
        check(settings.values().seated_eye_height_m == 1.5,
              "comfort: refused seated height leaves it alone");
        check(settings.set_standing_eye_height_m(1.9),
              "comfort: standing height 1.9 accepted");
        check(settings.effective_eye_height_m() == 1.5,
              "comfort: standing height does not move a seated user");
        check(!settings.set_standing_eye_height_m(0.9),
              "comfort: standing height below range refused");
        check(settings.values().standing_eye_height_m == 1.9,
              "comfort: refused standing height leaves it alone");
        check(settings.set_seated(false), "comfort: stand up accepted");
        check(settings.effective_eye_height_m() == 1.9,
              "comfort: standing height is effective again");
        check(settings.events().size() == 1 &&
                  settings.events()[0].setting == "seated" &&
                  settings.events()[0].value == 0.0,
              "comfort: standing change emits zero value");

        // Walk speed.
        check(settings.set_walk_speed_m_s(4.5),
              "comfort: walk speed 4.5 accepted");
        check(settings.events().size() == 1 &&
                  settings.events()[0].setting == "walk_speed_m_s" &&
                  settings.events()[0].value == 4.5,
              "comfort: walk speed change emits its event");
        check(!settings.set_walk_speed_m_s(0.4),
              "comfort: walk speed below range refused");
        check(settings.values().walk_speed_m_s == 4.5,
              "comfort: refused walk speed leaves it alone");
        check(!settings.set_walk_speed_m_s(std::nan("")),
              "comfort: NaN walk speed refused");

        // Reset.
        settings.reset();
        check(settings.events().size() == 1 &&
                  settings.events()[0].kind ==
                      ComfortEventKind::kReset &&
                  settings.events()[0].setting.empty(),
              "comfort: reset emits one kReset");
        check(settings.is_default(),
              "comfort: reset restores the defaults");
        check(settings.effective_eye_height_m() == 1.7,
              "comfort: reset restores the standing height");
        check(settings.turn_step_deg() == 45.0,
              "comfort: reset restores the 45 step");
    }

    // --- M6 settings persistence --------------------------------------
    // Save / load the comfort settings (DiagnosticsPrefs pattern):
    // missing file means defaults, malformed lines are ignored,
    // setters are the gate for every value in the file, and a
    // successful setter writes through immediately.
    {
        const std::filesystem::path settings_tmp =
            unique_harness_dir("lpoculus_settings_harness");
        std::filesystem::remove_all(settings_tmp);
        std::filesystem::create_directories(settings_tmp);
        const std::string settings_file =
            (settings_tmp / "comfort_settings.txt").string();

        // Default path.
        check(!ComfortSettingsStore::default_comfort_settings_path()
                   .empty(),
              "settings: default path set");
        check(ComfortSettingsStore::default_comfort_settings_path()
                      .find("comfort_settings.txt") != std::string::npos,
              "settings: default path named");

        // Missing file starts on the defaults; saving writes the
        // eight lines in the fixed order.
        {
            ComfortSettingsStore store(settings_file);
            check(store.settings().is_default(),
                  "settings: missing file starts on defaults");
            check(store.file_path() == settings_file,
                  "settings: file path kept");
            check(store.save(), "settings: save of defaults succeeds");
            check(std::filesystem::exists(settings_file),
                  "settings: save creates the file");
            std::ifstream in(settings_file);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(in, line)) lines.push_back(line);
            check(lines.size() == 8, "settings: file holds eight lines");
            if (lines.size() == 8) {
                check(lines[0] == "turn_mode=snap",
                      "settings: line 1 is the turn mode");
                check(lines[1] == "snap_turn_angle_deg=45",
                      "settings: line 2 is the snap angle");
                check(lines[2] == "locomotion_mode=smooth",
                      "settings: line 3 is the locomotion mode");
                check(lines[3] == "seated=0",
                      "settings: line 4 is seated");
                check(lines[4].rfind("standing_eye_height_m=", 0) == 0,
                      "settings: line 5 is the standing height");
                check(lines[5].rfind("seated_eye_height_m=", 0) == 0,
                      "settings: line 6 is the seated height");
                check(lines[6].rfind("walk_speed_m_s=", 0) == 0,
                      "settings: line 7 is the walk speed");
                check(lines[7].rfind("vignette_strength=", 0) == 0,
                      "settings: line 8 is the vignette");
                std::size_t used = 0;
                check(std::stod(lines[4].substr(
                          std::string("standing_eye_height_m=").size()),
                          &used) == 1.7,
                      "settings: standing height line parses to 1.7");
            }
        }

        // Round-trip: every setting changed, reloaded store reads
        // back exactly what was set — doubles bit for bit.
        {
            ComfortSettingsStore store(settings_file);
            check(store.set_turn_mode(TurnMode::kSmooth),
                  "settings: smooth turn set through the store");
            check(store.set_snap_turn_angle_deg(90.0),
                  "settings: 90 snap angle set through the store");
            check(store.set_locomotion_mode(LocomotionMode::kTeleport),
                  "settings: teleport set through the store");
            check(store.set_seated(true),
                  "settings: seated set through the store");
            check(store.set_standing_eye_height_m(1.85),
                  "settings: standing height set through the store");
            check(store.set_seated_eye_height_m(1.05),
                  "settings: seated height set through the store");
            check(store.set_walk_speed_m_s(4.25),
                  "settings: walk speed set through the store");
            check(store.set_vignette_strength(0.6),
                  "settings: vignette set through the store");
            check(!store.settings().is_default(),
                  "settings: changed settings are not default");
        }
        {
            ComfortSettingsStore reloaded(settings_file);
            const ComfortSettingsValues& v = reloaded.settings().values();
            check(v.turn_mode == TurnMode::kSmooth,
                  "settings: turn mode survives reload");
            check(v.snap_turn_angle_deg == 90.0,
                  "settings: snap angle survives reload");
            check(v.locomotion_mode == LocomotionMode::kTeleport,
                  "settings: locomotion survives reload");
            check(v.seated, "settings: seated survives reload");
            check(v.standing_eye_height_m == 1.85,
                  "settings: standing height survives reload");
            check(v.seated_eye_height_m == 1.05,
                  "settings: seated height survives reload");
            check(v.walk_speed_m_s == 4.25,
                  "settings: walk speed survives reload");
            check(v.vignette_strength == 0.6,
                  "settings: vignette survives reload");
            check(reloaded.settings().effective_eye_height_m() == 1.05,
                  "settings: reloaded seated height is effective");
            check(reloaded.settings().turn_step_deg() == 0.0,
                  "settings: reloaded smooth turn has no step");
        }

        // Write-through: the file already holds the new value
        // after each setter, before any explicit save().
        {
            ComfortSettingsStore store(settings_file);
            store.set_walk_speed_m_s(5.5);
            std::ifstream in(settings_file);
            std::string content((std::istreambuf_iterator<char>(in)),
                                std::istreambuf_iterator<char>());
            check(content.find("walk_speed_m_s=5.5") !=
                      std::string::npos,
                  "settings: setter writes through to the file");
        }

        // A refused setter leaves the settings untouched and
        // does not rewrite the file.
        {
            std::ifstream before_in(settings_file);
            std::string before((std::istreambuf_iterator<char>(before_in)),
                               std::istreambuf_iterator<char>());
            ComfortSettingsStore store(settings_file);
            check(!store.set_snap_turn_angle_deg(37.0),
                  "settings: free snap angle refused by the store");
            check(!store.set_standing_eye_height_m(9.9),
                  "settings: out-of-range height refused by the store");
            check(!store.set_turn_mode(static_cast<TurnMode>(7)),
                  "settings: unknown turn mode refused by the store");
            check(store.settings().values().walk_speed_m_s == 5.5,
                  "settings: refusals leave the settings alone");
            std::ifstream after_in(settings_file);
            std::string after((std::istreambuf_iterator<char>(after_in)),
                              std::istreambuf_iterator<char>());
            check(before == after,
                  "settings: refusals leave the file alone");
        }

        // Malformed lines are ignored, valid lines still apply,
        // and a later invalid duplicate never clobbers the
        // earlier valid one.
        {
            std::ofstream junk(settings_file, std::ios::trunc);
            junk << "garbage-line-without-equals\n";
            junk << "turn_mode=sideways\n";
            junk << "turn_mode=smooth\n";
            junk << "snap_turn_angle_deg=37\n";   // free angle
            junk << "snap_turn_angle_deg=30\n";   // valid, wins
            junk << "snap_turn_angle_deg=12\n";   // refused, keeps 30
            junk << "locomotion_mode=teleport\n";
            junk << "seated=yes\n";
            junk << "seated=1\n";
            junk << "standing_eye_height_m=9.9\n";  // out of range
            junk << "standing_eye_height_m=1.6\n";  // valid, wins
            junk << "seated_eye_height_m=abc\n";
            junk << "walk_speed_m_s=3.5junk\n";
            junk << "walk_speed_m_s=2.5\n";
            junk << "vignette_strength=nan\n";
            junk << "vignette_strength=0.25\n";
            junk << "unknown_key=1\n";
            junk << "=x\n";
            junk << "turn_mode=\n";
            junk.close();
            ComfortSettingsStore reloaded(settings_file);
            const ComfortSettingsValues& v = reloaded.settings().values();
            check(v.turn_mode == TurnMode::kSmooth,
                  "settings: junk file keeps the valid turn mode");
            check(v.snap_turn_angle_deg == 30.0,
                  "settings: junk file keeps the valid snap angle");
            check(v.locomotion_mode == LocomotionMode::kTeleport,
                  "settings: junk file keeps the valid locomotion");
            check(v.seated, "settings: junk file keeps the valid seated");
            check(v.standing_eye_height_m == 1.6,
                  "settings: junk file keeps the valid standing height");
            check(v.seated_eye_height_m == 1.2,
                  "settings: junk file leaves the seated height default");
            check(v.walk_speed_m_s == 2.5,
                  "settings: junk file keeps the valid walk speed");
            check(v.vignette_strength == 0.25,
                  "settings: junk file keeps the valid vignette");
        }

        // Reset restores the defaults and persists them.
        {
            ComfortSettingsStore store(settings_file);
            check(!store.settings().is_default(),
                  "settings: non-default before reset");
            store.reset();
            check(store.settings().is_default(),
                  "settings: reset restores the defaults");
            ComfortSettingsStore reloaded(settings_file);
            check(reloaded.settings().is_default(),
                  "settings: reset persists the defaults");
        }

        // In-memory only: setters still work, nothing is written.
        {
            ComfortSettingsStore store;
            check(store.file_path().empty(),
                  "settings: in-memory store has no path");
            check(store.set_turn_mode(TurnMode::kSmooth),
                  "settings: in-memory setter works");
            check(store.set_walk_speed_m_s(4.0),
                  "settings: in-memory walk speed works");
            check(!store.save(),
                  "settings: in-memory save reports nothing written");
            check(store.settings().values().walk_speed_m_s == 4.0,
                  "settings: in-memory values still mutate");
        }
        std::filesystem::remove_all(settings_tmp);
    }

    // --- M6.3 recenter / play-space calibration ------------------
    {
        // Identity before any recenter: the rig's yaw and the
        // configured eye height pass through untouched.
        {
            PlaySpaceCalibration cal;
            check(!cal.calibrated(),
                  "recenter: uncalibrated before any recenter");
            check(cal.yaw_offset_deg() == 0.0,
                  "recenter: yaw offset 0 before any recenter");
            check(cal.floor_offset_m() == 0.0,
                  "recenter: floor offset 0 before any recenter");
            check(!cal.floor_offset_clamped(),
                  "recenter: not clamped before any recenter");
            check(cal.recenter_count() == 0,
                  "recenter: count 0 before any recenter");
            check(near(cal.effective_yaw_deg(30.0), 30.0),
                  "recenter: uncalibrated effective yaw is the rig yaw");
            check(near(cal.effective_yaw_deg(370.0), 10.0),
                  "recenter: uncalibrated effective yaw normalises");
            check(near(cal.effective_eye_height_m(1.7), 1.7),
                  "recenter: uncalibrated eye height passes through");
            check(cal.events().empty(),
                  "recenter: no events before any recenter");
        }

        // The basic recenter: headset facing 90 with the rig at
        // 30 records a 60-degree offset, and the floor offset is
        // the tracked eye height minus the configured one.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(90.0, 30.0, 1.65, 1.7),
                  "recenter: basic recenter succeeds");
            check(cal.calibrated(), "recenter: calibrated after recenter");
            check(near(cal.yaw_offset_deg(), 60.0),
                  "recenter: yaw offset is headset minus rig yaw");
            check(near(cal.floor_offset_m(), -0.05),
                  "recenter: floor offset is tracked minus configured");
            check(!cal.floor_offset_clamped(),
                  "recenter: small floor offset is not clamped");
            check(cal.recenter_count() == 1,
                  "recenter: count 1 after one recenter");
            check(near(cal.effective_yaw_deg(30.0), 90.0),
                  "recenter: effective yaw is the headset yaw at press");
            check(near(cal.effective_yaw_deg(0.0), 60.0),
                  "recenter: effective yaw follows the rig yaw");
            check(near(cal.effective_eye_height_m(1.7), 1.65),
                  "recenter: effective eye height is the tracked height");
            check(cal.events().size() == 2,
                  "recenter: one recenter emits two events");
            check(cal.events()[0].kind ==
                      RecenterEventKind::kRecentered,
                  "recenter: first event is kRecentered");
            check(cal.events()[0].setting == "yaw_offset_deg",
                  "recenter: first event names the yaw offset");
            check(near(cal.events()[0].value, 60.0),
                  "recenter: first event carries the yaw offset");
            check(cal.events()[1].setting == "floor_offset_m",
                  "recenter: second event names the floor offset");
            check(near(cal.events()[1].value, -0.05),
                  "recenter: second event carries the floor offset");
            check(std::string(PlaySpaceCalibration::event_name(
                      RecenterEventKind::kRecentered)) == "recentered",
                  "recenter: event name for kRecentered");
            check(std::string(PlaySpaceCalibration::event_name(
                      RecenterEventKind::kReset)) == "reset",
                  "recenter: event name for kReset");
        }

        // Yaw wraps: headset at 350 with the rig at 10 records
        // 340, and the effective yaw wraps back past 360.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(350.0, 10.0, 1.7, 1.7),
                  "recenter: wrap recenter succeeds");
            check(near(cal.yaw_offset_deg(), 340.0),
                  "recenter: wrap offset normalises to [0, 360)");
            check(near(cal.effective_yaw_deg(10.0), 350.0),
                  "recenter: wrap effective yaw is the headset yaw");
            check(near(cal.effective_yaw_deg(30.0), 10.0),
                  "recenter: wrap effective yaw crosses 360");
            check(near(cal.effective_yaw_deg(-10.0), 330.0),
                  "recenter: wrap effective yaw handles negative rig yaw");
        }

        // Negative headset yaw normalises the same way: facing
        // -45 with the rig at 0 records 315.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(-45.0, 0.0, 1.7, 1.7),
                  "recenter: negative headset yaw succeeds");
            check(near(cal.yaw_offset_deg(), 315.0),
                  "recenter: negative headset yaw normalises to 315");
            check(near(cal.effective_yaw_deg(45.0), 0.0),
                  "recenter: negative offset effective yaw wraps to 0");
        }

        // A 720-degree headset yaw is the same facing as 0.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(720.0, 90.0, 1.7, 1.7),
                  "recenter: 720-degree headset yaw succeeds");
            check(near(cal.yaw_offset_deg(), 270.0),
                  "recenter: 720-degree headset yaw normalises");
        }

        // Floor clamping: a user recentring while sitting low
        // (0.3 m tracked against 1.7 m configured) clamps to
        // -1.0; standing on a step (2.9 m against 1.2 m) clamps
        // to +1.0; exactly +/-1.0 is not clamped.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(0.0, 0.0, 0.3, 1.7),
                  "recenter: low floor recenter succeeds");
            check(near(cal.floor_offset_m(), -1.0),
                  "recenter: low floor offset clamps to -1.0");
            check(cal.floor_offset_clamped(),
                  "recenter: low floor offset reports clamped");
            check(near(cal.effective_eye_height_m(1.7), 0.7),
                  "recenter: clamped floor offset applies to the eye height");
            check(near(cal.events()[1].value, -1.0),
                  "recenter: clamped floor event carries the clamped value");

            check(cal.recenter(0.0, 0.0, 2.9, 1.2),
                  "recenter: high floor recenter succeeds");
            check(near(cal.floor_offset_m(), 1.0),
                  "recenter: high floor offset clamps to +1.0");
            check(cal.floor_offset_clamped(),
                  "recenter: high floor offset reports clamped");
            check(cal.recenter_count() == 2,
                  "recenter: second recenter increments the count");

            check(cal.recenter(0.0, 0.0, 2.0, 1.0),
                  "recenter: boundary floor recenter succeeds");
            check(near(cal.floor_offset_m(), 1.0),
                  "recenter: +1.0 floor offset is exact");
            check(!cal.floor_offset_clamped(),
                  "recenter: exactly +1.0 is not clamped");
            check(cal.recenter(0.0, 0.0, 0.5, 1.5),
                  "recenter: low boundary floor recenter succeeds");
            check(near(cal.floor_offset_m(), -1.0),
                  "recenter: -1.0 floor offset is exact");
            check(!cal.floor_offset_clamped(),
                  "recenter: exactly -1.0 is not clamped");
        }

        // A second recenter overwrites the first: the offsets
        // are the latest press, not an accumulation.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(90.0, 0.0, 1.7, 1.7),
                  "recenter: first recenter succeeds");
            check(cal.recenter(180.0, 90.0, 1.6, 1.7),
                  "recenter: second recenter succeeds");
            check(near(cal.yaw_offset_deg(), 90.0),
                  "recenter: second recenter replaces the yaw offset");
            check(near(cal.floor_offset_m(), -0.1),
                  "recenter: second recenter replaces the floor offset");
            check(!cal.floor_offset_clamped(),
                  "recenter: second recenter clears the clamped flag");
            check(cal.recenter_count() == 2,
                  "recenter: count 2 after two recenters");
            check(near(cal.effective_yaw_deg(90.0), 180.0),
                  "recenter: second recenter effective yaw is the new press");
        }

        // Refusals leave the calibration untouched: a recenter
        // that failed must not move the offsets, clear the
        // calibrated flag, or bump the count.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(90.0, 30.0, 1.65, 1.7),
                  "recenter: refusal setup succeeds");
            const double yaw_before = cal.yaw_offset_deg();
            const double floor_before = cal.floor_offset_m();
            check(!cal.recenter(std::nan(""), 30.0, 1.65, 1.7),
                  "recenter: NaN headset yaw refused");
            check(!cal.recenter(90.0, std::nan(""), 1.65, 1.7),
                  "recenter: NaN rig yaw refused");
            check(!cal.recenter(90.0, 30.0,
                                std::numeric_limits<double>::infinity(),
                                1.7),
                  "recenter: infinite headset height refused");
            check(!cal.recenter(90.0, 30.0, 0.1, 1.7),
                  "recenter: headset height below 0.2 m refused");
            check(!cal.recenter(90.0, 30.0, 3.5, 1.7),
                  "recenter: headset height above 3.0 m refused");
            check(!cal.recenter(90.0, 30.0, 1.65, 0.1),
                  "recenter: eye height below 0.5 m refused");
            check(!cal.recenter(90.0, 30.0, 1.65, 3.0),
                  "recenter: eye height above 2.5 m refused");
            check(cal.calibrated(),
                  "recenter: refusals keep the calibration");
            check(near(cal.yaw_offset_deg(), yaw_before),
                  "recenter: refusals keep the yaw offset");
            check(near(cal.floor_offset_m(), floor_before),
                  "recenter: refusals keep the floor offset");
            check(cal.recenter_count() == 1,
                  "recenter: refusals do not bump the count");
            check(!cal.last_error().empty(),
                  "recenter: refusal sets last_error");
            check(cal.events().empty(),
                  "recenter: refusal emits no events");
        }

        // Refusals on a fresh calibration leave it uncalibrated.
        {
            PlaySpaceCalibration cal;
            check(!cal.recenter(90.0, 30.0, 0.1, 1.7),
                  "recenter: fresh refusal on a bad height");
            check(!cal.calibrated(),
                  "recenter: fresh refusal stays uncalibrated");
            check(cal.yaw_offset_deg() == 0.0,
                  "recenter: fresh refusal keeps the yaw offset at 0");
            check(cal.recenter_count() == 0,
                  "recenter: fresh refusal keeps the count at 0");
        }

        // The query helpers refuse bad input too: a non-finite
        // yaw returns 0.0, a bad eye height returns 0.0, and
        // neither mutates the calibration.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(90.0, 30.0, 1.65, 1.7),
                  "recenter: query setup succeeds");
            check(cal.effective_yaw_deg(std::nan("")) == 0.0,
                  "recenter: non-finite rig yaw returns 0.0");
            check(cal.effective_eye_height_m(std::nan("")) == 0.0,
                  "recenter: non-finite eye height returns 0.0");
            check(cal.effective_eye_height_m(0.1) == 0.0,
                  "recenter: out-of-range eye height returns 0.0");
            check(near(cal.yaw_offset_deg(), 60.0),
                  "recenter: bad queries keep the yaw offset");
            check(cal.recenter_count() == 1,
                  "recenter: bad queries do not bump the count");
        }

        // Reset clears everything and emits one kReset.
        {
            PlaySpaceCalibration cal;
            check(cal.recenter(90.0, 30.0, 0.3, 1.7),
                  "recenter: reset setup succeeds");
            check(cal.floor_offset_clamped(),
                  "recenter: reset setup is clamped");
            cal.reset();
            check(!cal.calibrated(),
                  "recenter: reset clears calibrated");
            check(cal.yaw_offset_deg() == 0.0,
                  "recenter: reset clears the yaw offset");
            check(cal.floor_offset_m() == 0.0,
                  "recenter: reset clears the floor offset");
            check(!cal.floor_offset_clamped(),
                  "recenter: reset clears the clamped flag");
            check(cal.recenter_count() == 0,
                  "recenter: reset clears the count");
            check(near(cal.effective_yaw_deg(30.0), 30.0),
                  "recenter: reset restores the identity yaw");
            check(near(cal.effective_eye_height_m(1.7), 1.7),
                  "recenter: reset restores the identity eye height");
            check(cal.events().size() == 1,
                  "recenter: reset emits one event");
            check(cal.events()[0].kind == RecenterEventKind::kReset,
                  "recenter: reset event is kReset");
            check(cal.events()[0].setting.empty(),
                  "recenter: reset event carries no setting");
        }

        // The calibration composes with the rig: a recentered
        // rig's head pose faces the headset's forward.
        {
            PlaySpaceCalibration cal;
            AvatarRig rig;
            const double feet[3] = {1.0, 2.0, 0.0};
            check(rig.reset(feet, 30.0), "recenter: rig setup succeeds");
            check(cal.recenter(90.0, rig.yaw_degrees(), 1.65,
                               rig.eye_height_m()),
                  "recenter: rig composition recenter succeeds");
            const double eff_yaw = cal.effective_yaw_deg(rig.yaw_degrees());
            check(near(eff_yaw, 90.0),
                  "recenter: rig composition effective yaw is 90");
            double pos[3];
            double quat[4];
            check(rig.head_pose(pos, quat),
                  "recenter: rig head pose succeeds");
            check(near(pos[2], 1.6),
                  "recenter: rig head pose uses the rig eye height");
            check(near(cal.effective_eye_height_m(rig.eye_height_m()),
                      1.65),
                  "recenter: rig composition effective eye height is tracked");
        }
    }

    // --- M6.4 frame timing / performance HUD ----------------------
    {
        // Empty before any frame: every stat reads 0 and the HUD
        // says there are no frames yet.
        {
            FrameTiming ft;
            check(near(ft.target_interval_s(), 1.0 / 90.0),
                  "frame: default target interval is 1/90 s");
            check(ft.frame_count() == 0,
                  "frame: no frames before any recording");
            check(ft.window_frame_count() == 0,
                  "frame: empty window before any recording");
            check(ft.dropped_frame_count() == 0,
                  "frame: no dropped frames before any recording");
            check(ft.mean_frame_time_ms() == 0.0,
                  "frame: mean 0 before any recording");
            check(ft.p95_frame_time_ms() == 0.0,
                  "frame: p95 0 before any recording");
            check(ft.fps() == 0.0,
                  "frame: fps 0 before any recording");
            check(ft.hud_line() == "no frames yet",
                  "frame: HUD reads no frames yet");
            check(ft.last_error().empty(),
                  "frame: no error before any recording");
        }

        // One frame at exactly the target interval: the mean and
        // the p95 are that frame, fps is the refresh rate, and
        // nothing is dropped.
        {
            FrameTiming ft;
            check(ft.record_frame(1.0 / 90.0),
                  "frame: recording a target-interval frame succeeds");
            check(ft.frame_count() == 1,
                  "frame: count 1 after one frame");
            check(ft.window_frame_count() == 1,
                  "frame: window 1 after one frame");
            check(ft.dropped_frame_count() == 0,
                  "frame: a target-interval frame is not dropped");
            check(near(ft.mean_frame_time_ms(), 1000.0 / 90.0),
                  "frame: mean of one frame is its duration");
            check(near(ft.p95_frame_time_ms(), 1000.0 / 90.0),
                  "frame: p95 of one frame is its duration");
            check(near(ft.fps(), 90.0),
                  "frame: fps is 90 at the target interval");
            check(ft.hud_line() ==
                      "frame 11.1 ms mean, 11.1 ms p95, 90.0 fps, "
                      "0 dropped",
                  "frame: HUD line for one target-interval frame");
        }

        // Mean and p95 over a known window: 19 frames at 10 ms
        // and 1 at 100 ms — the mean is 14.5 ms, and the p95 is
        // still 10 ms because only 5% of the window is slow.
        {
            FrameTiming ft;
            for (int i = 0; i < 19; ++i) {
                check(ft.record_frame(0.010),
                      "frame: recording a 10 ms frame succeeds");
            }
            check(ft.record_frame(0.100),
                  "frame: recording a 100 ms frame succeeds");
            check(ft.frame_count() == 20,
                  "frame: count 20 after twenty frames");
            check(near(ft.mean_frame_time_ms(), 14.5),
                  "frame: mean over 19 fast + 1 slow is 14.5 ms");
            check(near(ft.p95_frame_time_ms(), 10.0),
                  "frame: p95 stays 10 ms when only 5% are slow");
            check(near(ft.fps(), 1000.0 / 14.5),
                  "frame: fps follows the mean");
            check(ft.dropped_frame_count() == 1,
                  "frame: the 100 ms frame is dropped at 90 Hz");
        }

        // The p95 moves when the slow tail grows past 5%: 94
        // frames at 10 ms and 6 at 50 ms — the nearest-rank
        // index (ceil(0.95 * 100) - 1 = 94) lands on a slow
        // frame.
        {
            FrameTiming ft;
            for (int i = 0; i < 94; ++i) ft.record_frame(0.010);
            for (int i = 0; i < 6; ++i) ft.record_frame(0.050);
            check(near(ft.mean_frame_time_ms(), 12.4),
                  "frame: mean over 94 fast + 6 slow is 12.4 ms");
            check(near(ft.p95_frame_time_ms(), 50.0),
                  "frame: p95 is 50 ms when 6% are slow");
            check(ft.dropped_frame_count() == 6,
                  "frame: all six 50 ms frames are dropped");
            check(ft.hud_line() ==
                      "frame 12.4 ms mean, 50.0 ms p95, 80.6 fps, "
                      "6 dropped",
                  "frame: HUD line with a slow tail");
        }

        // The dropped boundary is exclusive: a frame exactly
        // 2x the target is not dropped, one past it is.
        {
            FrameTiming ft;
            check(ft.record_frame(2.0 / 90.0),
                  "frame: recording a 2x-target frame succeeds");
            check(ft.dropped_frame_count() == 0,
                  "frame: exactly 2x the target is not dropped");
            check(ft.record_frame(2.0 / 90.0 + 0.0001),
                  "frame: recording a just-past-2x frame succeeds");
            check(ft.dropped_frame_count() == 1,
                  "frame: just past 2x the target is dropped");
        }

        // The window holds only the last 120 frames: 10 frames
        // at 100 ms followed by 120 at 10 ms leave a window of
        // all 10 ms frames, while the dropped count keeps the
        // ten slow ones (it is cumulative, not windowed).
        {
            FrameTiming ft;
            for (int i = 0; i < 10; ++i) ft.record_frame(0.100);
            for (int i = 0; i < 120; ++i) ft.record_frame(0.010);
            check(ft.frame_count() == 130,
                  "frame: count 130 after 130 frames");
            check(ft.window_frame_count() == 120,
                  "frame: window caps at 120 frames");
            check(near(ft.mean_frame_time_ms(), 10.0),
                  "frame: mean is 10 ms once the slow frames age out");
            check(near(ft.p95_frame_time_ms(), 10.0),
                  "frame: p95 is 10 ms once the slow frames age out");
            check(ft.dropped_frame_count() == 10,
                  "frame: dropped count keeps the aged-out slow frames");
        }

        // The target interval is settable (a Rift S runs at
        // 80 Hz) and the dropped rule follows the new target.
        {
            FrameTiming ft;
            check(ft.set_target_interval_s(1.0 / 80.0),
                  "frame: setting the Rift S interval succeeds");
            check(near(ft.target_interval_s(), 1.0 / 80.0),
                  "frame: target interval reads 1/80 s");
            check(ft.record_frame(1.0 / 45.0),
                  "frame: recording a 1/45 s frame succeeds");
            check(ft.dropped_frame_count() == 0,
                  "frame: 1/45 s is not dropped at 80 Hz");
            check(ft.record_frame(1.0 / 30.0),
                  "frame: recording a 1/30 s frame succeeds");
            check(ft.dropped_frame_count() == 1,
                  "frame: 1/30 s is dropped at 80 Hz");
        }

        // Refusals leave the state untouched: a bad target
        // interval keeps the old one, a bad frame duration
        // records nothing.
        {
            FrameTiming ft;
            check(ft.record_frame(1.0 / 90.0),
                  "frame: refusal setup succeeds");
            const double interval_before = ft.target_interval_s();
            check(!ft.set_target_interval_s(0.0),
                  "frame: zero target interval refused");
            check(!ft.set_target_interval_s(-1.0 / 90.0),
                  "frame: negative target interval refused");
            check(!ft.set_target_interval_s(std::nan("")),
                  "frame: NaN target interval refused");
            check(!ft.set_target_interval_s(2.0),
                  "frame: 2 s target interval refused");
            check(near(ft.target_interval_s(), interval_before),
                  "frame: refusals keep the target interval");
            check(!ft.record_frame(0.0),
                  "frame: zero frame duration refused");
            check(!ft.record_frame(-0.001),
                  "frame: negative frame duration refused");
            check(!ft.record_frame(std::nan("")),
                  "frame: NaN frame duration refused");
            check(!ft.record_frame(
                      std::numeric_limits<double>::infinity()),
                  "frame: infinite frame duration refused");
            check(ft.frame_count() == 1,
                  "frame: refusals record no frames");
            check(ft.window_frame_count() == 1,
                  "frame: refusals leave the window alone");
            check(ft.dropped_frame_count() == 0,
                  "frame: refusals drop no frames");
            check(!ft.last_error().empty(),
                  "frame: refusal sets last_error");
            check(near(ft.mean_frame_time_ms(), 1000.0 / 90.0),
                  "frame: refusals keep the mean");
        }

        // Refusals on a fresh timing leave it empty.
        {
            FrameTiming ft;
            check(!ft.record_frame(0.0),
                  "frame: fresh refusal on a zero duration");
            check(ft.frame_count() == 0,
                  "frame: fresh refusal records nothing");
            check(ft.hud_line() == "no frames yet",
                  "frame: fresh refusal keeps the HUD empty");
        }

        // Reset clears the window, the counts, and the dropped
        // total, and the HUD goes back to empty.
        {
            FrameTiming ft;
            for (int i = 0; i < 5; ++i) ft.record_frame(0.100);
            check(ft.frame_count() == 5,
                  "frame: reset setup records five frames");
            check(ft.dropped_frame_count() == 5,
                  "frame: reset setup drops five frames");
            ft.reset();
            check(ft.frame_count() == 0,
                  "frame: reset clears the frame count");
            check(ft.window_frame_count() == 0,
                  "frame: reset clears the window");
            check(ft.dropped_frame_count() == 0,
                  "frame: reset clears the dropped count");
            check(ft.mean_frame_time_ms() == 0.0,
                  "frame: reset clears the mean");
            check(ft.p95_frame_time_ms() == 0.0,
                  "frame: reset clears the p95");
            check(ft.fps() == 0.0,
                  "frame: reset clears the fps");
            check(ft.hud_line() == "no frames yet",
                  "frame: reset restores the empty HUD");
            check(near(ft.target_interval_s(), 1.0 / 90.0),
                  "frame: reset keeps the target interval");
        }
    }

    // --- M6.5 boundary / guardian proximity ----------------------
    {
        // Empty before any bounds: unknown state, no warning,
        // update refused.
        {
            BoundaryGuard guard;
            check(!guard.has_bounds(),
                  "boundary: no bounds before set_bounds");
            check(guard.width_m() == 0.0,
                  "boundary: width 0 before set_bounds");
            check(guard.depth_m() == 0.0,
                  "boundary: depth 0 before set_bounds");
            check(guard.state() == BoundaryState::kUnknown,
                  "boundary: unknown state before bounds");
            check(!guard.updated(),
                  "boundary: not updated before any update");
            check(guard.distance_to_edge_m() == 0.0,
                  "boundary: distance 0 before any update");
            check(guard.update_count() == 0,
                  "boundary: update count 0 before any update");
            check(!guard.warning_active(),
                  "boundary: no warning before bounds");
            check(guard.status_line() == "no bounds yet",
                  "boundary: status line is 'no bounds yet'");
            check(!guard.update(0.0, 0.0),
                  "boundary: update refused with no bounds");
            check(guard.state() == BoundaryState::kUnknown,
                  "boundary: refused update keeps unknown state");
            check(!guard.last_error().empty(),
                  "boundary: refused update sets last_error");
            check(std::string(BoundaryGuard::state_name(
                      BoundaryState::kUnknown)) == "unknown",
                  "boundary: state_name unknown");
            check(std::string(BoundaryGuard::state_name(
                      BoundaryState::kClear)) == "clear",
                  "boundary: state_name clear");
            check(std::string(BoundaryGuard::state_name(
                      BoundaryState::kNear)) == "near",
                  "boundary: state_name near");
            check(std::string(BoundaryGuard::state_name(
                      BoundaryState::kAtEdge)) == "at_edge",
                  "boundary: state_name at_edge");
            check(std::string(BoundaryGuard::event_name(
                      BoundaryEventKind::kBoundsSet)) == "bounds_set",
                  "boundary: event_name bounds_set");
            check(std::string(BoundaryGuard::event_name(
                      BoundaryEventKind::kStateChanged)) ==
                      "state_changed",
                  "boundary: event_name state_changed");
            check(std::string(BoundaryGuard::event_name(
                      BoundaryEventKind::kReset)) == "reset",
                  "boundary: event_name reset");
        }

        // set_bounds refusals leave everything untouched.
        {
            BoundaryGuard guard;
            check(!guard.set_bounds(0.0, 3.0),
                  "boundary: zero width refused");
            check(!guard.set_bounds(4.0, 0.0),
                  "boundary: zero depth refused");
            check(!guard.set_bounds(-4.0, 3.0),
                  "boundary: negative width refused");
            check(!guard.set_bounds(4.0, -3.0),
                  "boundary: negative depth refused");
            check(!guard.set_bounds(std::nan(""), 3.0),
                  "boundary: NaN width refused");
            check(!guard.set_bounds(4.0, std::nan("")),
                  "boundary: NaN depth refused");
            check(!guard.set_bounds(0.4, 3.0),
                  "boundary: width below 0.5 m refused");
            check(!guard.set_bounds(4.0, 0.4),
                  "boundary: depth below 0.5 m refused");
            check(!guard.set_bounds(21.0, 3.0),
                  "boundary: width past 20 m refused");
            check(!guard.set_bounds(4.0, 21.0),
                  "boundary: depth past 20 m refused");
            check(!guard.has_bounds(),
                  "boundary: refusals set no bounds");
            check(guard.width_m() == 0.0,
                  "boundary: refusals keep width 0");
            check(!guard.last_error().empty(),
                  "boundary: refused set_bounds sets last_error");
        }

        // A refused set_bounds after a good one keeps the old
        // rectangle and the old state.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: good set_bounds setup succeeds");
            check(guard.update(0.0, 0.0),
                  "boundary: good set_bounds update setup succeeds");
            check(!guard.set_bounds(0.0, 3.0),
                  "boundary: bad re-set refused");
            check(near(guard.width_m(), 4.0),
                  "boundary: refused re-set keeps the width");
            check(near(guard.depth_m(), 3.0),
                  "boundary: refused re-set keeps the depth");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: refused re-set keeps the state");
            check(near(guard.distance_to_edge_m(), 1.5),
                  "boundary: refused re-set keeps the distance");
        }

        // set_bounds success: the rectangle reads back, the
        // state is unknown until the first update, two
        // kBoundsSet events fire in order.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: set_bounds succeeds");
            check(guard.has_bounds(),
                  "boundary: has_bounds after set_bounds");
            check(near(guard.width_m(), 4.0),
                  "boundary: width reads back");
            check(near(guard.depth_m(), 3.0),
                  "boundary: depth reads back");
            check(guard.state() == BoundaryState::kUnknown,
                  "boundary: unknown state until first update");
            check(!guard.updated(),
                  "boundary: not updated until first update");
            check(guard.status_line() ==
                      "boundary unknown, no head pose yet",
                  "boundary: status line before first update");
            check(guard.events().size() == 2,
                  "boundary: set_bounds emits two events");
            check(guard.events()[0].kind ==
                      BoundaryEventKind::kBoundsSet,
                  "boundary: first event is kBoundsSet");
            check(guard.events()[0].setting == "width_m",
                  "boundary: first event names width_m");
            check(near(guard.events()[0].value, 4.0),
                  "boundary: first event carries the width");
            check(guard.events()[1].setting == "depth_m",
                  "boundary: second event names depth_m");
            check(near(guard.events()[1].value, 3.0),
                  "boundary: second event carries the depth");
        }

        // Distance geometry on a 4 x 3 m rectangle (half
        // extents 2.0 / 1.5): the nearest edge wins, each
        // axis is symmetric, outside is negative, on an
        // edge is 0.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: geometry setup succeeds");
            check(guard.update(0.0, 0.0),
                  "boundary: geometry centre update succeeds");
            check(near(guard.distance_to_edge_m(), 1.5),
                  "boundary: centre distance is the nearer half-depth");
            check(guard.update(1.9, 0.0),
                  "boundary: geometry near-x update succeeds");
            check(near(guard.distance_to_edge_m(), 0.1),
                  "boundary: 0.1 m from the x edge");
            check(guard.update(0.0, 1.4),
                  "boundary: geometry near-y update succeeds");
            check(near(guard.distance_to_edge_m(), 0.1),
                  "boundary: 0.1 m from the y edge");
            check(guard.update(1.9, 1.4),
                  "boundary: geometry corner update succeeds");
            check(near(guard.distance_to_edge_m(), 0.1),
                  "boundary: corner distance is the nearer edge");
            check(guard.update(-1.9, -1.4),
                  "boundary: geometry opposite corner succeeds");
            check(near(guard.distance_to_edge_m(), 0.1),
                  "boundary: opposite corner is symmetric");
            check(guard.update(2.0, 0.0),
                  "boundary: geometry on-edge update succeeds");
            check(near(guard.distance_to_edge_m(), 0.0),
                  "boundary: on the edge the distance is 0");
            check(guard.update(2.5, 0.0),
                  "boundary: geometry outside update succeeds");
            check(near(guard.distance_to_edge_m(), -0.5),
                  "boundary: 0.5 m past the edge is -0.5");
            check(guard.update(2.5, 2.0),
                  "boundary: geometry outside corner succeeds");
            check(near(guard.distance_to_edge_m(), -0.5),
                  "boundary: outside corner distance is the nearer edge");
            check(guard.update_count() == 8,
                  "boundary: geometry counts its updates");
        }

        // State transitions with hysteresis on a 4 x 3 m
        // rectangle: enter near below 0.5, leave it only
        // past 0.65; enter at-edge below 0.15, leave it
        // only past 0.30. The first update can jump straight
        // to at-edge.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: hysteresis setup succeeds");
            check(guard.update(0.0, 0.0),
                  "boundary: hysteresis centre update succeeds");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: centre is clear");
            check(guard.events().size() == 1,
                  "boundary: first update emits one state event");
            check(guard.events()[0].kind ==
                      BoundaryEventKind::kStateChanged,
                  "boundary: first event is kStateChanged");
            check(guard.events()[0].setting == "clear",
                  "boundary: first event names the clear state");
            check(near(guard.events()[0].value, 1.5),
                  "boundary: first event carries the distance");
            check(!guard.warning_active(),
                  "boundary: clear has no warning");
            // Exactly 0.5 m stays clear — the enter
            // threshold is exclusive (0.5 is dyadic, so this
            // is exact in binary floating point).
            check(guard.update(1.5, 0.0),
                  "boundary: exactly-0.5 update succeeds");
            check(near(guard.distance_to_edge_m(), 0.5),
                  "boundary: distance is exactly 0.5 m");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: exactly 0.5 m stays clear");
            check(guard.events().empty(),
                  "boundary: staying clear emits no event");
            check(guard.update(1.51, 0.0),
                  "boundary: 0.49 m update succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: 0.49 m enters near");
            check(guard.warning_active(),
                  "boundary: near warns");
            check(guard.events().size() == 1,
                  "boundary: entering near emits one event");
            check(guard.events()[0].setting == "near",
                  "boundary: near event names the near state");
            // 0.55 m is inside the hysteresis band: still
            // near, no event.
            check(guard.update(1.45, 0.0),
                  "boundary: 0.55 m update succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: 0.55 m stays near (hysteresis)");
            check(guard.events().empty(),
                  "boundary: staying near emits no event");
            // Just below the exit: still near.
            check(guard.update(1.36, 0.0),
                  "boundary: 0.64 m update succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: 0.64 m stays near");
            // Past the exit: clear again.
            check(guard.update(1.34, 0.0),
                  "boundary: 0.66 m update succeeds");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: 0.66 m leaves near for clear");
            check(!guard.warning_active(),
                  "boundary: clear again has no warning");
            // Just above the edge enter: still near.
            check(guard.update(1.51, 0.0),
                  "boundary: back to near setup succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: back in near");
            check(guard.update(1.84, 0.0),
                  "boundary: 0.16 m update succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: 0.16 m stays near");
            // Below the edge enter: at-edge.
            check(guard.update(1.86, 0.0),
                  "boundary: 0.14 m update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: 0.14 m enters at-edge");
            check(guard.warning_active(),
                  "boundary: at-edge warns");
            check(guard.events()[0].setting == "at_edge",
                  "boundary: at-edge event names the state");
            // 0.2 m is inside the edge hysteresis band.
            check(guard.update(1.8, 0.0),
                  "boundary: 0.2 m update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: 0.2 m stays at-edge (hysteresis)");
            // Just below the edge exit: still at-edge.
            check(guard.update(1.71, 0.0),
                  "boundary: 0.29 m update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: 0.29 m stays at-edge");
            // Past the edge exit: back to near, not clear.
            check(guard.update(1.69, 0.0),
                  "boundary: 0.31 m update succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: 0.31 m leaves at-edge for near");
            check(guard.update(0.0, 0.0),
                  "boundary: return to centre succeeds");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: centre clears again");
        }

        // The first update can jump straight to at-edge.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: direct at-edge setup succeeds");
            check(guard.update(1.9, 0.0),
                  "boundary: direct at-edge update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: first update at 0.1 m is at-edge");
            check(guard.warning_active(),
                  "boundary: direct at-edge warns");
            check(guard.events().size() == 1,
                  "boundary: direct at-edge emits one event");
            check(guard.events()[0].setting == "at_edge",
                  "boundary: direct at-edge event names the state");
        }

        // Outside the bounds the distance is negative, the
        // state is at-edge, and coming back inside re-enters
        // near only past the 0.30 m exit — not the moment
        // the head crosses the line.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: outside setup succeeds");
            check(guard.update(2.5, 0.0),
                  "boundary: outside update succeeds");
            check(near(guard.distance_to_edge_m(), -0.5),
                  "boundary: outside distance is -0.5 m");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: outside is at-edge");
            check(guard.update(2.0, 0.0),
                  "boundary: back on the edge succeeds");
            check(near(guard.distance_to_edge_m(), 0.0),
                  "boundary: on the edge the distance is 0");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: on the edge stays at-edge");
            check(guard.update(1.75, 0.0),
                  "boundary: 0.25 m inside update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: 0.25 m inside stays at-edge");
            check(guard.update(1.6, 0.0),
                  "boundary: 0.4 m inside update succeeds");
            check(guard.state() == BoundaryState::kNear,
                  "boundary: 0.4 m inside re-enters near");
            check(guard.update(0.0, 0.0),
                  "boundary: centre after outside succeeds");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: centre clears after outside");
        }

        // Non-finite updates are refused and leave the
        // state, the distance, and the count untouched.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: refusal setup succeeds");
            check(guard.update(0.0, 0.0),
                  "boundary: refusal setup update succeeds");
            check(!guard.update(std::nan(""), 0.0),
                  "boundary: NaN x refused");
            check(!guard.update(0.0, std::nan("")),
                  "boundary: NaN y refused");
            check(!guard.update(
                      std::numeric_limits<double>::infinity(), 0.0),
                  "boundary: infinite x refused");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: refusals keep the state");
            check(near(guard.distance_to_edge_m(), 1.5),
                  "boundary: refusals keep the distance");
            check(guard.update_count() == 1,
                  "boundary: refusals do not bump the count");
            check(guard.events().empty(),
                  "boundary: refusals emit no events");
        }

        // A new set_bounds resets the evaluation: unknown
        // state, no head pose, count back to 0, and the new
        // rectangle governs the next update.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: re-set setup succeeds");
            check(guard.update(1.9, 0.0),
                  "boundary: re-set setup update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: re-set setup is at-edge");
            check(guard.set_bounds(3.0, 3.0),
                  "boundary: re-set bounds succeeds");
            check(guard.state() == BoundaryState::kUnknown,
                  "boundary: re-set returns to unknown");
            check(!guard.updated(),
                  "boundary: re-set forgets the head pose");
            check(guard.distance_to_edge_m() == 0.0,
                  "boundary: re-set forgets the distance");
            check(guard.update_count() == 0,
                  "boundary: re-set clears the count");
            check(guard.status_line() ==
                      "boundary unknown, no head pose yet",
                  "boundary: re-set status line");
            check(guard.update(0.0, 0.0),
                  "boundary: update under new bounds succeeds");
            check(near(guard.distance_to_edge_m(), 1.5),
                  "boundary: new bounds govern the distance");
            check(guard.state() == BoundaryState::kClear,
                  "boundary: centre is clear under new bounds");
        }

        // The status line names the state and the distance.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: status line setup succeeds");
            check(guard.update(0.0, 0.0),
                  "boundary: status line clear update succeeds");
            check(guard.status_line() ==
                      "boundary clear, 1.50 m to edge",
                  "boundary: status line for clear");
            check(guard.update(1.6, 0.0),
                  "boundary: status line near update succeeds");
            check(guard.status_line() ==
                      "boundary near, 0.40 m to edge",
                  "boundary: status line for near");
            check(guard.update(1.9, 0.0),
                  "boundary: status line at-edge update succeeds");
            check(guard.status_line() ==
                      "boundary at_edge, 0.10 m to edge",
                  "boundary: status line for at-edge");
            check(guard.update(2.5, 0.0),
                  "boundary: status line outside update succeeds");
            check(guard.status_line() ==
                      "boundary at_edge, -0.50 m to edge",
                  "boundary: status line for outside");
        }

        // Reset clears everything and emits one kReset.
        {
            BoundaryGuard guard;
            check(guard.set_bounds(4.0, 3.0),
                  "boundary: reset setup succeeds");
            check(guard.update(1.9, 0.0),
                  "boundary: reset setup update succeeds");
            check(guard.state() == BoundaryState::kAtEdge,
                  "boundary: reset setup is at-edge");
            guard.reset();
            check(!guard.has_bounds(),
                  "boundary: reset clears the bounds");
            check(guard.width_m() == 0.0,
                  "boundary: reset clears the width");
            check(guard.depth_m() == 0.0,
                  "boundary: reset clears the depth");
            check(guard.state() == BoundaryState::kUnknown,
                  "boundary: reset clears the state");
            check(!guard.updated(),
                  "boundary: reset clears updated");
            check(guard.distance_to_edge_m() == 0.0,
                  "boundary: reset clears the distance");
            check(guard.update_count() == 0,
                  "boundary: reset clears the count");
            check(!guard.warning_active(),
                  "boundary: reset clears the warning");
            check(guard.status_line() == "no bounds yet",
                  "boundary: reset restores the empty status");
            check(guard.events().size() == 1,
                  "boundary: reset emits one event");
            check(guard.events()[0].kind ==
                      BoundaryEventKind::kReset,
                  "boundary: reset event is kReset");
            check(guard.events()[0].setting.empty(),
                  "boundary: reset event carries no setting");
            check(!guard.update(0.0, 0.0),
                  "boundary: update refused after reset");
        }
    }

    // --- M6.6 in-VR text entry --------------------------------------
    {
        // Layout: 5 rows, 10 / 10 / 9 / 9 / 3 keys.
        {
            check(keyboard_row_count() == 5,
                  "keyboard: 5 rows");
            check(keyboard_row_key_count(0) == 10,
                  "keyboard: row 0 has 10 keys");
            check(keyboard_row_key_count(1) == 10,
                  "keyboard: row 1 has 10 keys");
            check(keyboard_row_key_count(2) == 9,
                  "keyboard: row 2 has 9 keys");
            check(keyboard_row_key_count(3) == 9,
                  "keyboard: row 3 has 9 keys");
            check(keyboard_row_key_count(4) == 3,
                  "keyboard: row 4 has 3 keys");
            check(keyboard_row_key_count(-1) == 0,
                  "keyboard: row -1 has 0 keys");
            check(keyboard_row_key_count(5) == 0,
                  "keyboard: row 5 has 0 keys");
            KeyboardKey key;
            check(keyboard_key_at(0, 0, &key) &&
                      key.kind == KeyboardKeyKind::kChar &&
                      key.label == "1" && key.shifted_label == "!",
                  "keyboard: row 0 col 0 is 1 / !");
            check(keyboard_key_at(0, 9, &key) &&
                      key.label == "0" && key.shifted_label == ")",
                  "keyboard: row 0 col 9 is 0 / )");
            check(keyboard_key_at(1, 0, &key) &&
                      key.label == "q" && key.shifted_label == "Q",
                  "keyboard: row 1 col 0 is q / Q");
            check(keyboard_key_at(2, 5, &key) &&
                      key.label == "h" && key.shifted_label == "H",
                  "keyboard: row 2 col 5 is h / H");
            check(keyboard_key_at(3, 0, &key) &&
                      key.kind == KeyboardKeyKind::kShift &&
                      key.label == "shift" && key.shifted_label.empty(),
                  "keyboard: row 3 col 0 is shift");
            check(keyboard_key_at(3, 8, &key) &&
                      key.kind == KeyboardKeyKind::kBackspace &&
                      key.label == "backspace",
                  "keyboard: row 3 col 8 is backspace");
            check(keyboard_key_at(4, 0, &key) &&
                      key.kind == KeyboardKeyKind::kSpace &&
                      key.label == "space",
                  "keyboard: row 4 col 0 is space");
            check(keyboard_key_at(4, 1, &key) &&
                      key.kind == KeyboardKeyKind::kEnter &&
                      key.label == "enter",
                  "keyboard: row 4 col 1 is enter");
            check(keyboard_key_at(4, 2, &key) &&
                      key.kind == KeyboardKeyKind::kDismiss &&
                      key.label == "dismiss",
                  "keyboard: row 4 col 2 is dismiss");
            check(!keyboard_key_at(-1, 0, &key),
                  "keyboard: row -1 lookup refused");
            check(!keyboard_key_at(5, 0, &key),
                  "keyboard: row 5 lookup refused");
            check(!keyboard_key_at(0, 10, &key),
                  "keyboard: row 0 col 10 lookup refused");
            check(!keyboard_key_at(2, 9, &key),
                  "keyboard: row 2 col 9 lookup refused");
            check(!keyboard_key_at(4, 3, &key),
                  "keyboard: row 4 col 3 lookup refused");
            check(!keyboard_key_at(0, 0, nullptr),
                  "keyboard: null out refused");
            check(std::string(VrKeyboard::key_kind_name(
                      KeyboardKeyKind::kChar)) == "char",
                  "keyboard: key kind name char");
            check(std::string(VrKeyboard::key_kind_name(
                      KeyboardKeyKind::kShift)) == "shift",
                  "keyboard: key kind name shift");
            check(std::string(VrKeyboard::key_kind_name(
                      KeyboardKeyKind::kBackspace)) == "backspace",
                  "keyboard: key kind name backspace");
            check(std::string(VrKeyboard::key_kind_name(
                      KeyboardKeyKind::kSpace)) == "space",
                  "keyboard: key kind name space");
            check(std::string(VrKeyboard::key_kind_name(
                      KeyboardKeyKind::kEnter)) == "enter",
                  "keyboard: key kind name enter");
            check(std::string(VrKeyboard::key_kind_name(
                      KeyboardKeyKind::kDismiss)) == "dismiss",
                  "keyboard: key kind name dismiss");
            check(std::string(VrKeyboard::event_name(
                      KeyboardEventKind::kCharTyped)) == "char_typed",
                  "keyboard: event name char_typed");
            check(std::string(VrKeyboard::event_name(
                      KeyboardEventKind::kBackspace)) == "backspace",
                  "keyboard: event name backspace");
            check(std::string(VrKeyboard::event_name(
                      KeyboardEventKind::kShiftChanged)) ==
                      "shift_changed",
                  "keyboard: event name shift_changed");
            check(std::string(VrKeyboard::event_name(
                      KeyboardEventKind::kSubmitted)) == "submitted",
                  "keyboard: event name submitted");
            check(std::string(VrKeyboard::event_name(
                      KeyboardEventKind::kDismissed)) == "dismissed",
                  "keyboard: event name dismissed");
        }

        // Config: max_chars in [1, 4096].
        {
            check(valid_keyboard_config(KeyboardConfig()),
                  "keyboard: default config valid");
            KeyboardConfig bad;
            bad.max_chars = 0;
            check(!valid_keyboard_config(bad),
                  "keyboard: max 0 refused");
            bad.max_chars = 4097;
            check(!valid_keyboard_config(bad),
                  "keyboard: max 4097 refused");
            bad.max_chars = 1;
            check(valid_keyboard_config(bad),
                  "keyboard: max 1 valid");
            bad.max_chars = 4096;
            check(valid_keyboard_config(bad),
                  "keyboard: max 4096 valid");
        }

        // Fresh keyboard: empty draft, shift down, no events.
        {
            VrKeyboard kb;
            check(kb.empty(), "keyboard: fresh draft empty");
            check(kb.size() == 0, "keyboard: fresh size 0");
            check(kb.text().empty(), "keyboard: fresh text empty");
            check(!kb.shift_armed(),
                  "keyboard: fresh shift disarmed");
            check(kb.events().empty(),
                  "keyboard: fresh events empty");
            check(kb.last_error().empty(),
                  "keyboard: fresh last_error empty");
        }

        // Typing: chars append in order, one event per press,
        // events() holds only the last call's events.
        {
            VrKeyboard kb;
            check(kb.press_key(2, 5), "keyboard: press h succeeds");
            check(kb.text() == "h", "keyboard: h typed");
            check(kb.size() == 1, "keyboard: size 1 after h");
            check(kb.events().size() == 1,
                  "keyboard: one event after h");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kCharTyped,
                  "keyboard: h event is char_typed");
            check(kb.events()[0].text == "h",
                  "keyboard: h event carries h");
            check(kb.press_key(1, 7), "keyboard: press i succeeds");
            check(kb.text() == "hi", "keyboard: hi typed");
            check(kb.events().size() == 1,
                  "keyboard: events cleared per call");
            check(kb.events()[0].text == "i",
                  "keyboard: second event carries i");
            check(kb.press_key(4, 0), "keyboard: press space succeeds");
            check(kb.text() == "hi ", "keyboard: space typed");
            check(kb.events()[0].text == " ",
                  "keyboard: space event carries a space");
            check(kb.press_key(1, 0), "keyboard: press q succeeds");
            check(kb.text() == "hi q", "keyboard: hi q typed");
        }

        // Shift: one-shot — the next character key types its
        // shifted label and disarms it; pressing shift while
        // armed disarms it; space and backspace do not consume
        // it.
        {
            VrKeyboard kb;
            check(kb.press_key(3, 0), "keyboard: shift press succeeds");
            check(kb.shift_armed(), "keyboard: shift armed");
            check(kb.events().size() == 1,
                  "keyboard: shift emits one event");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kShiftChanged,
                  "keyboard: shift event is shift_changed");
            check(kb.events()[0].text == "armed",
                  "keyboard: shift event says armed");
            check(kb.text().empty(),
                  "keyboard: shift types nothing");
            check(kb.press_key(2, 5), "keyboard: shifted h succeeds");
            check(kb.text() == "H", "keyboard: shift + h types H");
            check(!kb.shift_armed(),
                  "keyboard: char consumes the shift");
            check(kb.events()[0].text == "H",
                  "keyboard: shifted event carries H");
            check(kb.press_key(1, 7), "keyboard: i after shift succeeds");
            check(kb.text() == "Hi",
                  "keyboard: i after shift is lowercase");
            // Shift twice: armed, then cleared.
            check(kb.press_key(3, 0), "keyboard: shift re-arm succeeds");
            check(kb.shift_armed(), "keyboard: shift re-armed");
            check(kb.press_key(3, 0), "keyboard: shift toggle succeeds");
            check(!kb.shift_armed(),
                  "keyboard: shift toggles off");
            check(kb.events()[0].text == "cleared",
                  "keyboard: shift event says cleared");
            check(kb.press_key(2, 5), "keyboard: h after toggle succeeds");
            check(kb.text() == "Hih",
                  "keyboard: h after toggle is lowercase");
            // Shift + digit types the symbol.
            check(kb.press_key(3, 0), "keyboard: shift for digit succeeds");
            check(kb.press_key(0, 0), "keyboard: shifted 1 succeeds");
            check(kb.text() == "Hih!",
                  "keyboard: shift + 1 types !");
            check(!kb.shift_armed(),
                  "keyboard: digit consumes the shift");
            // Space does not consume shift.
            check(kb.press_key(3, 0), "keyboard: shift for space succeeds");
            check(kb.press_key(4, 0), "keyboard: space under shift succeeds");
            check(kb.text() == "Hih! ",
                  "keyboard: space under shift types a space");
            check(kb.shift_armed(),
                  "keyboard: space does not consume shift");
            check(kb.press_key(2, 5), "keyboard: h under shift succeeds");
            check(kb.text() == "Hih! H",
                  "keyboard: shift survives the space");
            check(!kb.shift_armed(),
                  "keyboard: h finally consumes the shift");
            // Backspace does not consume shift.
            check(kb.press_key(3, 0), "keyboard: shift for backspace succeeds");
            check(kb.press_key(3, 8),
                  "keyboard: backspace under shift succeeds");
            check(kb.text() == "Hih! ",
                  "keyboard: backspace under shift deletes");
            check(kb.shift_armed(),
                  "keyboard: backspace does not consume shift");
        }

        // Backspace: deletes the last character; on an empty
        // buffer it is a no-op success with no event.
        {
            VrKeyboard kb;
            check(kb.press_key(2, 5), "keyboard: backspace setup h");
            check(kb.press_key(1, 7), "keyboard: backspace setup i");
            check(kb.press_key(3, 8), "keyboard: backspace succeeds");
            check(kb.text() == "h", "keyboard: backspace deletes i");
            check(kb.events().size() == 1,
                  "keyboard: backspace emits one event");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kBackspace,
                  "keyboard: backspace event kind");
            check(kb.events()[0].text.empty(),
                  "keyboard: backspace event carries no text");
            check(kb.press_key(3, 8), "keyboard: backspace to empty succeeds");
            check(kb.text().empty(), "keyboard: backspace empties draft");
            check(kb.press_key(3, 8),
                  "keyboard: backspace on empty succeeds");
            check(kb.text().empty(),
                  "keyboard: backspace on empty stays empty");
            check(kb.events().empty(),
                  "keyboard: backspace on empty emits no event");
        }

        // Cap: a character past max_chars is refused — the
        // buffer is untouched, the shift stays armed, no event.
        {
            KeyboardConfig tiny;
            tiny.max_chars = 3;
            VrKeyboard kb(tiny);
            check(kb.press_key(2, 0), "keyboard: cap setup a");
            check(kb.press_key(2, 1), "keyboard: cap setup s");
            check(kb.press_key(2, 2), "keyboard: cap setup d");
            check(kb.text() == "asd", "keyboard: cap draft is asd");
            check(!kb.press_key(2, 3),
                  "keyboard: char past cap refused");
            check(kb.text() == "asd",
                  "keyboard: refused char keeps the draft");
            check(kb.events().empty(),
                  "keyboard: refused char emits no event");
            check(!kb.last_error().empty(),
                  "keyboard: refused char sets last_error");
            check(!kb.press_key(4, 0),
                  "keyboard: space past cap refused");
            check(kb.text() == "asd",
                  "keyboard: refused space keeps the draft");
            // The shift survives a cap refusal and still
            // applies to the next character that fits.
            check(kb.press_key(3, 0), "keyboard: shift before cap test");
            check(!kb.press_key(2, 3),
                  "keyboard: shifted char past cap refused");
            check(kb.shift_armed(),
                  "keyboard: cap refusal keeps the shift armed");
            check(kb.press_key(3, 8), "keyboard: backspace makes room");
            check(kb.text() == "as",
                  "keyboard: backspace frees one slot");
            check(kb.press_key(2, 2), "keyboard: d fits after backspace");
            check(kb.text() == "asD",
                  "keyboard: kept shift types the capital D");
            check(!kb.shift_armed(),
                  "keyboard: kept shift is consumed by D");
        }

        // Submit / dismiss, by key and by method.
        {
            VrKeyboard kb;
            check(kb.press_key(2, 5), "keyboard: submit setup h");
            check(kb.press_key(1, 7), "keyboard: submit setup i");
            check(kb.press_key(3, 0), "keyboard: submit setup shift");
            check(kb.press_key(4, 1), "keyboard: enter submits");
            check(kb.text().empty(),
                  "keyboard: enter clears the draft");
            check(!kb.shift_armed(),
                  "keyboard: submit clears the shift");
            check(kb.events().size() == 1,
                  "keyboard: submit emits one event");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kSubmitted,
                  "keyboard: submit event kind");
            check(kb.events()[0].text == "hi",
                  "keyboard: submit event carries hi");
            check(!kb.press_key(4, 1),
                  "keyboard: enter on empty refused");
            check(!kb.last_error().empty(),
                  "keyboard: empty enter sets last_error");
            check(kb.events().empty(),
                  "keyboard: refused enter emits no event");
            check(!kb.submit(), "keyboard: submit() on empty refused");
            check(kb.press_key(2, 0), "keyboard: method submit setup a");
            check(kb.press_key(1, 4), "keyboard: method submit setup t");
            // 'a' is row 2 col 0, 't' is row 1 col 4 — the two
            // presses above typed "at"; submit carries it.
            check(kb.submit(), "keyboard: submit() succeeds");
            check(kb.text().empty(),
                  "keyboard: submit() clears the draft");
            check(kb.events()[0].text == "at",
                  "keyboard: submit() event carries the draft");
            // Dismiss by key, then by method, then on empty.
            check(kb.press_key(2, 5), "keyboard: dismiss setup h");
            check(kb.press_key(1, 7), "keyboard: dismiss setup i");
            check(kb.press_key(3, 0), "keyboard: dismiss setup shift");
            check(kb.press_key(4, 2), "keyboard: dismiss key succeeds");
            check(kb.text().empty(),
                  "keyboard: dismiss key clears the draft");
            check(!kb.shift_armed(),
                  "keyboard: dismiss key clears the shift");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kDismissed,
                  "keyboard: dismiss event kind");
            check(kb.events()[0].text.empty(),
                  "keyboard: dismiss event carries no text");
            check(kb.press_key(2, 5), "keyboard: method dismiss setup h");
            check(kb.dismiss(), "keyboard: dismiss() succeeds");
            check(kb.text().empty(),
                  "keyboard: dismiss() clears the draft");
            check(kb.dismiss(), "keyboard: dismiss() on empty succeeds");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kDismissed,
                  "keyboard: dismiss on empty still emits");
        }

        // Refusals: cells outside the layout, and a bad
        // config, leave the draft and the shift untouched.
        {
            VrKeyboard kb;
            check(kb.press_key(2, 5), "keyboard: refusal setup h");
            check(kb.press_key(3, 0), "keyboard: refusal setup shift");
            check(!kb.press_key(-1, 0),
                  "keyboard: row -1 refused");
            check(!kb.press_key(5, 0), "keyboard: row 5 refused");
            check(!kb.press_key(0, 10), "keyboard: col 10 refused");
            check(!kb.press_key(2, 9), "keyboard: col 9 refused");
            check(!kb.press_key(4, 3), "keyboard: col 3 refused");
            check(kb.text() == "h",
                  "keyboard: refusals keep the draft");
            check(kb.shift_armed(),
                  "keyboard: refusals keep the shift armed");
            check(kb.events().empty(),
                  "keyboard: refusals emit no events");
            check(!kb.last_error().empty(),
                  "keyboard: refusals set last_error");
            KeyboardConfig bad;
            bad.max_chars = 0;
            VrKeyboard bad_kb(bad);
            check(!bad_kb.press_key(2, 5),
                  "keyboard: press with bad config refused");
            check(!bad_kb.submit(),
                  "keyboard: submit with bad config refused");
            check(!bad_kb.dismiss(),
                  "keyboard: dismiss with bad config refused");
            check(!bad_kb.last_error().empty(),
                  "keyboard: bad config sets last_error");
        }

        // clear(): silent, clears the draft and the shift.
        {
            VrKeyboard kb;
            check(kb.press_key(2, 0), "keyboard: clear setup a");
            check(kb.press_key(2, 1), "keyboard: clear setup s");
            check(kb.press_key(3, 0), "keyboard: clear setup shift");
            kb.clear();
            check(kb.text().empty(), "keyboard: clear empties draft");
            check(!kb.shift_armed(), "keyboard: clear disarms shift");
        }

        // submit_to_log(): the draft posts to the chat log as
        // a local echo; refusals keep the draft.
        {
            ChatLog log;
            VrKeyboard kb;
            // Type "heuuitq" (row 1: q w e r t y u i o p — e is
            // col 2, u col 6, i col 7, t col 4, q col 0; h is
            // row 2 col 5).
            check(kb.press_key(2, 5), "keyboard: log setup h");
            check(kb.press_key(1, 2), "keyboard: log setup e");
            check(kb.press_key(1, 6), "keyboard: log setup u");
            check(kb.press_key(1, 6), "keyboard: log setup u again");
            check(kb.press_key(1, 7), "keyboard: log setup i");
            check(kb.press_key(1, 4), "keyboard: log setup t");
            check(kb.press_key(1, 0), "keyboard: log setup q");
            check(kb.text() == "heuuitq",
                  "keyboard: log draft is heuuitq");
            check(kb.submit_to_log(log, "agent-1", "Me", 10.0),
                  "keyboard: submit_to_log succeeds");
            check(kb.text().empty(),
                  "keyboard: submit_to_log clears the draft");
            check(kb.events().size() == 1,
                  "keyboard: submit_to_log emits one event");
            check(kb.events()[0].kind ==
                      KeyboardEventKind::kSubmitted,
                  "keyboard: submit_to_log event kind");
            check(kb.events()[0].text == "heuuitq",
                  "keyboard: submit_to_log event carries the draft");
            check(log.count() == 1,
                  "keyboard: log holds one message");
            check(log.messages()[0].text == "heuuitq",
                  "keyboard: log message text matches");
            check(log.messages()[0].from_self,
                  "keyboard: log message is a local echo");
            check(log.messages()[0].agent_id == "agent-1",
                  "keyboard: log message agent id matches");
            check(log.messages()[0].display_name == "Me",
                  "keyboard: log message display name matches");
            check(near(log.messages()[0].posted_s, 10.0),
                  "keyboard: log message stamped 10.0");
            check(!kb.submit_to_log(log, "agent-1", "Me", 11.0),
                  "keyboard: submit_to_log on empty refused");
            check(log.count() == 1,
                  "keyboard: empty submit keeps the log");
            check(kb.press_key(1, 3), "keyboard: log refusal setup r");
            check(!kb.submit_to_log(log, "", "Me", 11.0),
                  "keyboard: submit_to_log with empty id refused");
            check(kb.text() == "r",
                  "keyboard: refused log post keeps the draft");
            check(log.count() == 1,
                  "keyboard: refused log post keeps the log");
            check(!kb.last_error().empty(),
                  "keyboard: refused log post sets last_error");
            check(!kb.submit_to_log(log, "agent-1", "", 11.0),
                  "keyboard: submit_to_log with empty name refused");
            check(kb.text() == "r",
                  "keyboard: empty name refusal keeps the draft");
            check(!kb.submit_to_log(log, "agent-1", "Me", 9.0),
                  "keyboard: submit_to_log backwards clock refused");
            check(kb.text() == "r",
                  "keyboard: backwards clock refusal keeps the draft");
            check(kb.submit_to_log(log, "agent-1", "Me", 11.0),
                  "keyboard: submit_to_log at 11.0 succeeds");
            check(log.count() == 2,
                  "keyboard: log holds two messages");
            check(log.messages()[1].text == "r",
                  "keyboard: second log message is r");
            // A draft past the log's own text cap is refused
            // by the log and the draft is kept.
            KeyboardConfig wide;
            wide.max_chars = 4096;
            VrKeyboard wide_kb(wide);
            for (int i = 0; i < 2000; ++i) {
                if (!wide_kb.press_key(2, 0)) break;
            }
            check(wide_kb.size() == 2000,
                  "keyboard: wide draft is 2000 chars");
            check(!wide_kb.submit_to_log(log, "agent-1", "Me", 12.0),
                  "keyboard: over-cap log post refused");
            check(wide_kb.size() == 2000,
                  "keyboard: over-cap refusal keeps the draft");
            check(log.count() == 2,
                  "keyboard: over-cap refusal keeps the log");
        }
    }

    // --- M6.7 idle / auto-away -----------------------------------------
    {
        // Config: default 600 s, valid [30, 3600].
        {
            IdleConfig def;
            check(def.away_after_s == 600.0,
                  "idle: default threshold 600 s");
            check(valid_idle_config(def), "idle: default config valid");
            IdleConfig low;
            low.away_after_s = 30.0;
            check(valid_idle_config(low), "idle: 30 s valid");
            IdleConfig high;
            high.away_after_s = 3600.0;
            check(valid_idle_config(high), "idle: 3600 s valid");
            IdleConfig under;
            under.away_after_s = 29.999;
            check(!valid_idle_config(under), "idle: 29.999 s invalid");
            IdleConfig over;
            over.away_after_s = 3600.001;
            check(!valid_idle_config(over), "idle: 3600.001 s invalid");
            IdleConfig nan_cfg;
            nan_cfg.away_after_s =
                std::numeric_limits<double>::quiet_NaN();
            check(!valid_idle_config(nan_cfg),
                  "idle: NaN threshold invalid");
            IdleConfig inf_cfg;
            inf_cfg.away_after_s =
                std::numeric_limits<double>::infinity();
            check(!valid_idle_config(inf_cfg),
                  "idle: infinite threshold invalid");
            check(std::string(IdleTracker::state_name(
                      IdleState::kActive)) == "active",
                  "idle: state name active");
            check(std::string(IdleTracker::state_name(
                      IdleState::kAway)) == "away",
                  "idle: state name away");
            check(std::string(IdleTracker::event_name(
                      IdleEventKind::kWentAway)) == "went_away",
                  "idle: event name went_away");
            check(std::string(IdleTracker::event_name(
                      IdleEventKind::kReturned)) == "returned",
                  "idle: event name returned");
            check(std::string(IdleTracker::event_name(
                      IdleEventKind::kReset)) == "reset",
                  "idle: event name reset");
        }

        // Initial state, activity, and the exclusive away
        // boundary.
        {
            IdleConfig cfg;
            cfg.away_after_s = 60.0;
            IdleTracker tracker(cfg);
            check(tracker.state() == IdleState::kActive,
                  "idle: starts active");
            check(!tracker.is_away(), "idle: starts not away");
            check(tracker.last_activity_s() == 0.0,
                  "idle: last activity 0.0 at start");
            check(tracker.last_seen_s() == 0.0,
                  "idle: last seen 0.0 at start");
            check(tracker.activity_count() == 0,
                  "idle: no activity yet");
            check(tracker.update_count() == 0,
                  "idle: no updates yet");
            check(tracker.away_count() == 0,
                  "idle: never away yet");
            check(tracker.idle_seconds(0.0) == 0.0,
                  "idle: 0 s idle at 0.0");
            check(tracker.status_line(0.0) == "active, idle 0 s",
                  "idle: status at start");
            check(tracker.events().empty(),
                  "idle: no events at start");

            // Activity at 10.0: last activity moves, no event
            // while active.
            check(tracker.note_activity(10.0),
                  "idle: activity at 10.0 lands");
            check(tracker.last_activity_s() == 10.0,
                  "idle: last activity 10.0");
            check(tracker.last_seen_s() == 10.0,
                  "idle: last seen 10.0");
            check(tracker.activity_count() == 1,
                  "idle: one activity noted");
            check(tracker.events().empty(),
                  "idle: activity while active is silent");
            check(tracker.idle_seconds(10.0) == 0.0,
                  "idle: 0 s idle at the activity");
            check(tracker.idle_seconds(40.0) == 30.0,
                  "idle: 30 s idle at 40.0");
            check(tracker.status_line(40.0) == "active, idle 30 s",
                  "idle: status at 40.0");

            // Exactly at the threshold: still active (the
            // boundary is exclusive).
            check(tracker.update(70.0),
                  "idle: update at 70.0 lands");
            check(!tracker.is_away(),
                  "idle: exactly at threshold stays active");
            check(tracker.events().empty(),
                  "idle: no event at the threshold");
            check(tracker.update_count() == 1,
                  "idle: one update landed");
            // Just past it: away, one kWentAway carrying the
            // idle seconds.
            check(tracker.update(70.001),
                  "idle: update at 70.001 lands");
            check(tracker.is_away(),
                  "idle: past threshold goes away");
            check(tracker.away_count() == 1, "idle: away once");
            check(tracker.events().size() == 1,
                  "idle: going away emits one event");
            check(tracker.events()[0].kind ==
                      IdleEventKind::kWentAway,
                  "idle: away event is kWentAway");
            check(near(tracker.events()[0].idle_s, 60.001),
                  "idle: away event carries 60.001 s");
            check(tracker.status_line(70.001) == "away, idle 60 s",
                  "idle: away status truncates to whole seconds");
            // Further updates while away: silent, no
            // duplicate event.
            check(tracker.update(100.0),
                  "idle: update while away lands");
            check(tracker.is_away(), "idle: stays away");
            check(tracker.away_count() == 1,
                  "idle: still away once");
            check(tracker.events().empty(),
                  "idle: update while away is silent");
            check(tracker.idle_seconds(100.0) == 90.0,
                  "idle: 90 s idle at 100.0");

            // Activity while away: back to active, one
            // kReturned carrying the ended idle time.
            check(tracker.note_activity(120.0),
                  "idle: activity at 120.0 lands");
            check(!tracker.is_away(),
                  "idle: activity returns to active");
            check(tracker.events().size() == 1,
                  "idle: return emits one event");
            check(tracker.events()[0].kind ==
                      IdleEventKind::kReturned,
                  "idle: return event is kReturned");
            check(near(tracker.events()[0].idle_s, 110.0),
                  "idle: return event carries 110 s");
            check(tracker.activity_count() == 2,
                  "idle: two activities noted");
            check(tracker.status_line(120.0) == "active, idle 0 s",
                  "idle: status after return");

            // A second away cycle counts again.
            check(tracker.update(180.001),
                  "idle: update at 180.001 lands");
            check(tracker.is_away(), "idle: second away cycle");
            check(tracker.away_count() == 2, "idle: away twice");
        }

        // Backwards / invalid clock refusals leave the state
        // untouched.
        {
            IdleConfig cfg;
            cfg.away_after_s = 60.0;
            IdleTracker tracker(cfg);
            check(tracker.note_activity(50.0),
                  "idle: activity at 50.0 lands");
            check(!tracker.note_activity(49.999),
                  "idle: backwards activity refused");
            check(tracker.last_activity_s() == 50.0,
                  "idle: backwards refusal keeps last activity");
            check(tracker.last_seen_s() == 50.0,
                  "idle: backwards refusal keeps last seen");
            check(!tracker.last_error().empty(),
                  "idle: backwards activity sets an error");
            check(tracker.events().empty(),
                  "idle: refused activity emits no event");
            check(!tracker.update(49.999),
                  "idle: backwards update refused");
            check(tracker.update_count() == 0,
                  "idle: refused update not counted");
            const double nan = std::numeric_limits<double>::quiet_NaN();
            check(!tracker.note_activity(nan),
                  "idle: NaN activity refused");
            check(!tracker.update(nan), "idle: NaN update refused");
            check(!tracker.note_activity(-1.0),
                  "idle: negative activity refused");
            check(!tracker.update(-1.0),
                  "idle: negative update refused");
            check(tracker.last_activity_s() == 50.0,
                  "idle: refusals keep last activity");
            check(tracker.update(200.0),
                  "idle: update at 200.0 lands");
            check(tracker.is_away(),
                  "idle: away after the refusals");
            check(!tracker.note_activity(150.0),
                  "idle: activity before last seen refused");
            check(tracker.is_away(),
                  "idle: refusal while away keeps away");
        }

        // Threshold setter: valid change, invalid refused,
        // applies on the next update, not at the setter.
        {
            IdleConfig cfg;
            cfg.away_after_s = 600.0;
            IdleTracker tracker(cfg);
            check(tracker.note_activity(0.0),
                  "idle: activity at 0.0 lands");
            check(tracker.set_away_after_s(30.0),
                  "idle: threshold 30 s lands");
            check(tracker.config().away_after_s == 30.0,
                  "idle: threshold is 30 s");
            check(!tracker.set_away_after_s(29.0),
                  "idle: threshold 29 s refused");
            check(tracker.config().away_after_s == 30.0,
                  "idle: refused setter keeps 30 s");
            check(!tracker.set_away_after_s(3601.0),
                  "idle: threshold 3601 s refused");
            const double nan = std::numeric_limits<double>::quiet_NaN();
            check(!tracker.set_away_after_s(nan),
                  "idle: NaN threshold refused");
            // Idle 100 s is already past the new 30 s
            // threshold, but the setter does not transition —
            // the next update does.
            check(!tracker.is_away(),
                  "idle: setter alone does not go away");
            check(tracker.update(100.0),
                  "idle: update at 100.0 lands");
            check(tracker.is_away(),
                  "idle: next update goes away at 30 s");
            check(near(tracker.events()[0].idle_s, 100.0),
                  "idle: away event carries 100 s");
        }

        // Reset: back to active at the given time, counts
        // cleared.
        {
            IdleConfig cfg;
            cfg.away_after_s = 60.0;
            IdleTracker tracker(cfg);
            check(tracker.note_activity(10.0),
                  "idle: activity at 10.0 lands");
            check(tracker.update(100.0),
                  "idle: update at 100.0 lands");
            check(tracker.is_away(), "idle: away before reset");
            check(tracker.reset(200.0),
                  "idle: reset at 200.0 lands");
            check(!tracker.is_away(),
                  "idle: reset returns to active");
            check(tracker.last_activity_s() == 200.0,
                  "idle: reset sets last activity");
            check(tracker.last_seen_s() == 200.0,
                  "idle: reset sets last seen");
            check(tracker.activity_count() == 0,
                  "idle: reset clears activity count");
            check(tracker.update_count() == 0,
                  "idle: reset clears update count");
            check(tracker.away_count() == 0,
                  "idle: reset clears away count");
            check(tracker.events().size() == 1,
                  "idle: reset emits one event");
            check(tracker.events()[0].kind == IdleEventKind::kReset,
                  "idle: reset event is kReset");
            check(tracker.events()[0].idle_s == 0.0,
                  "idle: reset event carries 0 s");
            check(tracker.status_line(200.0) == "active, idle 0 s",
                  "idle: status after reset");
            check(!tracker.reset(199.0),
                  "idle: backwards reset refused");
            check(tracker.last_activity_s() == 200.0,
                  "idle: refused reset keeps last activity");
            const double nan = std::numeric_limits<double>::quiet_NaN();
            check(!tracker.reset(nan), "idle: NaN reset refused");
            check(tracker.update(259.0),
                  "idle: update at 259.0 lands");
            check(!tracker.is_away(),
                  "idle: 59 s after reset stays active");
            check(tracker.update(260.001),
                  "idle: update at 260.001 lands");
            check(tracker.is_away(),
                  "idle: 60.001 s after reset goes away");
        }

        // idle_seconds() / status_line() never invent idle
        // time.
        {
            IdleTracker tracker;
            check(tracker.note_activity(100.0),
                  "idle: activity at 100.0 lands");
            check(tracker.idle_seconds(50.0) == 0.0,
                  "idle: earlier time reads 0 s idle");
            check(tracker.idle_seconds(
                      std::numeric_limits<double>::quiet_NaN()) == 0.0,
                  "idle: NaN time reads 0 s idle");
            check(tracker.status_line(50.0) == "active, idle 0 s",
                  "idle: earlier time status reads 0 s");
            check(tracker.status_line(
                      std::numeric_limits<double>::infinity()) ==
                          "active, idle 0 s",
                  "idle: infinite time status reads 0 s");
        }

        // A bad config refuses every mutating call until a
        // valid threshold repairs it.
        {
            IdleConfig bad;
            bad.away_after_s = 5.0;
            IdleTracker tracker(bad);
            check(!tracker.note_activity(10.0),
                  "idle: bad config refuses activity");
            check(!tracker.update(10.0),
                  "idle: bad config refuses update");
            check(!tracker.reset(10.0),
                  "idle: bad config refuses reset");
            check(tracker.last_activity_s() == 0.0,
                  "idle: bad config keeps last activity 0.0");
            check(tracker.state() == IdleState::kActive,
                  "idle: bad config keeps active");
            check(tracker.set_away_after_s(600.0),
                  "idle: valid threshold repairs the config");
            check(tracker.note_activity(10.0),
                  "idle: activity lands after repair");
            check(tracker.last_activity_s() == 10.0,
                  "idle: last activity 10.0 after repair");
        }

        // A fresh tracker with no activity goes away on
        // schedule — idle since 0.0, honestly.
        {
            IdleTracker tracker;
            check(tracker.update(599.0),
                  "idle: update at 599.0 lands");
            check(!tracker.is_away(),
                  "idle: no activity, 599 s stays active");
            check(tracker.update(600.001),
                  "idle: update at 600.001 lands");
            check(tracker.is_away(),
                  "idle: no activity, past 600 s goes away");
            check(near(tracker.events()[0].idle_s, 600.001),
                  "idle: away event carries 600.001 s");
        }
    }

    // --- M7.1 in-VR settings panel --------------------------------------
    {
        // Default panel geometry + validity.
        {
            UiPanel def = default_settings_panel();
            check(valid_ui_panel(def), "panel: default panel valid");
            check(def.id == 0, "panel: default panel id 0");
            check(near3(def.center, 1.5, 0.0, 1.6),
                  "panel: default centre 1.5 m out at 1.6 m");
            check(near(def.width_m, 0.9), "panel: default width 0.9 m");
            check(near(def.height_m, 0.7), "panel: default height 0.7 m");
            check(near(def.height_m / kSettingsPanelRowCount, 0.1),
                  "panel: rows are 0.1 m high");
            check(kSettingsPanelRowCount == 7, "panel: seven rows");
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.is_valid(), "panel: default panel valid");
            check(panel.visible(), "panel: visible by default");
            check(panel.settings() == &settings,
                  "panel: settings pointer kept");
            check(panel.panel().id == 0, "panel: panel id 0");
        }
        // Null settings / invalid panel refuse.
        {
            ComfortSettings settings;
            SettingsPanel null_panel(nullptr);
            check(!null_panel.is_valid(), "panel: null settings invalid");
            check(!null_panel.handle_click(0.5, 0.5),
                  "panel: null settings refuses clicks");
            UiPanel bad = default_settings_panel();
            bad.width_m = 0.0;
            SettingsPanel bad_panel(&settings, bad);
            check(!bad_panel.is_valid(),
                  "panel: zero-width panel invalid");
            check(!bad_panel.handle_click(0.5, 0.5),
                  "panel: invalid panel refuses clicks");
            check(bad_panel.row_label(0).empty(),
                  "panel: invalid panel has no labels");
            UiPanel bad_id = default_settings_panel(-3);
            SettingsPanel bad_id_panel(&settings, bad_id);
            check(!bad_id_panel.is_valid(),
                  "panel: negative panel id invalid");
        }
        // row_at mapping: v runs 1 (top) to 0 (bottom).
        {
            check(SettingsPanel::row_at(1.0) == 0,
                  "panel: v 1.0 is row 0");
            check(SettingsPanel::row_at(0.0) == 6,
                  "panel: v 0.0 is row 6");
            check(SettingsPanel::row_at(0.5) == 3,
                  "panel: v 0.5 is row 3");
            check(SettingsPanel::row_at(0.93) == 0,
                  "panel: v 0.93 is row 0");
            check(SettingsPanel::row_at(0.85) == 1,
                  "panel: v 0.85 is row 1");
            check(SettingsPanel::row_at(6.0 / 7.0) == 1,
                  "panel: boundary v 6/7 belongs to row 1");
            // 1.0 - 1.0/7.0 is one ulp below 6.0/7.0: the
            // same boundary, produced by subtraction from
            // the top edge the way a ray hit computes v.
            // Without the epsilon it maps to row 0.
            check(SettingsPanel::row_at(1.0 - 1.0 / 7.0) == 1,
                  "panel: boundary v 1-1/7 belongs to row 1");
            check(SettingsPanel::row_at(-0.01) == -1,
                  "panel: v below 0 is no row");
            check(SettingsPanel::row_at(1.01) == -1,
                  "panel: v above 1 is no row");
            check(SettingsPanel::row_at(std::nan("")) == -1,
                  "panel: NaN v is no row");
        }
        // Labels at defaults + names.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.row_label(0) == "Turn mode: snap",
                  "panel: default turn label");
            check(panel.row_label(1) == "Snap angle: 45 deg",
                  "panel: default snap label");
            check(panel.row_label(2) == "Locomotion: smooth",
                  "panel: default locomotion label");
            check(panel.row_label(3) == "Posture: standing",
                  "panel: default posture label");
            check(panel.row_label(4) == "Walk speed: 3.0 m/s",
                  "panel: default walk label");
            check(panel.row_label(5) == "Vignette: 0.00",
                  "panel: default vignette label");
            check(panel.row_label(6) == "Reset to defaults",
                  "panel: reset label");
            check(panel.row_label(-1).empty(),
                  "panel: row -1 has no label");
            check(panel.row_label(7).empty(),
                  "panel: row 7 has no label");
            check(std::string(SettingsPanel::row_name(
                      SettingsPanelRow::kTurnMode)) == "turn_mode",
                  "panel: row name turn_mode");
            check(std::string(SettingsPanel::row_name(
                      SettingsPanelRow::kReset)) == "reset",
                  "panel: row name reset");
            check(std::string(SettingsPanel::event_name(
                      SettingsPanelEventKind::kSettingChanged)) ==
                      "setting_changed",
                  "panel: event name setting_changed");
            check(std::string(SettingsPanel::event_name(
                      SettingsPanelEventKind::kReset)) == "reset",
                  "panel: event name reset");
        }
        // Row centres: v = 1 - (row + 0.5) / 7.
        const double row_v[7] = {1.0 - 0.5 / 7.0, 1.0 - 1.5 / 7.0,
                                 1.0 - 2.5 / 7.0, 1.0 - 3.5 / 7.0,
                                 1.0 - 4.5 / 7.0, 1.0 - 5.5 / 7.0,
                                 1.0 - 6.5 / 7.0};
        // Turn mode toggles snap -> smooth -> snap, forwarding
        // the settings event each time.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.handle_click(0.5, row_v[0]),
                  "panel: turn row click lands");
            check(settings.values().turn_mode == TurnMode::kSmooth,
                  "panel: turn toggles to smooth");
            check(panel.events().size() == 1,
                  "panel: turn click emits one event");
            check(panel.events()[0].kind ==
                      SettingsPanelEventKind::kSettingChanged,
                  "panel: turn event is setting_changed");
            check(panel.events()[0].setting == "turn_mode",
                  "panel: turn event names turn_mode");
            check(near(panel.events()[0].value, 1.0),
                  "panel: turn event value 1.0 (smooth)");
            check(panel.row_label(0) == "Turn mode: smooth",
                  "panel: turn label follows the toggle");
            check(panel.handle_click(0.5, row_v[0]),
                  "panel: turn row click lands again");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "panel: turn toggles back to snap");
            check(near(panel.events()[0].value, 0.0),
                  "panel: turn event value 0.0 (snap)");
        }
        // Snap angle cycles 45 -> 90 -> 15 -> 30 -> 45.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            const double expected[4] = {90.0, 15.0, 30.0, 45.0};
            for (int i = 0; i < 4; ++i) {
                check(panel.handle_click(0.5, row_v[1]),
                      "panel: snap row click lands");
                check(near(settings.values().snap_turn_angle_deg,
                           expected[i]),
                      "panel: snap angle cycles");
                check(panel.events()[0].setting == "snap_turn_angle_deg",
                      "panel: snap event names the setting");
                check(near(panel.events()[0].value, expected[i]),
                      "panel: snap event carries the angle");
            }
            check(panel.row_label(1) == "Snap angle: 45 deg",
                  "panel: snap label back at 45 deg");
        }
        // A click exactly on the 6/7 boundary, produced as
        // 1 - 1/7, hits the snap-angle row, not turn mode.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.handle_click(0.5, 1.0 - 1.0 / 7.0),
                  "panel: boundary click lands");
            check(near(settings.values().snap_turn_angle_deg, 90.0),
                  "panel: boundary click cycles snap angle");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "panel: boundary click leaves turn mode alone");
        }
        // Locomotion + posture toggle.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.handle_click(0.5, row_v[2]),
                  "panel: locomotion row click lands");
            check(settings.values().locomotion_mode ==
                      LocomotionMode::kTeleport,
                  "panel: locomotion toggles to teleport");
            check(panel.events()[0].setting == "locomotion_mode",
                  "panel: locomotion event names the setting");
            check(near(panel.events()[0].value, 1.0),
                  "panel: locomotion event value 1.0 (teleport)");
            check(panel.row_label(2) == "Locomotion: teleport",
                  "panel: locomotion label follows the toggle");
            check(panel.handle_click(0.5, row_v[3]),
                  "panel: posture row click lands");
            check(settings.values().seated,
                  "panel: posture toggles to seated");
            check(panel.events()[0].setting == "seated",
                  "panel: posture event names seated");
            check(near(panel.events()[0].value, 1.0),
                  "panel: posture event value 1.0 (seated)");
            check(panel.row_label(3) == "Posture: seated",
                  "panel: posture label follows the toggle");
        }
        // Walk speed steps +0.5 and wraps 6.0 -> 0.5.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.handle_click(0.5, row_v[4]),
                  "panel: walk row click lands");
            check(near(settings.values().walk_speed_m_s, 3.5),
                  "panel: walk speed steps to 3.5");
            check(panel.events()[0].setting == "walk_speed_m_s",
                  "panel: walk event names the setting");
            settings.set_walk_speed_m_s(5.5);
            check(panel.handle_click(0.5, row_v[4]),
                  "panel: walk row click lands at 5.5");
            check(near(settings.values().walk_speed_m_s, 6.0),
                  "panel: walk speed steps to 6.0");
            check(panel.handle_click(0.5, row_v[4]),
                  "panel: walk row click lands at 6.0");
            check(near(settings.values().walk_speed_m_s, 0.5),
                  "panel: walk speed wraps 6.0 to 0.5");
            check(panel.row_label(4) == "Walk speed: 0.5 m/s",
                  "panel: walk label follows the wrap");
        }
        // Vignette cycles 0 -> 0.25 -> 0.5 -> 0.75 -> 1 -> 0.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            const double expected[5] = {0.25, 0.5, 0.75, 1.0, 0.0};
            for (int i = 0; i < 5; ++i) {
                check(panel.handle_click(0.5, row_v[5]),
                      "panel: vignette row click lands");
                check(near(settings.values().vignette_strength,
                           expected[i]),
                      "panel: vignette cycles");
                check(panel.events()[0].setting == "vignette_strength",
                      "panel: vignette event names the setting");
            }
            check(panel.row_label(5) == "Vignette: 0.00",
                  "panel: vignette label back at 0.00");
        }
        // Reset restores defaults and emits one kReset.
        {
            ComfortSettings settings;
            settings.set_turn_mode(TurnMode::kSmooth);
            settings.set_walk_speed_m_s(5.0);
            SettingsPanel panel(&settings);
            check(panel.handle_click(0.5, row_v[6]),
                  "panel: reset row click lands");
            check(settings.is_default(),
                  "panel: reset restores defaults");
            check(panel.events().size() == 1,
                  "panel: reset emits one event");
            check(panel.events()[0].kind ==
                      SettingsPanelEventKind::kReset,
                  "panel: reset event is kReset");
            check(panel.events()[0].setting.empty(),
                  "panel: reset event has no setting name");
            check(near(panel.events()[0].value, 0.0),
                  "panel: reset event value 0.0");
        }
        // u is ignored: the whole row is the button.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(panel.handle_click(0.0, row_v[0]),
                  "panel: click at u 0.0 lands");
            check(settings.values().turn_mode == TurnMode::kSmooth,
                  "panel: u 0.0 click toggles turn");
            check(panel.handle_click(1.0, row_v[0]),
                  "panel: click at u 1.0 lands");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "panel: u 1.0 click toggles turn back");
        }
        // Hidden panel refuses clicks; refused clicks leave
        // the settings alone and emit nothing.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            panel.set_visible(false);
            check(!panel.visible(), "panel: hidden after set_visible");
            check(!panel.handle_click(0.5, row_v[0]),
                  "panel: hidden panel refuses clicks");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "panel: hidden click leaves turn alone");
            check(panel.events().empty(),
                  "panel: hidden click emits nothing");
            check(!panel.last_error().empty(),
                  "panel: hidden click sets last_error");
            panel.set_visible(true);
            check(panel.handle_click(0.5, row_v[0]),
                  "panel: shown again, click lands");
            check(settings.values().turn_mode == TurnMode::kSmooth,
                  "panel: shown click toggles turn");
        }
        // Bad clicks refuse and leave the settings alone.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(!panel.handle_click(std::nan(""), row_v[0]),
                  "panel: NaN u refused");
            check(!panel.handle_click(0.5, std::nan("")),
                  "panel: NaN v refused");
            check(!panel.handle_click(0.5, -0.01),
                  "panel: v below 0 refused");
            check(!panel.handle_click(0.5, 1.01),
                  "panel: v above 1 refused");
            check(settings.is_default(),
                  "panel: refused clicks leave defaults");
            check(panel.events().empty(),
                  "panel: refused clicks emit nothing");
        }
        // handle_ui_event: only a click on this panel's id
        // applies; other kinds and other ids are ignored.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings, default_settings_panel(7));
            UiEvent press;
            press.kind = UiEventKind::kPress;
            press.panel_id = 7;
            press.u = 0.5;
            press.v = row_v[0];
            check(!panel.handle_ui_event(press),
                  "panel: press event ignored");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "panel: press leaves turn alone");
            UiEvent other;
            other.kind = UiEventKind::kClick;
            other.panel_id = 8;
            other.u = 0.5;
            other.v = row_v[0];
            check(!panel.handle_ui_event(other),
                  "panel: click on another panel ignored");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "panel: other-panel click leaves turn alone");
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 7;
            click.u = 0.5;
            click.v = row_v[0];
            check(panel.handle_ui_event(click),
                  "panel: click on own panel applies");
            check(settings.values().turn_mode == TurnMode::kSmooth,
                  "panel: own click toggles turn");
        }
        // End to end: the panel registered in a UiPointer,
        // aimed at with the ray, clicked with the trigger —
        // the click event drives the panel and flips posture.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "panel: panel registers in the pointer");
            const double origin[3] = {0.0, 0.0, 1.6};
            const double dir[3] = {1.0, 0.0, 0.0};
            check(pointer.update(origin, dir, false),
                  "panel: first pointer update lands");
            check(pointer.events().empty(),
                  "panel: first update is silent");
            check(pointer.hover().panel_id == 0,
                  "panel: ray hovers the panel");
            check(near(pointer.hover().u, 0.5),
                  "panel: hover u 0.5");
            check(near(pointer.hover().v, 0.5),
                  "panel: hover v 0.5 (posture row)");
            check(pointer.update(origin, dir, true),
                  "panel: trigger press update lands");
            bool saw_press = false;
            for (const UiEvent& e : pointer.events()) {
                if (e.kind == UiEventKind::kPress) saw_press = true;
            }
            check(saw_press, "panel: press event on trigger down");
            check(pointer.update(origin, dir, false),
                  "panel: trigger release update lands");
            const UiEvent* click_event = nullptr;
            for (const UiEvent& e : pointer.events()) {
                if (e.kind == UiEventKind::kClick) click_event = &e;
            }
            check(click_event != nullptr,
                  "panel: click event on trigger release");
            check(click_event != nullptr &&
                      click_event->panel_id == 0,
                  "panel: click names the panel");
            check(panel.handle_ui_event(*click_event),
                  "panel: pointer click applies");
            check(settings.values().seated,
                  "panel: pointer click toggles posture to seated");
            check(panel.row_label(3) == "Posture: seated",
                  "panel: posture label follows the pointer click");
        }
        // The panel is a view, not a copy: a setting changed
        // behind its back shows in the labels.
        {
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            settings.set_snap_turn_angle_deg(30.0);
            check(panel.row_label(1) == "Snap angle: 30 deg",
                  "panel: label follows an outside change");
            settings.set_vignette_strength(0.5);
            check(panel.row_label(5) == "Vignette: 0.50",
                  "panel: vignette label follows an outside change");
        }
    }

    // --- M7.2 session resume / reconnect --------------------------
    // The retry policy is pure arithmetic (no clock, no
    // thread); the state machine is driven by tick(); the
    // end-to-end reconnect replays the stored login through
    // the controller against the mock base library.
    {
        // Policy: base 1 s, doubling, capped at 60 s.
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 0), 1.0),
              "resume: delay before retry 1 is 1 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 1), 2.0),
              "resume: delay before retry 2 is 2 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 2), 4.0),
              "resume: delay before retry 3 is 4 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 3), 8.0),
              "resume: delay before retry 4 is 8 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 4), 16.0),
              "resume: delay before retry 5 is 16 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 5), 32.0),
              "resume: delay before retry 6 is 32 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 6), 60.0),
              "resume: delay caps at 60 s");
        check(near(SessionResumer::next_delay_s(ResumeConfig(), 20), 60.0),
              "resume: delay stays capped");
        const ResumeConfig fast{0.1, 0.25, 3};
        check(near(SessionResumer::next_delay_s(fast, 0), 0.1),
              "resume: fast config delay 1 is 0.1 s");
        check(near(SessionResumer::next_delay_s(fast, 1), 0.2),
              "resume: fast config delay 2 is 0.2 s");
        check(near(SessionResumer::next_delay_s(fast, 2), 0.25),
              "resume: fast config delay caps at 0.25 s");
        // Config validation.
        check(valid_resume_config(ResumeConfig()),
              "resume: default config valid");
        check(valid_resume_config(fast), "resume: fast config valid");
        check(!valid_resume_config(ResumeConfig{0.0, 60.0, 5}),
              "resume: zero base delay invalid");
        check(!valid_resume_config(ResumeConfig{61.0, 60.0, 5}),
              "resume: base over 60 s invalid");
        check(!valid_resume_config(ResumeConfig{10.0, 5.0, 5}),
              "resume: cap below base invalid");
        check(!valid_resume_config(ResumeConfig{1.0, 601.0, 5}),
              "resume: cap over 600 s invalid");
        check(!valid_resume_config(ResumeConfig{1.0, 60.0, 0}),
              "resume: zero max attempts invalid");
        check(!valid_resume_config(ResumeConfig{1.0, 60.0, 21}),
              "resume: 21 max attempts invalid");
        // Names.
        check(std::string(SessionResumer::state_name(
                  ResumeState::kConnected)) == "connected",
              "resume: state name connected");
        check(std::string(SessionResumer::state_name(
                  ResumeState::kReconnecting)) == "reconnecting",
              "resume: state name reconnecting");
        check(std::string(SessionResumer::state_name(
                  ResumeState::kFailed)) == "failed",
              "resume: state name failed");
        check(std::string(SessionResumer::event_name(
                  ResumeEventKind::kAttemptStarted)) == "attempt-started",
              "resume: event name attempt-started");
        check(std::string(SessionResumer::event_name(
                  ResumeEventKind::kReconnected)) == "reconnected",
              "resume: event name reconnected");
        // Idle refusals: no session yet, so there is nothing
        // to drop and nothing to retry.
        {
            BaseBridge bridge;
            LoginController ctl(bridge);
            SessionResumer resumer(ctl);
            check(resumer.state() == ResumeState::kIdle,
                  "resume: idle before any login");
            check(resumer.settings() == nullptr,
                  "resume: null settings allowed");
            check(resumer.roster() == nullptr,
                  "resume: null roster allowed");
            check(!resumer.has_stored_credentials(),
                  "resume: no credentials before login");
            check(!resumer.on_dropped(1.0),
                  "resume: drop with no session refused");
            check(resumer.state() == ResumeState::kIdle,
                  "resume: refused drop leaves state");
            check(!resumer.tick(1.0),
                  "resume: tick with no session starts nothing");
            check(resumer.status_line(1.0) == "no session",
                  "resume: idle status line");
            resumer.stop();
            check(resumer.state() == ResumeState::kStopped,
                  "resume: stop from idle is harmless");
            check(resumer.status_line(2.0) == "reconnect stopped",
                  "resume: stopped status line");
            check(!resumer.tick(3.0),
                  "resume: tick after stop starts nothing");
            // A fresh login revives a stopped resumer.
            const LpLoginRequest req =
                mock_request("Test User", "not-a-real-password");
            LpLoginResult result{};
            check(resumer.on_connected(req, result),
                  "resume: fresh login after stop accepted");
            check(resumer.state() == ResumeState::kConnected,
                  "resume: connected after fresh login");
            check(resumer.has_stored_credentials(),
                  "resume: credentials stored after login");
        }
        // Backwards clock refused; a controller that refuses
        // to start counts as a failed attempt, not a stall.
        {
            BaseBridge bridge;  // never loaded: start() refuses
            LoginController ctl(bridge);
            SessionResumer resumer(ctl);
            const LpLoginRequest req =
                mock_request("Test User", "not-a-real-password");
            LpLoginResult result{};
            check(resumer.on_connected(req, result),
                  "resume: on_connected accepted");
            check(resumer.on_dropped(50.0), "resume: drop accepted");
            check(!resumer.tick(40.0),
                  "resume: backwards tick refused");
            check(!resumer.last_error().empty(),
                  "resume: backwards tick sets an error");
            check(resumer.state() == ResumeState::kDropped,
                  "resume: backwards tick leaves state");
            check(resumer.status_line(49.0).empty(),
                  "resume: backwards status refused");
            check(!resumer.tick(51.0),
                  "resume: refused start counts as a failed attempt");
            check(resumer.attempts() == 1,
                  "resume: refused start counted");
            check(resumer.state() == ResumeState::kDropped,
                  "resume: refused start stays dropped");
            check(!resumer.tick(52.0),
                  "resume: next retry not yet due after refusal");
            resumer.stop();
        }
    }

    // --- M7.2 end-to-end reconnect (mock base) --------------------
    // The drop / retry / reconnect cycle against the mock
    // library, and the exhausted-retries failure path.
    // Without the mock path these tests are skipped, not faked.
    if (argc < 2) {
        std::printf("no mock base path given — session-resume tests "
                    "skipped\n");
    } else {
        // Waits for a resumer event; records every event seen.
        struct ResumeWaiter {
            std::mutex mutex;
            std::condition_variable cv;
            std::vector<ResumeEvent> seen;
            void operator()(const ResumeEvent& e) {
                std::lock_guard<std::mutex> lock(mutex);
                seen.push_back(e);
                cv.notify_all();
            }
            bool wait_kind(ResumeEventKind kind, int ms) {
                return wait_count(kind, 1, ms);
            }
            bool wait_count(ResumeEventKind kind, int n, int ms) {
                std::unique_lock<std::mutex> lock(mutex);
                return cv.wait_for(
                    lock, std::chrono::milliseconds(ms),
                    [this, kind, n] { return count_locked(kind) >= n; });
            }
            int count_locked(ResumeEventKind kind) const {
                int n = 0;
                for (const ResumeEvent& e : seen)
                    if (e.kind == kind) ++n;
                return n;
            }
        };

        // Happy path: drop, retry at the base delay, reconnect,
        // and the settings + roster are exactly what they were.
        {
            BaseBridge mock;
            check(mock.load(argv[1]), "resume: mock base loads");
            LoginController ctl(mock);
            ComfortSettings settings;
            check(settings.set_snap_turn_angle_deg(45.0),
                  "resume: snap angle 45 set");
            check(settings.set_locomotion_mode(LocomotionMode::kTeleport),
                  "resume: teleport set");
            check(settings.set_seated(true), "resume: seated set");
            SocialRoster roster;
            AvatarPresence alice{};
            alice.agent_id = "avatar-alice";
            alice.display_name = "Alice";
            alice.position[0] = 1.0;
            check(roster.update_presence(alice, 0.0),
                  "resume: Alice arrives");
            AvatarPresence bob{};
            bob.agent_id = "avatar-bob";
            bob.display_name = "Bob";
            bob.position[0] = 2.0;
            check(roster.update_presence(bob, 0.0),
                  "resume: Bob arrives");
            check(roster.mute("avatar-alice"),
                  "resume: Alice muted before the drop");
            SessionResumer resumer(ctl, ResumeConfig(), &settings,
                                   &roster);
            ResumeWaiter waiter;
            resumer.set_event_callback(std::ref(waiter));
            check(resumer.settings() == &settings,
                  "resume: settings pointer kept");
            check(resumer.roster() == &roster,
                  "resume: roster pointer kept");
            // First login through the real controller.
            CallbackWaiter login_waiter;
            const LpLoginRequest req =
                mock_request("Test User", "not-a-real-password");
            check(ctl.start(req, std::ref(login_waiter)),
                  "resume: first login starts");
            check(login_waiter.wait(5000),
                  "resume: first login callback fired");
            check(login_waiter.outcome.status == BaseBridge::Status::kOk,
                  "resume: first login ok");
            check(resumer.on_connected(req, login_waiter.outcome.result),
                  "resume: on_connected accepted");
            check(resumer.state() == ResumeState::kConnected,
                  "resume: connected after first login");
            check(std::strcmp(resumer.last_result().agent_id,
                              "00000000-0000-0000-0000-000000000001") == 0,
                  "resume: last result stored");
            check(resumer.status_line(0.0) == "connected",
                  "resume: connected status line");
            ctl.join();
            // Drop at t=10: first retry at 11.
            check(resumer.on_dropped(10.0), "resume: drop accepted");
            check(resumer.state() == ResumeState::kDropped,
                  "resume: dropped after drop");
            check(resumer.status_line(10.0) ==
                      "connection dropped — retry 1/5 in 1s",
                  "resume: dropped status line");
            check(!resumer.tick(10.5),
                  "resume: tick before retry starts nothing");
            check(resumer.tick(11.0),
                  "resume: tick at retry time starts an attempt");
            check(resumer.state() == ResumeState::kReconnecting,
                  "resume: reconnecting during retry");
            check(resumer.attempts() == 1,
                  "resume: one attempt started");
            check(resumer.status_line(11.0) ==
                      "reconnecting (attempt 1/5)",
                  "resume: reconnecting status line");
            check(waiter.wait_kind(ResumeEventKind::kReconnected, 5000),
                  "resume: reconnected event fired");
            check(resumer.state() == ResumeState::kConnected,
                  "resume: connected after retry");
            check(resumer.attempts() == 0,
                  "resume: attempts reset after reconnect");
            ctl.join();
            // Survival: the settings and the roster are what
            // they were before the drop.
            check(near(settings.values().snap_turn_angle_deg, 45.0),
                  "resume: snap angle survived the drop");
            check(settings.values().locomotion_mode ==
                      LocomotionMode::kTeleport,
                  "resume: locomotion survived the drop");
            check(settings.values().seated,
                  "resume: posture survived the drop");
            check(roster.count() == 2,
                  "resume: roster size survived the drop");
            check(roster.has("avatar-alice") &&
                      roster.has("avatar-bob"),
                  "resume: roster members survived the drop");
            check(roster.is_muted("avatar-alice"),
                  "resume: mute survived the drop");
            // Second drop: the attempts start again at the
            // base delay, not where the first drop left off.
            check(resumer.on_dropped(20.0),
                  "resume: second drop accepted");
            check(resumer.tick(21.0),
                  "resume: second drop retries at the base delay");
            check(waiter.wait_count(ResumeEventKind::kReconnected, 2,
                                    5000),
                  "resume: second reconnect fired");
            check(resumer.state() == ResumeState::kConnected,
                  "resume: connected after second retry");
            ctl.join();
            resumer.stop();
            check(resumer.state() == ResumeState::kStopped,
                  "resume: stopped after the cycle");
            check(!resumer.has_stored_credentials(),
                  "resume: stop drops the credentials");
            check(resumer.status_line(30.0) == "reconnect stopped",
                  "resume: stopped status after the cycle");
        }
        // Failure path: every retry fails, the attempts are
        // spent, and the shell stops retrying.
        {
            BaseBridge mock;
            check(mock.load(argv[1]), "resume-fail: mock base loads");
            LoginController ctl(mock);
            const ResumeConfig fast{0.1, 0.4, 3};
            SessionResumer resumer(ctl, fast);
            ResumeWaiter waiter;
            resumer.set_event_callback(std::ref(waiter));
            const LpLoginRequest req =
                mock_request("Test User", "wrong-password");
            LpLoginResult fake{};
            check(resumer.on_connected(req, fake),
                  "resume-fail: on_connected accepted");
            check(resumer.on_dropped(100.0),
                  "resume-fail: drop accepted");
            check(resumer.status_line(100.0) ==
                      "connection dropped — retry 1/3 in 0s",
                  "resume-fail: dropped status line");
            check(!resumer.tick(100.05),
                  "resume-fail: early tick starts nothing");
            // First retry at 100.1; the tick lands just past it
            // (exact-equality times are 1-ulp fragile in binary
            // floating point, so the test ticks past the boundary).
            check(resumer.tick(100.11),
                  "resume-fail: first retry starts");
            check(waiter.wait_count(ResumeEventKind::kAttemptFailed, 1,
                                    5000),
                  "resume-fail: first attempt failed");
            check(resumer.state() == ResumeState::kDropped,
                  "resume-fail: dropped after first failure");
            check(resumer.attempts() == 1,
                  "resume-fail: one failed attempt");
            // Next retry at 100.1 + delay(1) 0.2 = 100.3.
            check(!resumer.tick(100.2),
                  "resume-fail: second retry not yet due");
            check(resumer.tick(100.32),
                  "resume-fail: second retry starts");
            check(waiter.wait_count(ResumeEventKind::kAttemptFailed, 2,
                                    5000),
                  "resume-fail: second attempt failed");
            // Next retry at 100.3 + delay(2) 0.4 = 100.7.
            check(!resumer.tick(100.5),
                  "resume-fail: third retry not yet due");
            check(resumer.tick(100.72),
                  "resume-fail: third retry starts");
            check(waiter.wait_kind(ResumeEventKind::kFailed, 5000),
                  "resume-fail: failed event fired");
            check(resumer.state() == ResumeState::kFailed,
                  "resume-fail: failed after three attempts");
            check(resumer.status_line(100.72) ==
                      "reconnect failed after 3 attempts",
                  "resume-fail: failed status line");
            check(!resumer.tick(200.0),
                  "resume-fail: tick after failure starts nothing");
            check(!resumer.on_dropped(200.0),
                  "resume-fail: drop with no session refused");
            // A fresh login revives the resumer.
            check(resumer.on_connected(req, fake),
                  "resume-fail: fresh login after failure");
            check(resumer.state() == ResumeState::kConnected,
                  "resume-fail: connected after fresh login");
            check(resumer.attempts() == 0,
                  "resume-fail: attempts reset by fresh login");
            resumer.stop();
            ctl.join();
        }
        // Stop during a retry: the in-flight attempt is
        // cancelled, the callback is suppressed, and a
        // login is refused while the retry is in flight.
        {
            BaseBridge mock;
            check(mock.load(argv[1]), "resume-stop: mock base loads");
            LoginController ctl(mock);
            SessionResumer resumer(ctl);
            ResumeWaiter waiter;
            resumer.set_event_callback(std::ref(waiter));
            const LpLoginRequest req =
                mock_request("slow-user", "not-a-real-password");
            LpLoginResult result{};
            check(resumer.on_connected(req, result),
                  "resume-stop: on_connected accepted");
            check(resumer.on_dropped(0.0),
                  "resume-stop: drop accepted");
            check(resumer.tick(1.0),
                  "resume-stop: slow retry starts");
            check(resumer.state() == ResumeState::kReconnecting,
                  "resume-stop: reconnecting during retry");
            check(!resumer.on_connected(req, result),
                  "resume-stop: login refused mid-retry");
            check(resumer.state() == ResumeState::kReconnecting,
                  "resume-stop: refusal leaves state");
            resumer.stop();
            check(resumer.state() == ResumeState::kStopped,
                  "resume-stop: stopped");
            check(!resumer.has_stored_credentials(),
                  "resume-stop: stop drops the credentials");
            check(ctl.state() == LoginController::State::kCancelled,
                  "resume-stop: controller cancelled");
            check(!waiter.wait_kind(ResumeEventKind::kReconnected, 500),
                  "resume-stop: cancelled run reports nothing");
            ctl.join();
        }
    }

    // --- M7.3 mirror-window status consolidation ------------------
    {
        // All-null: every line is a placeholder, the block keeps
        // its six-line shape, and nothing warns.
        MirrorStatus empty(nullptr, nullptr, nullptr, nullptr,
                           nullptr);
        check(empty.login_line(0.0) == "login: no session",
              "status-null: login placeholder");
        check(empty.frame_line() == "frame: no data",
              "status-null: frame placeholder");
        check(empty.boundary_line() == "boundary: no data",
              "status-null: boundary placeholder");
        check(empty.idle_line(0.0) == "idle: no data",
              "status-null: idle placeholder");
        check(empty.comfort_line() == "comfort: no data",
              "status-null: comfort placeholder");
        check(empty.voice_line() == "voice: no data",
              "status-null: voice placeholder");
        check(!empty.warning_active(), "status-null: no warning");
        const std::string empty_block = empty.block(0.0);
        check(empty_block ==
                  "login: no session\nframe: no data\nboundary: no "
                  "data\nidle: no data\ncomfort: no data\nvoice: no "
                  "data",
              "status-null: block is six placeholders");
        // A bad clock is refused, not rendered.
        check(empty.block(-1.0).empty() &&
                  !empty.last_error().empty(),
              "status-null: negative clock refused");
        check(empty.block(std::numeric_limits<double>::quiet_NaN())
                      .empty(),
              "status-null: NaN clock refused");
        check(empty.block(0.0) ==
                  "login: no session\nframe: no data\nboundary: no "
                  "data\nidle: no data\ncomfort: no data\nvoice: no "
                  "data",
              "status-null: refused block leaves state usable");
    }
    {
        // Fully wired, all defaults: the exact six lines.
        BaseBridge bridge;
        LoginController ctl(bridge);
        FrameTiming timing;
        BoundaryGuard guard;
        IdleTracker idle;
        ComfortSettings comfort;
        MirrorStatus status(&ctl, &timing, &guard, &idle, &comfort);
        check(status.login_line(0.0) == "login: idle",
              "status-default: login idle");
        check(status.frame_line() == "no frames yet",
              "status-default: frame no frames yet");
        check(status.boundary_line() == "no bounds yet",
              "status-default: boundary no bounds yet");
        check(status.idle_line(0.0) == "idle: active, idle 0 s",
              "status-default: idle active 0 s");
        check(status.comfort_line() ==
                  "comfort: snap 45°, smooth, standing, eye 1.70 m, "
                  "walk 3.0 m/s, vignette off",
              "status-default: comfort defaults");
        check(status.voice_line() == "voice: no data",
              "status-default: voice no data unwired");
        check(status.block(0.0) ==
                  "login: idle\nno frames yet\nno bounds yet\nidle: "
                  "active, idle 0 s\ncomfort: snap 45°, smooth, "
                  "standing, eye 1.70 m, walk 3.0 m/s, vignette off\n"
                  "voice: no data",
              "status-default: block exact");
        check(!status.warning_active(),
              "status-default: no warning at defaults");
    }
    {
        // Frame timing with recorded frames: the hud line flows
        // through verbatim.
        BaseBridge bridge;
        LoginController ctl(bridge);
        FrameTiming timing;
        MirrorStatus status(&ctl, &timing, nullptr, nullptr, nullptr);
        for (int i = 0; i < 10; ++i) {
            check(timing.record_frame(1.0 / 90.0),
                  "status-frame: record ok");
        }
        check(status.frame_line() ==
                  "frame 11.1 ms mean, 11.1 ms p95, 90.0 fps, "
                  "0 dropped",
              "status-frame: hud line verbatim");
        check(timing.record_frame(1.0 / 30.0),
              "status-frame: slow frame recorded");
        check(status.frame_line().find("1 dropped") !=
                  std::string::npos,
              "status-frame: dropped count flows through");
        check(!status.warning_active(),
              "status-frame: dropped frames are not a warning");
    }
    {
        // Boundary states flow through, and a warning lights
        // the block.
        BaseBridge bridge;
        LoginController ctl(bridge);
        BoundaryGuard guard;
        MirrorStatus status(&ctl, nullptr, &guard, nullptr, nullptr);
        check(guard.set_bounds(4.0, 4.0), "status-boundary: bounds ok");
        check(guard.update(0.0, 0.0), "status-boundary: update ok");
        check(status.boundary_line() ==
                  "boundary clear, 2.00 m to edge",
              "status-boundary: clear line");
        check(!status.warning_active(),
              "status-boundary: clear is no warning");
        check(guard.update(1.7, 0.0), "status-boundary: near update");
        check(status.boundary_line() ==
                  "boundary near, 0.30 m to edge",
              "status-boundary: near line");
        check(status.warning_active(),
              "status-boundary: near warns");
        check(guard.update(1.95, 0.0), "status-boundary: edge update");
        check(status.boundary_line() ==
                  "boundary at_edge, 0.05 m to edge",
              "status-boundary: at-edge line");
        check(status.warning_active(),
              "status-boundary: at-edge warns");
    }
    {
        // Idle away lights the block, and activity clears it.
        BaseBridge bridge;
        LoginController ctl(bridge);
        IdleTracker idle;
        MirrorStatus status(&ctl, nullptr, nullptr, &idle, nullptr);
        check(idle.note_activity(0.0), "status-idle: activity ok");
        check(idle.update(12.0), "status-idle: update ok");
        check(status.idle_line(12.0) == "idle: active, idle 12 s",
              "status-idle: active line");
        check(!status.warning_active(),
              "status-idle: active is no warning");
        check(idle.update(601.0), "status-idle: away update");
        check(status.idle_line(601.0) == "idle: away, idle 601 s",
              "status-idle: away line");
        check(status.warning_active(), "status-idle: away warns");
        check(idle.note_activity(602.0), "status-idle: return ok");
        check(status.idle_line(602.0) == "idle: active, idle 0 s",
              "status-idle: return line");
        check(!status.warning_active(),
              "status-idle: return clears the warning");
    }
    {
        // Comfort summary tracks the settings, not a copy:
        // smooth turn, teleport, seated, a faster walk, and a
        // vignette that is on all read through.
        BaseBridge bridge;
        LoginController ctl(bridge);
        ComfortSettings comfort;
        MirrorStatus status(&ctl, nullptr, nullptr, nullptr, &comfort);
        check(comfort.set_turn_mode(TurnMode::kSmooth),
              "status-comfort: smooth turn ok");
        check(comfort.set_locomotion_mode(LocomotionMode::kTeleport),
              "status-comfort: teleport ok");
        check(comfort.set_seated(true), "status-comfort: seated ok");
        check(comfort.set_walk_speed_m_s(4.5),
              "status-comfort: walk ok");
        check(comfort.set_vignette_strength(0.5),
              "status-comfort: vignette ok");
        check(status.comfort_line() ==
                  "comfort: smooth turn, teleport, seated, eye "
                  "1.20 m, walk 4.5 m/s, vignette 0.50",
              "status-comfort: non-default summary");
        check(comfort.set_turn_mode(TurnMode::kSnap),
              "status-comfort: snap back ok");
        check(comfort.set_snap_turn_angle_deg(15.0),
              "status-comfort: 15 deg ok");
        check(status.comfort_line().find("snap 15°") !=
                  std::string::npos,
              "status-comfort: snap angle flows through");
        comfort.reset();
        check(status.comfort_line() ==
                  "comfort: snap 45°, smooth, standing, eye 1.70 m, "
                  "walk 3.0 m/s, vignette off",
              "status-comfort: reset restores the summary");
    }
    {
        // The resumer's line is preferred over the
        // controller's: connected, then dropped with its
        // retry countdown — no mock base needed, the resumer
        // is driven through on_connected / on_dropped.
        BaseBridge bridge;
        LoginController ctl(bridge);
        SessionResumer resumer(ctl);
        MirrorStatus status(&ctl, nullptr, nullptr, nullptr, nullptr,
                            &resumer);
        check(status.login_line(0.0) == "login: no session",
              "status-resumer: idle resumer, no session");
        const LpLoginRequest req =
            mock_request("resume-user", "not-a-real-password");
        LpLoginResult result{};
        check(resumer.on_connected(req, result),
              "status-resumer: on_connected accepted");
        check(status.login_line(0.0) == "login: connected",
              "status-resumer: connected line");
        check(!status.warning_active(),
              "status-resumer: connected is no warning");
        check(resumer.on_dropped(0.0), "status-resumer: drop ok");
        check(status.login_line(0.0) ==
                  "login: connection dropped — retry 1/5 in 1s",
              "status-resumer: dropped line with countdown");
        check(status.login_line(0.4) ==
                  "login: connection dropped — retry 1/5 in 1s",
              "status-resumer: countdown rounds to whole seconds");
        // A backwards clock against the resumer falls back to
        // the controller's state name instead of inventing a
        // line: the controller never started, so "idle".
        check(status.login_line(-1.0) == "login: idle",
              "status-resumer: bad clock falls back to controller");
        resumer.stop();
        check(status.login_line(0.5) == "login: reconnect stopped",
              "status-resumer: stopped line");
    }
    {
        // A failed login (mock base, wrong password) reads as
        // "login: failed" and lights the warning.
        BaseBridge bridge;
        check(bridge.load(argv[1]), "status-login: mock loaded");
        LoginController ctl(bridge);
        MirrorStatus status(&ctl, nullptr, nullptr, nullptr, nullptr);
        CallbackWaiter waiter;
        check(ctl.start(mock_request("Test User", "wrong-password"),
                        std::ref(waiter)),
              "status-login: start ok");
        check(waiter.wait(2000), "status-login: callback fired");
        check(waiter.outcome.status == BaseBridge::Status::kFailed,
              "status-login: outcome failed");
        check(status.login_line(0.0) == "login: failed",
              "status-login: failed line");
        check(status.warning_active(), "status-login: failed warns");
        ctl.join();
    }

    // --- M11.6 mirror status voice line ---------------------------
    // The M7.3 block gains a sixth line: the wearer's mic (M10.2)
    // + the chat scope (M9.6) + the speaking count from the M4
    // roster — all from data the shell already holds. The line
    // reads the live subsystems, not copies, and a muted mic is
    // deliberately no warning.
    {
        // speaking_count(): the roster's speaking state, after
        // the hysteresis — muted avatars never count, a released
        // avatar stops counting, a removed one stops counting.
        SocialRoster roster;
        auto make_presence = [](const char* id, const char* name,
                                double x, double y, double z,
                                double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        check(roster.speaking_count() == 0,
              "voiceline: empty roster none speaking");
        check(roster.update_presence(
                  make_presence("a1", "Ada", 1, 0, 0, 0.5), 0.0),
              "voiceline: ada arrives");
        check(roster.speaking_count() == 1, "voiceline: one speaking");
        check(roster.update_presence(
                  make_presence("a2", "Bo", 2, 0, 0, 0.0), 0.0),
              "voiceline: bo arrives silent");
        check(roster.speaking_count() == 1,
              "voiceline: silent avatar not counted");
        check(roster.update_presence(
                  make_presence("a2", "Bo", 2, 0, 0, 0.8), 0.0),
              "voiceline: bo speaks");
        check(roster.speaking_count() == 2, "voiceline: two speaking");
        check(roster.mute("a1"), "voiceline: mute ada");
        check(roster.speaking_count() == 1,
              "voiceline: muted avatar not counted");
        check(roster.unmute("a1"), "voiceline: unmute ada");
        check(roster.speaking_count() == 1,
              "voiceline: unmute alone does not resume speaking");
        check(roster.update_presence(
                  make_presence("a1", "Ada", 1, 0, 0, 0.5), 0.0),
              "voiceline: ada re-fed");
        check(roster.speaking_count() == 2,
              "voiceline: re-fed level speaks again");
        for (int i = 0; i < 5; ++i) {
            check(roster.update_presence(
                      make_presence("a2", "Bo", 2, 0, 0, 0.0), 0.0),
                  "voiceline: bo quiet update");
        }
        check(roster.speaking_count() == 1,
              "voiceline: released avatar stops counting");
        check(roster.remove_presence("a1"), "voiceline: remove ada");
        check(roster.speaking_count() == 0,
              "voiceline: removed avatar not counted");
    }
    {
        // Mic only: the line is the mic's summary without its
        // "Mic: " prefix, and it tracks the live mic — muting
        // after construction changes the next line.
        MicState mic;
        MirrorStatus status(nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, &mic);
        check(status.voice_line() ==
                  "voice: live (open mic) | no data | no data",
              "voiceline: mic only open");
        check(mic.set_muted(true), "voiceline: mute ok");
        check(status.voice_line() == "voice: muted | no data | no data",
              "voiceline: mic muted");
        check(mic.set_muted(false), "voiceline: unmute ok");
        check(mic.set_mode(MicMode::kPushToTalk),
              "voiceline: ptt mode ok");
        check(status.voice_line() ==
                  "voice: push-to-talk (not talking) | no data | "
                  "no data",
              "voiceline: ptt not talking");
        check(mic.press_talk(), "voiceline: press talk ok");
        check(status.voice_line() ==
                  "voice: live (push-to-talk) | no data | no data",
              "voiceline: ptt live");
        check(mic.release_talk(), "voiceline: release talk ok");
        check(mic.set_muted(true), "voiceline: mute again ok");
        check(status.voice_line() == "voice: muted | no data | no data",
              "voiceline: line tracks the live mic");
        check(!status.warning_active(),
              "voiceline: muted mic is no warning");
    }
    {
        // Scope only: the scope's summary without its "chat
        // scope: " prefix; an invalid panel keeps its own line.
        SocialRoster roster;
        AvatarRig rig;
        ChatScopeSelector scope(&roster, &rig,
                                default_chat_scope_panel(9));
        MirrorStatus status(nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, nullptr, &scope);
        check(status.voice_line() ==
                  "voice: no data | nearby (20 m) | no data",
              "voiceline: scope only nearby");
        check(scope.set_scope(ChatScope::kShout),
              "voiceline: shout ok");
        check(status.voice_line() ==
                  "voice: no data | shout (100 m) | no data",
              "voiceline: scope shout");
        check(roster.update_presence(
                  [] {
                      AvatarPresence p;
                      p.agent_id = "a1";
                      p.display_name = "Ada";
                      p.position[0] = 1;
                      p.voice_level = 0.0;
                      return p;
                  }(),
                  0.0),
              "voiceline: ada listed for whisper");
        check(scope.set_scope(ChatScope::kWhisper),
              "voiceline: whisper ok");
        check(status.voice_line() ==
                  "voice: no data | whisper to Ada (10 m) | no data",
              "voiceline: scope whisper target");
        SocialRoster empty_roster;
        AvatarRig rig2;
        ChatScopeSelector empty_scope(&empty_roster, &rig2,
                                      default_chat_scope_panel(10));
        MirrorStatus empty_status(nullptr, nullptr, nullptr, nullptr,
                                  nullptr, nullptr, nullptr,
                                  &empty_scope);
        check(empty_scope.set_scope(ChatScope::kWhisper),
              "voiceline: whisper no target ok");
        check(empty_status.voice_line() ==
                  "voice: no data | whisper (no target) | no data",
              "voiceline: scope whisper no target");
        ChatScopeSelector invalid(nullptr, &rig);
        MirrorStatus invalid_status(nullptr, nullptr, nullptr, nullptr,
                                    nullptr, nullptr, nullptr, &invalid);
        check(invalid_status.voice_line() ==
                  "voice: no data | scope panel: invalid | no data",
              "voiceline: invalid scope panel");
    }
    {
        // Roster only: the speaking count, "0 speaking" with
        // nobody speaking — the count is never hidden.
        SocialRoster roster;
        MirrorStatus status(nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, nullptr, nullptr,
                            &roster);
        check(status.voice_line() ==
                  "voice: no data | no data | 0 speaking",
              "voiceline: roster only none");
        check(roster.update_presence(
                  [] {
                      AvatarPresence p;
                      p.agent_id = "a1";
                      p.display_name = "Ada";
                      p.position[0] = 1;
                      p.voice_level = 0.5;
                      return p;
                  }(),
                  0.0),
              "voiceline: ada speaks for roster line");
        check(status.voice_line() ==
                  "voice: no data | no data | 1 speaking",
              "voiceline: roster only one");
    }
    {
        // Fully wired: the exact sixth line and the exact
        // six-line block.
        BaseBridge bridge;
        LoginController ctl(bridge);
        FrameTiming timing;
        BoundaryGuard guard;
        IdleTracker idle;
        ComfortSettings comfort;
        MicState mic;
        SocialRoster roster;
        AvatarRig rig;
        ChatScopeSelector scope(&roster, &rig,
                                default_chat_scope_panel(11));
        auto make_presence = [](const char* id, const char* name,
                                double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = 1;
            p.voice_level = level;
            return p;
        };
        check(roster.update_presence(make_presence("a1", "Ada", 0.5),
                                     0.0),
              "voiceline: wired ada speaks");
        check(roster.update_presence(make_presence("a2", "Bo", 0.6),
                                     0.0),
              "voiceline: wired bo speaks");
        MirrorStatus status(&ctl, &timing, &guard, &idle, &comfort,
                            nullptr, &mic, &scope, &roster);
        check(status.voice_line() ==
                  "voice: live (open mic) | nearby (20 m) | "
                  "2 speaking",
              "voiceline: fully wired line");
        check(status.block(0.0) ==
                  "login: idle\nno frames yet\nno bounds yet\nidle: "
                  "active, idle 0 s\ncomfort: snap 45°, smooth, "
                  "standing, eye 1.70 m, walk 3.0 m/s, vignette off\n"
                  "voice: live (open mic) | nearby (20 m) | "
                  "2 speaking",
              "voiceline: fully wired block");
        check(!status.warning_active(),
              "voiceline: wired block is no warning");
    }

    // --- M11.7 teleport panel history rows --------------------------
    // The M7.5 panel gains Back / Forward rows from the M8.4
    // history: Home and landmark teleports record their
    // departure, and Back / Forward step the history — never
    // recorded, with their own event kinds. Without a history
    // the panel behaves exactly as before.
    {
        // Names.
        check(std::string(TeleportPanel::event_name(
                  TeleportPanelEventKind::kWentBack)) == "went-back",
              "histpanel: event name went-back");
        check(std::string(TeleportPanel::event_name(
                  TeleportPanelEventKind::kWentForward)) ==
                  "went-forward",
              "histpanel: event name went-forward");
        check(std::string(TeleportPanel::row_kind_name(
                  TeleportPanelRowKind::kBack)) == "back",
              "histpanel: row kind name back");
        check(std::string(TeleportPanel::row_kind_name(
                  TeleportPanelRowKind::kForward)) == "forward",
              "histpanel: row kind name forward");

        // Unwired: no history, no Back / Forward rows.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            check(panel.history() == nullptr,
                  "histpanel: no history by default");
            check(!panel.can_go_back(),
                  "histpanel: unwired cannot go back");
            check(!panel.can_go_forward(),
                  "histpanel: unwired cannot go forward");
            check(panel.row_count() == 2,
                  "histpanel: unwired is two rows");
            check(panel.row_kind(1) == TeleportPanelRowKind::kClose,
                  "histpanel: unwired row 1 is Close");
            check(panel.row_label(1) == "Close",
                  "histpanel: unwired Close label");
        }
        // An explicit null history is the same as none, in
        // both constructor shapes.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig, nullptr);
            check(panel.history() == nullptr,
                  "histpanel: null history unwired");
            check(panel.row_count() == 2,
                  "histpanel: null history is two rows");
            TeleportPanel panel_geom(&store, &rig, nullptr,
                                     default_teleport_panel(3));
            check(panel_geom.history() == nullptr,
                  "histpanel: null history unwired with geometry");
            check(panel_geom.row_count() == 2,
                  "histpanel: null history two rows with geometry");
        }
        // An invalid history is unwired too — it must not
        // invent rows for a history that cannot step.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory bad(nullptr);
            check(!bad.is_valid(), "histpanel: null-rig history invalid");
            TeleportPanel panel(&store, &rig, &bad);
            check(panel.history() == nullptr,
                  "histpanel: invalid history unwired");
            check(panel.row_count() == 2,
                  "histpanel: invalid history is two rows");
        }
        // Wired layout with an empty store: Home, Back,
        // Forward, Close — and the height follows.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            TeleportPanel panel(&store, &rig, &history);
            check(panel.history() == &history,
                  "histpanel: history pointer kept");
            check(panel.row_count() == 4,
                  "histpanel: wired empty store is four rows");
            check(near(panel.panel().height_m, 0.4),
                  "histpanel: wired height 0.4 m");
            check(panel.row_kind(0) == TeleportPanelRowKind::kHome,
                  "histpanel: wired row 0 is Home");
            check(panel.row_kind(1) == TeleportPanelRowKind::kBack,
                  "histpanel: wired row 1 is Back");
            check(panel.row_kind(2) == TeleportPanelRowKind::kForward,
                  "histpanel: wired row 2 is Forward");
            check(panel.row_kind(3) == TeleportPanelRowKind::kClose,
                  "histpanel: wired row 3 is Close");
            check(panel.row_kind(4) == TeleportPanelRowKind::kInvalid,
                  "histpanel: wired row 4 invalid");
            check(panel.row_label(0) == "Home",
                  "histpanel: wired Home label");
            check(panel.row_label(1) == "Back",
                  "histpanel: wired Back label");
            check(panel.row_label(2) == "Forward",
                  "histpanel: wired Forward label");
            check(panel.row_label(3) == "Close",
                  "histpanel: wired Close label");
            check(!panel.can_go_back(),
                  "histpanel: empty history cannot go back");
            check(!panel.can_go_forward(),
                  "histpanel: empty history cannot go forward");
        }
        // row_at with four rows: the boundary rule still
        // belongs to the row below.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            TeleportPanel panel(&store, &rig, &history);
            check(panel.row_at(0.9) == 0, "histpanel: row_at top");
            check(panel.row_at(0.75) == 1,
                  "histpanel: row_at boundary belongs below");
            check(panel.row_at(0.6) == 1, "histpanel: row_at Back");
            check(panel.row_at(0.5) == 2,
                  "histpanel: row_at boundary belongs below");
            check(panel.row_at(0.4) == 2, "histpanel: row_at Forward");
            check(panel.row_at(0.25) == 3,
                  "histpanel: row_at boundary belongs below");
            check(panel.row_at(0.1) == 3, "histpanel: row_at Close");
            check(panel.row_at(0.0) == 3, "histpanel: row_at bottom");
        }
        // Wired with landmarks: Back / Forward sit above the
        // landmark rows, which shift down by two.
        {
            auto mark = [](const char* id, const char* name,
                           const char* region, double x, double y,
                           double z) {
                Landmark m;
                m.id = id;
                m.name = name;
                m.region = region;
                m.position[0] = x;
                m.position[1] = y;
                m.position[2] = z;
                return m;
            };
            LandmarkStore store;
            AvatarRig rig;
            check(store.add_landmark(mark("l1", "Zebra", "Caledon", 200,
                                         200, 10)) &&
                      store.add_landmark(mark("l2", "Apple", "Caledon",
                                             10, 20, 30)),
                  "histpanel: landmarks added");
            TeleportHistory history(&rig);
            TeleportPanel panel(&store, &rig, &history);
            check(panel.row_count() == 6,
                  "histpanel: two landmarks wired is six rows");
            check(near(panel.panel().height_m, 0.6),
                  "histpanel: wired landmark height 0.6 m");
            check(panel.row_label(1) == "Back",
                  "histpanel: Back above the landmarks");
            check(panel.row_label(2) == "Forward",
                  "histpanel: Forward above the landmarks");
            check(panel.row_label(3) == "Apple",
                  "histpanel: first landmark shifted to row 3");
            check(panel.row_label(4) == "Zebra",
                  "histpanel: second landmark shifted to row 4");
            check(panel.row_label(5) == "Close",
                  "histpanel: Close last with landmarks");
            check(panel.row_kind(3) == TeleportPanelRowKind::kLandmark,
                  "histpanel: row 3 is a landmark");
            check(panel.row_kind(4) == TeleportPanelRowKind::kLandmark,
                  "histpanel: row 4 is a landmark");
            check(panel.row_at(0.75) == 1,
                  "histpanel: six-row Back v");
            check(panel.row_at(0.6) == 2,
                  "histpanel: six-row Forward v");
            check(panel.row_at(0.4) == 3,
                  "histpanel: six-row Apple v");
            check(panel.row_at(0.25) == 4,
                  "histpanel: six-row Zebra v");
        }
        // Back / Forward with empty stacks are refused, rig
        // untouched, no events.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            TeleportPanel panel(&store, &rig, &history);
            const double start[3] = {7.0, 8.0, 0.0};
            check(rig.reset(start, 15.0),
                  "histpanel: rig reset for empty-stack refusals");
            check(!panel.handle_click(0.5, 0.6),
                  "histpanel: Back with no history refused");
            check(!panel.handle_click(0.5, 0.4),
                  "histpanel: Forward with no history refused");
            check(near3(rig.feet(), 7.0, 8.0, 0.0),
                  "histpanel: refused steps leave the rig alone");
            check(near(rig.yaw_degrees(), 15.0),
                  "histpanel: refused steps leave the yaw alone");
            check(panel.events().empty(),
                  "histpanel: refused steps emit no events");
            check(!panel.last_error().empty(),
                  "histpanel: refused step sets an error");
        }
        // The full flow: Home and landmark clicks record
        // their departure, Back / Forward step through it,
        // a new teleport abandons the forward path, and the
        // last Back restores the original feet and yaw.
        {
            auto mark = [](const char* id, const char* name,
                           const char* region, double x, double y,
                           double z) {
                Landmark m;
                m.id = id;
                m.name = name;
                m.region = region;
                m.position[0] = x;
                m.position[1] = y;
                m.position[2] = z;
                return m;
            };
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            TeleportPanel panel(&store, &rig, &history);
            const double home[3] = {128.0, 128.0, 25.0};
            check(panel.set_home(home, 45.0),
                  "histpanel: home set for the flow");
            const double start[3] = {10.0, 20.0, 0.0};
            check(rig.reset(start, 90.0),
                  "histpanel: rig reset for the flow");
            check(!panel.can_go_back(),
                  "histpanel: no history before the first hop");
            check(panel.handle_click(0.5, 0.9),
                  "histpanel: Home click runs in the flow");
            check(near3(rig.feet(), 128.0, 128.0, 25.0),
                  "histpanel: Home click moves the rig");
            check(history.back_depth() == 1,
                  "histpanel: Home records the departure");
            check(panel.can_go_back(),
                  "histpanel: can go back after Home");
            check(!panel.can_go_forward(),
                  "histpanel: cannot go forward after Home");
            check(store.add_landmark(mark("l1", "Apple", "Caledon", 10,
                                         20, 30)),
                  "histpanel: Apple added in the flow");
            check(panel.row_count() == 5,
                  "histpanel: row count follows the store live");
            panel.refresh();
            check(panel.handle_click(0.5, 0.3),
                  "histpanel: Apple click runs in the flow");
            check(near3(rig.feet(), 10.0, 20.0, 30.0),
                  "histpanel: Apple click moves the rig");
            check(near(rig.yaw_degrees(), 45.0),
                  "histpanel: Apple click preserves yaw");
            check(history.back_depth() == 2,
                  "histpanel: Apple records home as the departure");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          TeleportPanelEventKind::kTeleported &&
                      panel.events()[0].name == "Apple",
                  "histpanel: Apple click is still a teleport event");
            check(panel.handle_click(0.5, 0.7),
                  "histpanel: Back click runs");
            check(near3(rig.feet(), 128.0, 128.0, 25.0),
                  "histpanel: Back returns home");
            check(near(rig.yaw_degrees(), 45.0),
                  "histpanel: Back restores the home yaw");
            check(history.back_depth() == 1 &&
                      history.forward_depth() == 1,
                  "histpanel: Back shifts one entry to forward");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          TeleportPanelEventKind::kWentBack &&
                      panel.events()[0].name == "Back",
                  "histpanel: Back emits went-back, not teleported");
            check(near3(panel.events()[0].position, 128.0, 128.0, 25.0),
                  "histpanel: Back event carries the destination");
            check(panel.handle_click(0.5, 0.5),
                  "histpanel: Forward click runs");
            check(near3(rig.feet(), 10.0, 20.0, 30.0),
                  "histpanel: Forward returns to Apple");
            check(history.back_depth() == 2 &&
                      history.forward_depth() == 0,
                  "histpanel: Forward shifts the entry back");
            check(panel.events()[0].kind ==
                      TeleportPanelEventKind::kWentForward &&
                      panel.events()[0].name == "Forward",
                  "histpanel: Forward emits went-forward");
            check(panel.handle_click(0.5, 0.7),
                  "histpanel: second Back click runs");
            check(near3(rig.feet(), 128.0, 128.0, 25.0),
                  "histpanel: second Back is home again");
            check(panel.can_go_forward(),
                  "histpanel: can go forward after the second Back");
            check(panel.handle_click(0.5, 0.3),
                  "histpanel: new teleport after Back runs");
            check(near3(rig.feet(), 10.0, 20.0, 30.0),
                  "histpanel: new teleport lands on Apple");
            check(!panel.can_go_forward(),
                  "histpanel: new teleport abandons the forward path");
            check(history.back_depth() == 2,
                  "histpanel: new teleport records its departure");
            check(panel.handle_click(0.5, 0.7),
                  "histpanel: Back after the new teleport runs");
            check(near3(rig.feet(), 128.0, 128.0, 25.0),
                  "histpanel: Back after the new teleport is home");
            check(panel.handle_click(0.5, 0.7),
                  "histpanel: last Back click runs");
            check(near3(rig.feet(), 10.0, 20.0, 0.0),
                  "histpanel: last Back is the start position");
            check(near(rig.yaw_degrees(), 90.0),
                  "histpanel: last Back restores the start yaw");
            check(!panel.can_go_back(),
                  "histpanel: back stack empty at the start");
            check(!panel.handle_click(0.5, 0.7),
                  "histpanel: Back past the start refused");
            check(near3(rig.feet(), 10.0, 20.0, 0.0),
                  "histpanel: refused Back leaves the rig alone");
        }
        // A teleport to where the wearer already is records
        // once, not twice: the duplicate departure is a
        // no-op, so one Back is the whole chain.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            TeleportPanel panel(&store, &rig, &history);
            check(panel.handle_click(0.5, 0.9),
                  "histpanel: Home click at home runs");
            check(history.back_depth() == 1,
                  "histpanel: first Home at home records once");
            check(panel.handle_click(0.5, 0.9),
                  "histpanel: second Home click at home runs");
            check(history.back_depth() == 1,
                  "histpanel: duplicate departure is not recorded");
            check(panel.handle_click(0.5, 0.6),
                  "histpanel: Back after the duplicate runs");
            check(history.back_depth() == 0 &&
                      history.forward_depth() == 1,
                  "histpanel: one Back empties the chain");
        }
        // set_history() wires and unwires after construction;
        // the row count follows live, the height waits for
        // refresh() — the same split as landmarks.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            TeleportHistory bad(nullptr);
            TeleportPanel panel(&store, &rig);
            check(panel.row_count() == 2,
                  "histpanel: set_history starts unwired");
            panel.set_history(&bad);
            check(panel.history() == nullptr,
                  "histpanel: set_history refuses an invalid history");
            check(panel.row_count() == 2,
                  "histpanel: invalid set_history adds no rows");
            panel.set_history(&history);
            check(panel.history() == &history,
                  "histpanel: set_history wires the history");
            check(panel.row_count() == 4,
                  "histpanel: row count grows on wiring");
            check(near(panel.panel().height_m, 0.2),
                  "histpanel: height is stale until refresh");
            check(panel.row_label(1) == "Back",
                  "histpanel: Back label live before refresh");
            panel.refresh();
            check(near(panel.panel().height_m, 0.4),
                  "histpanel: refresh grows the height");
            panel.set_history(nullptr);
            check(panel.history() == nullptr,
                  "histpanel: set_history null unwires");
            check(panel.row_count() == 2,
                  "histpanel: row count shrinks on unwiring");
            panel.refresh();
            check(near(panel.panel().height_m, 0.2),
                  "histpanel: refresh shrinks the height");
        }
        // The UiPointer wiring: a click on the Back row steps
        // the history, and only a click on this panel's id
        // applies.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportHistory history(&rig);
            UiPanel panel_geom = default_teleport_panel(11);
            TeleportPanel panel(&store, &rig, &history, panel_geom);
            const double home[3] = {1.0, 2.0, 3.0};
            check(panel.set_home(home, 10.0),
                  "histpanel: home set for ui-event run");
            const double start[3] = {9.0, 9.0, 0.0};
            check(rig.reset(start, 60.0),
                  "histpanel: rig reset for ui-event run");
            UiEvent other_panel{UiEventKind::kClick, 99, 0.5, 0.9};
            check(!panel.handle_ui_event(other_panel),
                  "histpanel: click on another panel ignored");
            UiEvent hover{UiEventKind::kHoverEnter, 11, 0.5, 0.6};
            check(!panel.handle_ui_event(hover),
                  "histpanel: hover is not a click");
            UiEvent home_click{UiEventKind::kClick, 11, 0.5, 0.9};
            check(panel.handle_ui_event(home_click),
                  "histpanel: ui click on the Home row runs");
            check(near3(rig.feet(), 1.0, 2.0, 3.0),
                  "histpanel: ui Home click teleports");
            check(history.back_depth() == 1,
                  "histpanel: ui Home click records the departure");
            UiEvent back_click{UiEventKind::kClick, 11, 0.5, 0.6};
            check(panel.handle_ui_event(back_click),
                  "histpanel: ui click on the Back row runs");
            check(near3(rig.feet(), 9.0, 9.0, 0.0),
                  "histpanel: ui Back click steps back");
            check(near(rig.yaw_degrees(), 60.0),
                  "histpanel: ui Back click restores the yaw");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          TeleportPanelEventKind::kWentBack,
                  "histpanel: ui Back click emits went-back");
            panel.set_visible(false);
            check(!panel.handle_ui_event(back_click),
                  "histpanel: ui click on a hidden panel ignored");
        }
    }

    {
        // --- M7.4 in-VR logout / quit flow -------------------------
        // The confirm panel (M7.1 pattern) and the teardown
        // order: frame loop stops, resumer stops, bridge
        // logs out, bridge unloads. The hooks record the
        // order; the mock base's lp_logout is a no-op, so
        // the harness proves the call is made in the right
        // order, not what the real DLL does with it.
        check(LogoutFlow::row_at(0.9) == 0, "logout: row_at top");
        check(LogoutFlow::row_at(1.0) == 0, "logout: row_at top edge");
        check(LogoutFlow::row_at(0.51) == 0, "logout: row_at above middle");
        check(LogoutFlow::row_at(0.5) == 1,
              "logout: row_at boundary belongs to the row below");
        // The same boundary produced by subtraction from
        // the top edge, the way a ray hit computes v.
        check(LogoutFlow::row_at(1.0 - 1.0 / 2.0) == 1,
              "logout: boundary v 1-1/2 belongs to row 1");
        check(LogoutFlow::row_at(0.1) == 1, "logout: row_at bottom");
        check(LogoutFlow::row_at(0.0) == 1, "logout: row_at bottom edge");
        check(LogoutFlow::row_at(-0.1) == -1, "logout: row_at below");
        check(LogoutFlow::row_at(1.1) == -1, "logout: row_at above");
        check(LogoutFlow::row_at(std::numeric_limits<double>::quiet_NaN()) ==
                  -1,
              "logout: row_at NaN");
        check(std::string(LogoutFlow::state_name(LogoutState::kConfirming)) ==
                  "confirming",
              "logout: state name");
        check(std::string(LogoutFlow::mode_name(LogoutMode::kQuit)) == "quit",
              "logout: mode name");
        check(std::string(LogoutFlow::outcome_name(LogoutOutcome::kQuit)) ==
                  "quit",
              "logout: outcome name");
        check(std::string(LogoutFlow::event_name(LogoutEventKind::kOpened)) ==
                  "opened",
              "logout: event name");
        check(std::string(LogoutFlow::row_name(LogoutPanelRow::kCancel)) ==
                  "cancel",
              "logout: row name");
        {
            UiPanel panel = default_logout_panel(7);
            check(valid_ui_panel(panel), "logout: default panel valid");
            check(panel.width_m == 0.9 && panel.height_m == 0.4,
                  "logout: default panel size");
        }
        {
            // An invalid panel refuses every request and click.
            UiPanel bad = default_logout_panel(0);
            bad.width_m = 0.0;
            LogoutFlow flow(nullptr, nullptr, bad);
            check(!flow.is_valid(), "logout: bad panel invalid");
            check(!flow.request_logout(), "logout: bad panel refuses open");
            check(!flow.confirm(), "logout: bad panel refuses confirm");
            check(!flow.cancel(), "logout: bad panel refuses cancel");
            check(!flow.handle_click(0.5, 0.9),
                  "logout: bad panel refuses click");
        }
        {
            // Labels are empty while hidden, and the confirm
            // label follows the mode once the panel opens.
            LogoutFlow flow(nullptr, nullptr);
            check(flow.is_valid(), "logout: default flow valid");
            check(flow.state() == LogoutState::kHidden,
                  "logout: starts hidden");
            check(!flow.visible(), "logout: starts invisible");
            check(flow.row_label(0).empty(),
                  "logout: no label while hidden");
            check(flow.row_label(2).empty(), "logout: bad row no label");
            check(!flow.confirm(), "logout: confirm refused while hidden");
            check(!flow.cancel(), "logout: cancel refused while hidden");
            check(!flow.handle_click(0.5, 0.9),
                  "logout: click refused while hidden");
            check(flow.request_logout(), "logout: request opens");
            check(flow.state() == LogoutState::kConfirming,
                  "logout: confirming after request");
            check(flow.visible(), "logout: visible after request");
            check(flow.mode() == LogoutMode::kLogout,
                  "logout: logout mode");
            check(flow.row_label(0) == "Log out — confirm",
                  "logout: logout confirm label");
            check(flow.row_label(1) == "Cancel", "logout: cancel label");
            check(!flow.request_quit(),
                  "logout: second request refused while confirming");
            check(flow.mode() == LogoutMode::kLogout,
                  "logout: refused request keeps the mode");
            check(!flow.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.9),
                  "logout: NaN u refused");
            check(!flow.handle_click(0.5, 1.5),
                  "logout: v outside refused");
            check(flow.state() == LogoutState::kConfirming,
                  "logout: refusals leave the flow open");
        }
        {
            // Cancel through the panel closes it with nothing
            // torn down.
            int calls = 0;
            LogoutTeardownHooks hooks;
            hooks.stop_frame_loop = [&calls] { ++calls; };
            hooks.unload_bridge = [&calls] { ++calls; };
            LogoutFlow flow(nullptr, nullptr, hooks);
            check(flow.request_logout(), "logout: cancel-run opens");
            check(flow.handle_click(0.5, 0.1),
                  "logout: cancel row click runs");
            check(flow.state() == LogoutState::kHidden,
                  "logout: cancel returns to hidden");
            check(flow.outcome() == LogoutOutcome::kNone,
                  "logout: cancel outcome none");
            check(!flow.quit_requested(), "logout: cancel is not a quit");
            check(calls == 0, "logout: cancel tears nothing down");
            check(flow.teardown_steps().empty(),
                  "logout: cancel records no steps");
            check(flow.events().size() == 2 &&
                      flow.events()[0].kind == LogoutEventKind::kOpened &&
                      flow.events()[1].kind == LogoutEventKind::kCancelled,
                  "logout: cancel events in order");
        }
        {
            // Confirm through the panel runs the full teardown
            // in order, with every hook called exactly once.
            std::vector<std::string> order;
            LogoutTeardownHooks hooks;
            hooks.stop_frame_loop = [&order] {
                order.push_back("frame_loop_stopped");
            };
            hooks.unload_bridge = [&order] {
                order.push_back("bridge_unloaded");
            };
            BaseBridge bridge;
            check(bridge.load(argv[1]), "logout: mock loaded");
            LoginController ctl(bridge);
            SessionResumer resumer(ctl);
            check(resumer.on_connected(
                      mock_request("resume-user", "not-a-real-password"),
                      LpLoginResult()),
                  "logout: resumer connected");
            check(resumer.has_stored_credentials(),
                  "logout: credentials stored before logout");
            LogoutFlow flow(&bridge, &resumer, hooks);
            check(flow.request_logout(), "logout: confirm-run opens");
            check(flow.handle_click(0.5, 0.9),
                  "logout: confirm row click runs");
            check(flow.state() == LogoutState::kDone,
                  "logout: done after confirm");
            check(!flow.visible(), "logout: hidden after confirm");
            check(flow.outcome() == LogoutOutcome::kLoggedOut,
                  "logout: logout outcome");
            check(!flow.quit_requested(), "logout: logout is not a quit");
            check(flow.teardown_steps().size() == 4,
                  "logout: four teardown steps");
            check(flow.teardown_steps()[0] ==
                      std::string(kLogoutStepFrameLoop),
                  "logout: step 1 frame loop");
            check(flow.teardown_steps()[1] == std::string(kLogoutStepResumer),
                  "logout: step 2 resumer");
            check(flow.teardown_steps()[2] ==
                      std::string(kLogoutStepBridgeLogout),
                  "logout: step 3 bridge logout");
            check(flow.teardown_steps()[3] ==
                      std::string(kLogoutStepBridgeUnload),
                  "logout: step 4 bridge unload");
            check(order.size() == 2 &&
                      order[0] == "frame_loop_stopped" &&
                      order[1] == "bridge_unloaded",
                  "logout: hooks ran in teardown order");
            check(resumer.state() == ResumeState::kStopped,
                  "logout: resumer stopped by the teardown");
            check(!resumer.has_stored_credentials(),
                  "logout: stored password zeroed by the teardown");
            check(flow.events().size() == 6 &&
                      flow.events()[0].kind == LogoutEventKind::kOpened &&
                      flow.events()[1].kind == LogoutEventKind::kConfirmed &&
                      flow.events()[2].kind ==
                          LogoutEventKind::kTeardownStep &&
                      flow.events()[2].step == "frame_loop_stopped" &&
                      flow.events()[5].step == "bridge_unloaded",
                  "logout: confirm events in order");
            check(!flow.confirm(), "logout: confirm refused once done");
            check(!flow.cancel(), "logout: cancel refused once done");
            // A new flow after the last one finished is a
            // fresh start: steps and events reset.
            check(flow.request_quit(), "logout: re-request after done");
            check(flow.mode() == LogoutMode::kQuit,
                  "logout: re-request takes the quit mode");
            check(flow.teardown_steps().empty(),
                  "logout: re-request resets the steps");
            check(flow.events().size() == 1 &&
                      flow.events()[0].kind == LogoutEventKind::kOpened,
                  "logout: re-request resets the events");
            check(flow.row_label(0) == "Quit app — confirm",
                  "logout: quit confirm label");
            check(flow.confirm(), "logout: quit confirm runs");
            check(flow.outcome() == LogoutOutcome::kQuit,
                  "logout: quit outcome");
            check(flow.quit_requested(), "logout: quit requested");
            ctl.join();
        }
        {
            // Null components skip their steps; the flow still
            // completes and the recorded order stays honest.
            LogoutFlow flow(nullptr, nullptr);
            check(flow.request_quit(), "logout: null-components opens");
            check(flow.confirm(), "logout: null-components confirms");
            check(flow.teardown_steps().empty(),
                  "logout: null components record no steps");
            check(flow.outcome() == LogoutOutcome::kQuit,
                  "logout: null-components quit outcome");
        }
        {
            // The UiPointer wiring: only a click on this
            // panel's id applies, and only while it is open.
            UiPanel panel = default_logout_panel(11);
            LogoutFlow flow(nullptr, nullptr, panel);
            UiEvent other_panel{UiEventKind::kClick, 99, 0.5, 0.9};
            check(!flow.handle_ui_event(other_panel),
                  "logout: click on another panel ignored");
            UiEvent hover{UiEventKind::kHoverEnter, 11, 0.5, 0.9};
            check(flow.request_logout(), "logout: ui-event run opens");
            check(!flow.handle_ui_event(hover),
                  "logout: hover is not a click");
            UiEvent click{UiEventKind::kClick, 11, 0.5, 0.1};
            check(flow.handle_ui_event(click),
                  "logout: ui click on the cancel row runs");
            check(flow.state() == LogoutState::kHidden,
                  "logout: ui cancel closes the panel");
            check(flow.request_logout(), "logout: ui-event run re-opens");
            UiEvent confirm{UiEventKind::kClick, 11, 0.5, 0.9};
            check(flow.handle_ui_event(confirm),
                  "logout: ui click on the confirm row runs");
            check(flow.state() == LogoutState::kDone,
                  "logout: ui confirm finishes the flow");
        }
    }

    // --- M7.5 quick teleport panel ----------------------------------
    {
        // Names.
        check(std::string(TeleportPanel::event_name(
                  TeleportPanelEventKind::kTeleported)) == "teleported",
              "teleport: event name teleported");
        check(std::string(TeleportPanel::event_name(
                  TeleportPanelEventKind::kClosed)) == "closed",
              "teleport: event name closed");
        check(std::string(TeleportPanel::row_kind_name(
                  TeleportPanelRowKind::kHome)) == "home",
              "teleport: row kind name home");
        check(std::string(TeleportPanel::row_kind_name(
                  TeleportPanelRowKind::kLandmark)) == "landmark",
              "teleport: row kind name landmark");
        check(std::string(TeleportPanel::row_kind_name(
                  TeleportPanelRowKind::kClose)) == "close",
              "teleport: row kind name close");
        check(std::string(TeleportPanel::row_kind_name(
                  TeleportPanelRowKind::kInvalid)) == "invalid",
              "teleport: row kind name invalid");

        // Default panel geometry + validity with an empty store.
        {
            LandmarkStore store;
            AvatarRig rig;
            UiPanel def = default_teleport_panel();
            check(valid_ui_panel(def), "teleport: default panel valid");
            check(def.id == 0, "teleport: default panel id 0");
            check(near3(def.center, 1.5, 0.0, 1.6),
                  "teleport: default centre 1.5 m out at 1.6 m");
            check(near(def.width_m, 0.9),
                  "teleport: default width 0.9 m");
            check(near(def.height_m, 0.2),
                  "teleport: default height 0.2 m (Home + Close)");
            TeleportPanel panel(&store, &rig);
            check(panel.is_valid(), "teleport: default panel valid");
            check(panel.visible(), "teleport: visible by default");
            check(panel.store() == &store,
                  "teleport: store pointer kept");
            check(panel.rig() == &rig, "teleport: rig pointer kept");
            check(panel.row_count() == 2,
                  "teleport: empty store is two rows");
            check(panel.row_kind(0) == TeleportPanelRowKind::kHome,
                  "teleport: row 0 is Home");
            check(panel.row_kind(1) == TeleportPanelRowKind::kClose,
                  "teleport: row 1 is Close");
            check(panel.row_kind(2) == TeleportPanelRowKind::kInvalid,
                  "teleport: row 2 invalid");
            check(panel.row_label(0) == "Home",
                  "teleport: Home label");
            check(panel.row_label(1) == "Close",
                  "teleport: Close label");
            check(panel.row_label(2).empty(),
                  "teleport: out-of-range label empty");
            check(near(panel.panel().height_m /
                           static_cast<double>(panel.row_count()),
                       0.1),
                  "teleport: rows are 0.1 m high");
        }
        // Null store / null rig / invalid panel refuse.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel null_store(nullptr, &rig);
            check(!null_store.is_valid(),
                  "teleport: null store invalid");
            check(!null_store.handle_click(0.5, 0.9),
                  "teleport: null store refuses clicks");
            TeleportPanel null_rig(&store, nullptr);
            check(!null_rig.is_valid(), "teleport: null rig invalid");
            check(!null_rig.handle_click(0.5, 0.9),
                  "teleport: null rig refuses clicks");
            UiPanel bad = default_teleport_panel(0);
            bad.width_m = 0.0;
            TeleportPanel bad_panel(&store, &rig, bad);
            check(!bad_panel.is_valid(),
                  "teleport: bad panel invalid");
            check(!bad_panel.handle_click(0.5, 0.9),
                  "teleport: bad panel refuses clicks");
        }
        // row_at with an empty store (2 rows).
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            check(panel.row_at(0.9) == 0, "teleport: row_at top");
            check(panel.row_at(1.0) == 0, "teleport: row_at top edge");
            check(panel.row_at(0.51) == 0,
                  "teleport: row_at above middle");
            check(panel.row_at(0.5) == 1,
                  "teleport: row_at boundary belongs to the row below");
            check(panel.row_at(0.1) == 1, "teleport: row_at bottom");
            check(panel.row_at(0.0) == 1, "teleport: row_at bottom edge");
            check(panel.row_at(-0.1) == -1, "teleport: row_at below");
            check(panel.row_at(1.1) == -1, "teleport: row_at above");
            check(panel.row_at(std::numeric_limits<double>::quiet_NaN()) ==
                      -1,
                  "teleport: row_at NaN");
        }
        // Home: set / refusals / the Home click.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            const double home[3] = {128.0, 128.0, 25.0};
            check(panel.set_home(home, 45.0), "teleport: set_home ok");
            check(near3(panel.home_feet(), 128.0, 128.0, 25.0),
                  "teleport: home feet read back");
            check(near(panel.home_yaw_degrees(), 45.0),
                  "teleport: home yaw read back");
            check(!panel.set_home(nullptr, 45.0),
                  "teleport: null home feet refused");
            const double nan_home[3] = {std::numeric_limits<double>::quiet_NaN(),
                                        128.0, 25.0};
            check(!panel.set_home(nan_home, 45.0),
                  "teleport: non-finite home feet refused");
            check(!panel.set_home(home,
                                  std::numeric_limits<double>::quiet_NaN()),
                  "teleport: non-finite home yaw refused");
            check(near3(panel.home_feet(), 128.0, 128.0, 25.0),
                  "teleport: refused set_home leaves home alone");
            const double start[3] = {10.0, 20.0, 0.0};
            check(rig.reset(start, 90.0), "teleport: rig reset for home");
            check(panel.handle_click(0.5, 0.9),
                  "teleport: Home click runs");
            check(near3(rig.feet(), 128.0, 128.0, 25.0),
                  "teleport: Home click moves the rig feet");
            check(near(rig.yaw_degrees(), 45.0),
                  "teleport: Home click sets the home yaw");
            check(panel.events().size() == 1,
                  "teleport: Home click emits one event");
            check(panel.events()[0].kind ==
                      TeleportPanelEventKind::kTeleported,
                  "teleport: Home click event is teleported");
            check(panel.events()[0].name == "Home",
                  "teleport: Home click event name");
            check(near3(panel.events()[0].position, 128.0, 128.0, 25.0),
                  "teleport: Home click event position");
        }
        // Default home is the origin at yaw 0.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            const double start[3] = {5.0, 5.0, 5.0};
            check(rig.reset(start, 30.0),
                  "teleport: rig reset for default home");
            check(panel.handle_click(0.5, 0.9),
                  "teleport: default Home click runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "teleport: default home is the origin");
            check(near(rig.yaw_degrees(), 0.0),
                  "teleport: default home yaw is 0");
        }
        // Landmark rows: order, labels, row_at, the landmark
        // click (yaw preserved, elevated z kept), refresh().
        {
            auto mark = [](const char* id, const char* name,
                           const char* region, double x, double y,
                           double z) {
                Landmark m;
                m.id = id;
                m.name = name;
                m.region = region;
                m.position[0] = x;
                m.position[1] = y;
                m.position[2] = z;
                return m;
            };
            LandmarkStore store;
            AvatarRig rig;
            check(store.add_landmark(mark("l1", "Zebra", "Caledon", 200,
                                         200, 10)) &&
                      store.add_landmark(mark("l2", "Apple", "Caledon",
                                             10, 20, 30)) &&
                      store.add_landmark(mark("l3", "Mango", "Bay City",
                                             50, 60, 70)),
                  "teleport: landmarks added");
            TeleportPanel panel(&store, &rig);
            check(panel.row_count() == 5,
                  "teleport: three landmarks is five rows");
            check(near(panel.panel().height_m, 0.5),
                  "teleport: height grows to five rows");
            check(panel.row_label(0) == "Home",
                  "teleport: landmark panel Home label");
            check(panel.row_label(1) == "Apple",
                  "teleport: landmarks listed name ascending");
            check(panel.row_label(2) == "Mango",
                  "teleport: second landmark label");
            check(panel.row_label(3) == "Zebra",
                  "teleport: third landmark label");
            check(panel.row_label(4) == "Close",
                  "teleport: landmark panel Close label");
            check(panel.row_kind(1) == TeleportPanelRowKind::kLandmark,
                  "teleport: row 1 is a landmark");
            check(panel.row_kind(3) == TeleportPanelRowKind::kLandmark,
                  "teleport: row 3 is a landmark");
            check(panel.row_kind(4) == TeleportPanelRowKind::kClose,
                  "teleport: row 4 is Close");
            check(panel.row_kind(5) == TeleportPanelRowKind::kInvalid,
                  "teleport: row 5 invalid");
            check(panel.row_kind(-1) == TeleportPanelRowKind::kInvalid,
                  "teleport: row -1 invalid");
            check(panel.row_at(0.9) == 0, "teleport: five-row top");
            check(panel.row_at(0.8) == 1,
                  "teleport: five-row boundary belongs below");
            check(panel.row_at(0.7) == 1, "teleport: five-row second");
            check(panel.row_at(0.6) == 2,
                  "teleport: five-row boundary belongs below");
            check(panel.row_at(0.5) == 2, "teleport: five-row middle");
            check(panel.row_at(0.4) == 3,
                  "teleport: five-row boundary belongs below");
            check(panel.row_at(0.3) == 3, "teleport: five-row fourth");
            check(panel.row_at(0.2) == 4,
                  "teleport: five-row boundary belongs below");
            check(panel.row_at(0.1) == 4, "teleport: five-row bottom");
            check(panel.row_at(0.0) == 4,
                  "teleport: five-row bottom edge");
            const double start[3] = {0.0, 0.0, 0.0};
            check(rig.reset(start, 90.0),
                  "teleport: rig reset for landmark click");
            check(panel.handle_click(0.5, 0.5),
                  "teleport: Mango click runs");
            check(near3(rig.feet(), 50.0, 60.0, 70.0),
                  "teleport: landmark click moves the rig feet");
            check(near(rig.yaw_degrees(), 90.0),
                  "teleport: landmark click preserves yaw");
            check(panel.events()[0].name == "Mango",
                  "teleport: landmark click event name");
            check(near3(panel.events()[0].position, 50.0, 60.0, 70.0),
                  "teleport: landmark click event position");
            check(panel.handle_click(0.5, 0.3),
                  "teleport: Zebra click runs");
            check(near3(rig.feet(), 200.0, 200.0, 10.0),
                  "teleport: elevated landmark z is kept");
            check(near(rig.yaw_degrees(), 90.0),
                  "teleport: elevated click preserves yaw");
        }
        // Close hides the panel; a hidden panel refuses clicks.
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            const double start[3] = {7.0, 8.0, 0.0};
            check(rig.reset(start, 15.0),
                  "teleport: rig reset for close");
            check(panel.handle_click(0.5, 0.1),
                  "teleport: Close click runs");
            check(!panel.visible(), "teleport: Close hides the panel");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          TeleportPanelEventKind::kClosed,
                  "teleport: Close emits kClosed");
            check(near3(rig.feet(), 7.0, 8.0, 0.0),
                  "teleport: Close leaves the rig alone");
            check(!panel.handle_click(0.5, 0.9),
                  "teleport: hidden panel refuses clicks");
            check(near3(rig.feet(), 7.0, 8.0, 0.0),
                  "teleport: refused click leaves the rig alone");
            panel.set_visible(true);
            check(panel.handle_click(0.5, 0.9),
                  "teleport: re-shown panel takes clicks again");
        }
        // Refusals: non-finite coordinates, v outside [0, 1].
        {
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            const double start[3] = {3.0, 4.0, 0.0};
            check(rig.reset(start, 0.0),
                  "teleport: rig reset for refusals");
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.9),
                  "teleport: NaN u refused");
            check(!panel.handle_click(
                      0.5, std::numeric_limits<double>::quiet_NaN()),
                  "teleport: NaN v refused");
            check(!panel.handle_click(0.5, -0.1),
                  "teleport: v below the panel refused");
            check(!panel.handle_click(0.5, 1.1),
                  "teleport: v above the panel refused");
            check(near3(rig.feet(), 3.0, 4.0, 0.0),
                  "teleport: refused clicks leave the rig alone");
            check(panel.events().empty(),
                  "teleport: refused clicks emit no events");
        }
        // refresh(): the geometry follows the live store, the
        // labels follow it without a refresh, and a removed
        // landmark simply stops being a row.
        {
            auto mark = [](const char* id, const char* name,
                           const char* region, double x, double y,
                           double z) {
                Landmark m;
                m.id = id;
                m.name = name;
                m.region = region;
                m.position[0] = x;
                m.position[1] = y;
                m.position[2] = z;
                return m;
            };
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel panel(&store, &rig);
            check(near(panel.panel().height_m, 0.2),
                  "teleport: empty store height 0.2 m");
            check(store.add_landmark(mark("l1", "Shop", "Bay City", 10,
                                         20, 30)),
                  "teleport: landmark added for refresh");
            check(panel.row_count() == 3,
                  "teleport: row count follows the store live");
            check(panel.row_label(1) == "Shop",
                  "teleport: label follows the store without refresh");
            check(near(panel.panel().height_m, 0.2),
                  "teleport: height is stale until refresh");
            panel.refresh();
            check(near(panel.panel().height_m, 0.3),
                  "teleport: refresh grows the height");
            check(store.remove_landmark("l1"),
                  "teleport: landmark removed for refresh");
            check(panel.row_count() == 2,
                  "teleport: row count drops on remove");
            check(panel.row_label(1) == "Close",
                  "teleport: removed landmark stops being a row");
            panel.refresh();
            check(near(panel.panel().height_m, 0.2),
                  "teleport: refresh shrinks the height");
            const double start[3] = {0.0, 0.0, 0.0};
            check(rig.reset(start, 0.0),
                  "teleport: rig reset after refresh");
            check(panel.handle_click(0.5, 0.9),
                  "teleport: Home still works after refresh");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "teleport: Home after refresh teleports");
        }
        // The UiPointer wiring: only a click on this panel's id
        // applies, and only while it is visible.
        {
            LandmarkStore store;
            AvatarRig rig;
            UiPanel panel_geom = default_teleport_panel(11);
            TeleportPanel panel(&store, &rig, panel_geom);
            const double start[3] = {9.0, 9.0, 0.0};
            check(rig.reset(start, 60.0),
                  "teleport: rig reset for ui-event run");
            UiEvent other_panel{UiEventKind::kClick, 99, 0.5, 0.9};
            check(!panel.handle_ui_event(other_panel),
                  "teleport: click on another panel ignored");
            UiEvent hover{UiEventKind::kHoverEnter, 11, 0.5, 0.9};
            check(!panel.handle_ui_event(hover),
                  "teleport: hover is not a click");
            UiEvent click{UiEventKind::kClick, 11, 0.5, 0.9};
            check(panel.handle_ui_event(click),
                  "teleport: ui click on the Home row runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "teleport: ui click teleports home");
            panel.set_visible(false);
            check(!panel.handle_ui_event(click),
                  "teleport: ui click on a hidden panel ignored");
        }
    }

    // --- M7.6 first-run onboarding in VR ------------------------------
    {
        const std::filesystem::path onb_tmp =
            unique_harness_dir("lpoculus_onboarding_harness");
        std::filesystem::remove_all(onb_tmp);
        std::filesystem::create_directories(onb_tmp);
        const std::string state_file =
            (onb_tmp / "onboarding_state.txt").string();
        const std::string tos_file =
            (onb_tmp / "tos_accepted.txt").string();

        // Names.
        check(std::string(onboarding_step_name(
                  OnboardingStep::kWelcome)) == "welcome",
              "onboarding: step name welcome");
        check(std::string(onboarding_step_name(
                  OnboardingStep::kTerms)) == "terms",
              "onboarding: step name terms");
        check(std::string(onboarding_step_name(
                  OnboardingStep::kComfort)) == "comfort",
              "onboarding: step name comfort");
        check(std::string(onboarding_step_name(
                  OnboardingStep::kDone)) == "done",
              "onboarding: step name done");
        check(std::string(OnboardingFlow::event_name(
                  OnboardingEventKind::kStepChanged)) == "step_changed",
              "onboarding: event name step_changed");
        check(std::string(OnboardingFlow::event_name(
                  OnboardingEventKind::kTermsAccepted)) ==
                  "terms_accepted",
              "onboarding: event name terms_accepted");
        check(std::string(OnboardingFlow::event_name(
                  OnboardingEventKind::kSettingChanged)) ==
                  "setting_changed",
              "onboarding: event name setting_changed");
        check(std::string(OnboardingFlow::event_name(
                  OnboardingEventKind::kSkipped)) == "skipped",
              "onboarding: event name skipped");
        check(std::string(OnboardingFlow::event_name(
                  OnboardingEventKind::kCompleted)) == "completed",
              "onboarding: event name completed");

        // Default panel geometry + validity.
        {
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            UiPanel def = default_onboarding_panel();
            check(valid_ui_panel(def),
                  "onboarding: default panel valid");
            check(def.id == 0, "onboarding: default panel id 0");
            check(near3(def.center, 1.5, 0.0, 1.6),
                  "onboarding: default centre 1.5 m out at 1.6 m");
            check(near(def.width_m, 0.9),
                  "onboarding: default width 0.9 m");
            check(near(def.height_m, 0.2),
                  "onboarding: default height 0.2 m (Welcome)");
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.is_valid(), "onboarding: default flow valid");
            check(!flow.visible(),
                  "onboarding: hidden before start");
            check(flow.step() == OnboardingStep::kWelcome,
                  "onboarding: starts at Welcome");
            check(flow.needs_onboarding(),
                  "onboarding: needed before any run");
            check(!flow.completed(),
                  "onboarding: not completed before any run");
            check(flow.grid_key() == "agni",
                  "onboarding: grid key kept");
            check(std::string(flow.terms_url()) == kSlTermsUrl,
                  "onboarding: agni terms url");
            check(flow.state_path() == state_file,
                  "onboarding: state path kept");
            check(flow.row_count() == 2,
                  "onboarding: Welcome is two rows");
            check(flow.row_label(0) == "Continue",
                  "onboarding: Welcome row 0 label");
            check(flow.row_label(1) == "Skip onboarding",
                  "onboarding: Welcome row 1 label");
            check(flow.row_label(2).empty(),
                  "onboarding: out-of-range label empty");
            check(near(flow.panel().height_m, 0.2),
                  "onboarding: Welcome height 0.2 m");
            check(!OnboardingFlow::default_onboarding_state_path()
                       .empty(),
                  "onboarding: default state path set");
            check(OnboardingFlow::default_onboarding_state_path()
                          .find("onboarding_state.txt") !=
                      std::string::npos,
                  "onboarding: default state file named");
        }
        // Null ToS / null settings / blank grid / invalid panel
        // refuse.
        {
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            OnboardingFlow null_tos(nullptr, &settings, "agni",
                                    state_file);
            check(!null_tos.is_valid(),
                  "onboarding: null tos invalid");
            check(!null_tos.start(), "onboarding: null tos start refused");
            check(!null_tos.handle_click(0.5, 0.9),
                  "onboarding: null tos refuses clicks");
            OnboardingFlow null_settings(&tos, nullptr, "agni",
                                         state_file);
            check(!null_settings.is_valid(),
                  "onboarding: null settings invalid");
            check(!null_settings.start(),
                  "onboarding: null settings start refused");
            OnboardingFlow blank_grid(&tos, &settings, "",
                                      state_file);
            check(!blank_grid.is_valid(),
                  "onboarding: blank grid invalid");
            check(!blank_grid.start(),
                  "onboarding: blank grid start refused");
            UiPanel bad = default_onboarding_panel(0);
            bad.width_m = 0.0;
            OnboardingFlow bad_panel(&tos, &settings, "agni", bad,
                                     state_file);
            check(!bad_panel.is_valid(),
                  "onboarding: bad panel invalid");
            check(!bad_panel.start(),
                  "onboarding: bad panel start refused");
        }
        // start(): shows the flow at Welcome.
        {
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.start(), "onboarding: start runs");
            check(flow.visible(), "onboarding: visible after start");
            check(flow.step() == OnboardingStep::kWelcome,
                  "onboarding: start lands on Welcome");
            check(flow.row_count() == 2,
                  "onboarding: Welcome rows after start");
        }
        // Welcome Continue walks to Terms while the grid's ToS
        // is not accepted; Back from Terms returns to Welcome.
        {
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.start(), "onboarding: start for welcome run");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Welcome Continue runs");
            check(flow.step() == OnboardingStep::kTerms,
                  "onboarding: Continue reaches Terms");
            check(flow.events().size() == 1 &&
                      flow.events()[0].kind ==
                          OnboardingEventKind::kStepChanged &&
                      flow.events()[0].name == "terms" &&
                      near(flow.events()[0].value, 1.0),
                  "onboarding: Continue emits step_changed to terms");
            check(flow.row_count() == 2,
                  "onboarding: Terms is two rows");
            check(flow.row_label(0) ==
                      "I accept the Terms of Service",
                  "onboarding: Terms accept label");
            check(flow.row_label(1) == "Back",
                  "onboarding: Terms back label");
            check(near(flow.panel().height_m, 0.2),
                  "onboarding: Terms height 0.2 m");
            check(flow.handle_click(0.5, 0.1),
                  "onboarding: Terms Back runs");
            check(flow.step() == OnboardingStep::kWelcome,
                  "onboarding: Terms Back returns to Welcome");
            check(flow.events().size() == 1 &&
                      flow.events()[0].name == "welcome",
                  "onboarding: Back emits step_changed to welcome");
        }
        // Welcome Skip closes without completing; the flow can
        // start again and still needs onboarding.
        {
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.start(), "onboarding: start for skip run");
            check(flow.handle_click(0.5, 0.1),
                  "onboarding: Skip runs");
            check(!flow.visible(),
                  "onboarding: Skip hides the flow");
            check(flow.events().size() == 1 &&
                      flow.events()[0].kind ==
                          OnboardingEventKind::kSkipped,
                  "onboarding: Skip emits kSkipped");
            check(flow.needs_onboarding(),
                  "onboarding: Skip does not complete");
            check(flow.start(), "onboarding: start again after Skip");
            check(flow.visible() &&
                      flow.step() == OnboardingStep::kWelcome,
                  "onboarding: restart lands on Welcome");
        }
        // Terms Accept records the acceptance in the ToS record
        // and walks on to Comfort; the Comfort rows toggle the
        // live settings and read them back in their labels.
        {
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.start(), "onboarding: start for accept run");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue to Terms");
            check(!tos.tos_accepted("agni"),
                  "onboarding: ToS not accepted before Accept");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Terms Accept runs");
            check(tos.tos_accepted("agni"),
                  "onboarding: Accept records the ToS");
            check(flow.step() == OnboardingStep::kComfort,
                  "onboarding: Accept reaches Comfort");
            check(flow.events().size() == 2 &&
                      flow.events()[0].kind ==
                          OnboardingEventKind::kTermsAccepted &&
                      flow.events()[0].name == "agni" &&
                      near(flow.events()[0].value, 1.0) &&
                      flow.events()[1].kind ==
                          OnboardingEventKind::kStepChanged &&
                      flow.events()[1].name == "comfort",
                  "onboarding: Accept emits terms_accepted then "
                  "step_changed");
            check(flow.row_count() == 5,
                  "onboarding: Comfort is five rows");
            check(near(flow.panel().height_m, 0.5),
                  "onboarding: Comfort height 0.5 m");
            check(flow.row_label(0) == "Turn mode: snap",
                  "onboarding: Comfort turn label reads live");
            check(flow.row_label(1) == "Locomotion: smooth",
                  "onboarding: Comfort locomotion label reads live");
            check(flow.row_label(2) == "Posture: standing",
                  "onboarding: Comfort posture label reads live");
            check(flow.row_label(3) == "Continue",
                  "onboarding: Comfort continue label");
            check(flow.row_label(4) == "Back",
                  "onboarding: Comfort back label");
            // Turn toggle: snap -> smooth, forwarded event.
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: turn toggle runs");
            check(settings.values().turn_mode == TurnMode::kSmooth,
                  "onboarding: turn toggle flips the live setting");
            check(flow.row_label(0) == "Turn mode: smooth",
                  "onboarding: turn label follows the toggle");
            check(flow.events().size() == 1 &&
                      flow.events()[0].kind ==
                          OnboardingEventKind::kSettingChanged &&
                      flow.events()[0].name == "turn_mode" &&
                      near(flow.events()[0].value, 1.0),
                  "onboarding: turn toggle forwards setting_changed");
            // Locomotion toggle: smooth -> teleport.
            check(flow.handle_click(0.5, 0.7),
                  "onboarding: locomotion toggle runs");
            check(settings.values().locomotion_mode ==
                      LocomotionMode::kTeleport,
                  "onboarding: locomotion toggle flips the setting");
            check(flow.row_label(1) == "Locomotion: teleport",
                  "onboarding: locomotion label follows the toggle");
            // Posture toggle: standing -> seated.
            check(flow.handle_click(0.5, 0.5),
                  "onboarding: posture toggle runs");
            check(settings.values().seated,
                  "onboarding: posture toggle flips the setting");
            check(flow.row_label(2) == "Posture: seated",
                  "onboarding: posture label follows the toggle");
            // Back from Comfort returns to Terms here (the ToS
            // was accepted through this flow, so Terms is the
            // previous step — the acceptance is already
            // recorded, but the step still exists in the path).
            check(flow.handle_click(0.5, 0.1),
                  "onboarding: Comfort Back runs");
            check(flow.step() == OnboardingStep::kTerms,
                  "onboarding: Comfort Back returns to Terms");
            // Accept again (already accepted — the record
            // stays) and Continue on to Done.
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Terms Accept again runs");
            check(flow.step() == OnboardingStep::kComfort,
                  "onboarding: second Accept returns to Comfort");
            check(flow.handle_click(0.5, 0.3),
                  "onboarding: Comfort Continue runs");
            check(flow.step() == OnboardingStep::kDone,
                  "onboarding: Comfort Continue reaches Done");
            check(flow.row_count() == 1,
                  "onboarding: Done is one row");
            check(flow.row_label(0) == "Finish",
                  "onboarding: Done label");
            check(near(flow.panel().height_m, 0.1),
                  "onboarding: Done height 0.1 m");
        }
        // Terms is skipped when the grid's ToS is already
        // accepted, and Back from Comfort then returns to
        // Welcome.
        {
            TosAcceptance tos(tos_file);
            tos.set_tos_accepted("agni", true);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.start(), "onboarding: start for skip-terms");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue with ToS accepted runs");
            check(flow.step() == OnboardingStep::kComfort,
                  "onboarding: accepted ToS skips the Terms step");
            check(flow.events().size() == 1 &&
                      flow.events()[0].name == "comfort",
                  "onboarding: skip emits step_changed to comfort");
            check(flow.handle_click(0.5, 0.1),
                  "onboarding: Comfort Back with ToS accepted runs");
            check(flow.step() == OnboardingStep::kWelcome,
                  "onboarding: Back skips Terms back to Welcome");
        }
        // Done Finish writes the completion record, hides the
        // flow, and a fresh instance reads it back: completed,
        // needs_onboarding false, start refused. (A fresh ToS
        // file: the earlier blocks already accepted agni in
        // the shared one.)
        {
            const std::string finish_tos =
                (onb_tmp / "finish_tos.txt").string();
            TosAcceptance tos(finish_tos);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", state_file);
            check(flow.start(), "onboarding: start for finish run");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue to Terms for finish");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Accept for finish");
            check(flow.handle_click(0.5, 0.3),
                  "onboarding: Continue to Done for finish");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Finish runs");
            check(flow.completed(),
                  "onboarding: Finish completes the flow");
            check(!flow.needs_onboarding(),
                  "onboarding: no longer needed after Finish");
            check(!flow.visible(),
                  "onboarding: Finish hides the flow");
            check(flow.events().size() == 1 &&
                      flow.events()[0].kind ==
                          OnboardingEventKind::kCompleted,
                  "onboarding: Finish emits kCompleted");
            std::ifstream done_in(state_file);
            std::string done_line;
            std::getline(done_in, done_line);
            check(done_line == "done=1",
                  "onboarding: completion file holds done=1");
            OnboardingFlow again(&tos, &settings, "agni", state_file);
            check(again.is_valid(),
                  "onboarding: fresh instance valid");
            check(again.completed(),
                  "onboarding: fresh instance reads completed");
            check(!again.needs_onboarding(),
                  "onboarding: fresh instance needs nothing");
            check(!again.start(),
                  "onboarding: start refused when complete");
        }
        // Malformed state lines are ignored; only an exact
        // "done=1" completes.
        {
            const std::string bad_file =
                (onb_tmp / "bad_state.txt").string();
            {
                std::ofstream out(bad_file, std::ios::trunc);
                out << "done\n";
                out << "done=0\n";
                out << "=1\n";
                out << "done =1\n";
            }
            TosAcceptance tos(tos_file);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", bad_file);
            check(flow.needs_onboarding(),
                  "onboarding: malformed state stays incomplete");
            {
                std::ofstream out(bad_file, std::ios::trunc);
                out << "junk=1\n";
                out << "done=1\n";
            }
            OnboardingFlow done_flow(&tos, &settings, "agni",
                                     bad_file);
            check(done_flow.completed(),
                  "onboarding: done=1 completes among junk lines");
        }
        // row_at on the five-row Comfort step, including the
        // exact decimal boundary the +1e-9 epsilon covers.
        // (Fresh files: the finish block completed the shared
        // state file and accepted agni in its ToS file.)
        {
            const std::string row_tos =
                (onb_tmp / "row_at_tos.txt").string();
            const std::string row_state =
                (onb_tmp / "row_at_state.txt").string();
            TosAcceptance tos(row_tos);
            tos.set_tos_accepted("agni", true);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", row_state);
            check(flow.start(), "onboarding: start for row_at run");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue to Comfort for row_at");
            check(flow.row_at(0.9) == 0, "onboarding: row_at top");
            check(flow.row_at(1.0) == 0, "onboarding: row_at top edge");
            check(flow.row_at(0.8) == 1,
                  "onboarding: row_at 4/5 boundary belongs below");
            check(flow.row_at(0.7) == 1, "onboarding: row_at second");
            check(flow.row_at(0.6) == 2,
                  "onboarding: row_at 3/5 boundary belongs below");
            check(flow.row_at(0.5) == 2, "onboarding: row_at middle");
            check(flow.row_at(0.4) == 3,
                  "onboarding: row_at 2/5 boundary belongs below");
            check(flow.row_at(0.3) == 3, "onboarding: row_at fourth");
            check(flow.row_at(0.2) == 4,
                  "onboarding: row_at 1/5 boundary belongs below");
            check(flow.row_at(0.1) == 4, "onboarding: row_at bottom");
            check(flow.row_at(0.0) == 4,
                  "onboarding: row_at bottom edge");
            check(flow.row_at(-0.1) == -1, "onboarding: row_at below");
            check(flow.row_at(1.1) == -1, "onboarding: row_at above");
            check(flow.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "onboarding: row_at NaN");
        }
        // Refusals: a hidden flow, non-finite coordinates, v
        // outside [0, 1] — the settings and the ToS record are
        // left alone. (Fresh files: the shared ones already
        // carry an acceptance and a completion.)
        {
            const std::string ref_tos =
                (onb_tmp / "refusals_tos.txt").string();
            const std::string ref_state =
                (onb_tmp / "refusals_state.txt").string();
            TosAcceptance tos(ref_tos);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", ref_state);
            check(!flow.handle_click(0.5, 0.9),
                  "onboarding: hidden flow refuses clicks");
            check(flow.start(), "onboarding: start for refusals");
            check(!flow.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.9),
                  "onboarding: NaN u refused");
            check(!flow.handle_click(
                      0.5, std::numeric_limits<double>::quiet_NaN()),
                  "onboarding: NaN v refused");
            check(!flow.handle_click(0.5, -0.1),
                  "onboarding: v below the panel refused");
            check(!flow.handle_click(0.5, 1.1),
                  "onboarding: v above the panel refused");
            check(settings.values().turn_mode == TurnMode::kSnap,
                  "onboarding: refused clicks leave settings alone");
            check(!tos.tos_accepted("agni"),
                  "onboarding: refused clicks leave the ToS alone");
            check(flow.events().empty(),
                  "onboarding: refused clicks emit no events");
        }
        // The UiPointer wiring: only a click on this panel's id
        // applies, and only while it is visible. (Fresh files:
        // the shared state file is completed by now.)
        {
            const std::string ui_tos =
                (onb_tmp / "uievent_tos.txt").string();
            const std::string ui_state =
                (onb_tmp / "uievent_state.txt").string();
            TosAcceptance tos(ui_tos);
            ComfortSettings settings;
            UiPanel panel_geom = default_onboarding_panel(11);
            OnboardingFlow flow(&tos, &settings, "agni", panel_geom,
                                ui_state);
            check(flow.start(), "onboarding: start for ui-event run");
            UiEvent other_panel{UiEventKind::kClick, 99, 0.5, 0.9};
            check(!flow.handle_ui_event(other_panel),
                  "onboarding: click on another panel ignored");
            UiEvent hover{UiEventKind::kHoverEnter, 11, 0.5, 0.9};
            check(!flow.handle_ui_event(hover),
                  "onboarding: hover is not a click");
            UiEvent click{UiEventKind::kClick, 11, 0.5, 0.9};
            check(flow.handle_ui_event(click),
                  "onboarding: ui click on Continue runs");
            check(flow.step() == OnboardingStep::kTerms,
                  "onboarding: ui click reaches Terms");
            flow.set_visible(false);
            check(!flow.handle_ui_event(click),
                  "onboarding: ui click on a hidden flow ignored");
        }
        // refresh(): the ToS accepted elsewhere while the flow
        // sat on Terms advances it to Comfort, and the height
        // follows the step. (Fresh files: the shared ones are
        // spent.)
        {
            const std::string ref_tos =
                (onb_tmp / "refresh_tos.txt").string();
            const std::string ref_state =
                (onb_tmp / "refresh_state.txt").string();
            TosAcceptance tos(ref_tos);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", ref_state);
            check(flow.start(), "onboarding: start for refresh run");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue to Terms for refresh");
            check(near(flow.panel().height_m, 0.2),
                  "onboarding: Terms height before refresh");
            tos.set_tos_accepted("agni", true);
            flow.refresh();
            check(flow.step() == OnboardingStep::kComfort,
                  "onboarding: refresh advances off accepted Terms");
            check(near(flow.panel().height_m, 0.5),
                  "onboarding: refresh grows the height to Comfort");
            check(flow.row_count() == 5,
                  "onboarding: refresh row count follows the step");
        }
        // set_grid_key: blank refused, a new grid restarts at
        // Welcome and the Terms step reappears for it; the
        // completion record is per-app, not per-grid.
        // (Fresh files: the shared ones are spent.)
        {
            const std::string grid_tos =
                (onb_tmp / "grid_tos.txt").string();
            const std::string grid_state =
                (onb_tmp / "grid_state.txt").string();
            TosAcceptance tos(grid_tos);
            tos.set_tos_accepted("agni", true);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni", grid_state);
            check(flow.start(), "onboarding: start for grid run");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue to Comfort for grid");
            check(!flow.set_grid_key(""),
                  "onboarding: blank grid refused");
            check(flow.grid_key() == "agni",
                  "onboarding: refused grid change leaves the grid");
            check(flow.set_grid_key("aditi"),
                  "onboarding: grid change runs");
            check(flow.step() == OnboardingStep::kWelcome,
                  "onboarding: grid change restarts at Welcome");
            check(flow.row_count() == 2,
                  "onboarding: Welcome rows after grid change");
            check(std::string(flow.terms_url()) == kSlTermsUrl,
                  "onboarding: aditi terms url");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: Continue on the new grid runs");
            check(flow.step() == OnboardingStep::kTerms,
                  "onboarding: Terms reappears for the new grid");
            check(flow.set_grid_key("osgrid"),
                  "onboarding: second grid change runs");
            check(std::string(flow.terms_url()).empty(),
                  "onboarding: osgrid has no terms url");
        }
        // In-memory mode: finishing works, nothing is written,
        // and a fresh instance starts incomplete again.
        // (Fresh ToS file: the shared one already accepted agni.)
        {
            const std::string mem_tos =
                (onb_tmp / "mem_tos.txt").string();
            TosAcceptance tos(mem_tos);
            ComfortSettings settings;
            OnboardingFlow flow(&tos, &settings, "agni");
            check(flow.start(), "onboarding: in-memory start runs");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: in-memory Continue to Terms");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: in-memory Accept runs");
            check(flow.handle_click(0.5, 0.3),
                  "onboarding: in-memory Continue to Done");
            check(flow.handle_click(0.5, 0.9),
                  "onboarding: in-memory Finish runs");
            check(flow.completed() && !flow.needs_onboarding(),
                  "onboarding: in-memory flow completes");
            OnboardingFlow fresh(&tos, &settings, "agni");
            check(fresh.needs_onboarding(),
                  "onboarding: in-memory completion does not persist");
        }
        std::filesystem::remove_all(onb_tmp);
    }

    // --- M8.1 toast / notification queue ------------------------------
    {
        // Kind names.
        check(std::string(toast_kind_name(ToastKind::kInfo)) == "info",
              "toast: kind name info");
        check(std::string(toast_kind_name(ToastKind::kSuccess)) ==
                  "success",
              "toast: kind name success");
        check(std::string(toast_kind_name(ToastKind::kWarning)) ==
                  "warning",
              "toast: kind name warning");
        check(std::string(toast_kind_name(ToastKind::kError)) ==
                  "error",
              "toast: kind name error");
        check(std::string(toast_kind_name(
                  static_cast<ToastKind>(99))) == "unknown",
              "toast: kind name unknown");

        // A fresh queue is empty.
        {
            ToastQueue queue;
            check(queue.count() == 0, "toast: fresh queue empty");
            check(queue.visible().empty(),
                  "toast: fresh visible empty");
        }
        // Post basics: kind, text, posted time, default lifetime.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kSuccess, "Logged in", 10.0),
                  "toast: post runs");
            check(queue.count() == 1, "toast: one post counts one");
            const std::vector<Toast> seen = queue.visible();
            check(seen.size() == 1, "toast: visible holds the post");
            check(seen[0].kind == ToastKind::kSuccess,
                  "toast: kind kept");
            check(seen[0].text == "Logged in", "toast: text kept");
            check(near(seen[0].posted_at_s, 10.0),
                  "toast: posted time kept");
            check(near(seen[0].lifetime_s, kDefaultToastLifetimeS),
                  "toast: default lifetime 5 s");
            check(near(kDefaultToastLifetimeS, 5.0),
                  "toast: default lifetime is 5 s");
        }
        // A custom lifetime is kept.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kWarning, "Low battery", 0.0,
                             2.5),
                  "toast: custom lifetime post runs");
            check(near(queue.visible()[0].lifetime_s, 2.5),
                  "toast: custom lifetime kept");
        }
        // Oldest-first order.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "A", 0.0),
                  "toast: order post A runs");
            check(queue.post(ToastKind::kInfo, "B", 1.0),
                  "toast: order post B runs");
            check(queue.post(ToastKind::kInfo, "C", 2.0),
                  "toast: order post C runs");
            const std::vector<Toast> seen = queue.visible();
            check(seen.size() == 3, "toast: order holds three");
            check(seen[0].text == "A" && seen[1].text == "B" &&
                      seen[2].text == "C",
                  "toast: oldest first");
            check(near(seen[0].posted_at_s, 0.0) &&
                      near(seen[1].posted_at_s, 1.0) &&
                      near(seen[2].posted_at_s, 2.0),
                  "toast: order keeps posted times");
        }
        // The cap drops the oldest.
        {
            ToastQueue queue;
            for (int i = 1; i <= 5; ++i) {
                check(queue.post(ToastKind::kInfo,
                                 "T" + std::to_string(i),
                                 static_cast<double>(i)),
                      "toast: cap post runs");
            }
            check(queue.count() == 4, "toast: cap holds four");
            const std::vector<Toast> seen = queue.visible();
            check(seen.size() == 4, "toast: cap visible four");
            check(seen[0].text == "T2" && seen[3].text == "T5",
                  "toast: cap drops the oldest");
        }
        // A repeated kind + text refreshes instead of stacking.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Hi", 0.0),
                  "toast: refresh first post runs");
            check(queue.post(ToastKind::kInfo, "Hi", 1.0, 9.0),
                  "toast: refresh re-post runs");
            check(queue.count() == 1,
                  "toast: refresh does not duplicate");
            check(near(queue.visible()[0].posted_at_s, 1.0),
                  "toast: refresh moves the posted time");
            check(near(queue.visible()[0].lifetime_s, 9.0),
                  "toast: refresh moves the lifetime");
        }
        // Same text, different kind is a separate toast; same
        // kind, different text is a separate toast.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Same", 0.0),
                  "toast: kind-split first post runs");
            check(queue.post(ToastKind::kWarning, "Same", 0.0),
                  "toast: kind-split second post runs");
            check(queue.count() == 2,
                  "toast: different kind is separate");
            check(queue.post(ToastKind::kInfo, "Other", 0.0),
                  "toast: text-split post runs");
            check(queue.count() == 3,
                  "toast: different text is separate");
        }
        // A refresh after expiry is a fresh post.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "X", 0.0),
                  "toast: expiry-refresh first post runs");
            check(queue.tick(5.0), "toast: expiry-refresh tick runs");
            check(queue.count() == 0,
                  "toast: expiry-refresh first post expired");
            check(queue.post(ToastKind::kInfo, "X", 5.0),
                  "toast: expiry-refresh re-post runs");
            check(queue.count() == 1,
                  "toast: expiry-refresh is a fresh post");
            check(near(queue.visible()[0].posted_at_s, 5.0),
                  "toast: expiry-refresh new posted time");
        }
        // The expiry boundary is exclusive: live 1 ms before
        // the lifetime, gone at exactly the lifetime.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Edge", 0.0),
                  "toast: boundary post runs");
            check(queue.tick(4.999), "toast: boundary tick runs");
            check(queue.count() == 1,
                  "toast: live just before the lifetime");
            check(queue.tick(5.0), "toast: boundary expiry tick runs");
            check(queue.count() == 0,
                  "toast: gone at exactly the lifetime");
        }
        // Mixed lifetimes prune independently.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Short", 0.0, 2.0),
                  "toast: mixed short post runs");
            check(queue.post(ToastKind::kInfo, "Long", 0.0, 10.0),
                  "toast: mixed long post runs");
            check(queue.tick(2.0), "toast: mixed tick runs");
            check(queue.count() == 1,
                  "toast: mixed short expired, long live");
            check(queue.visible()[0].text == "Long",
                  "toast: mixed survivor is the long one");
            check(queue.tick(10.0), "toast: mixed expiry tick runs");
            check(queue.count() == 0,
                  "toast: mixed both gone at the long lifetime");
        }
        // Backwards clock refused on tick and on post.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Clock", 10.0),
                  "toast: clock post runs");
            check(!queue.tick(9.0), "toast: backwards tick refused");
            check(queue.count() == 1,
                  "toast: backwards tick leaves the queue alone");
            check(!queue.post(ToastKind::kInfo, "Late", 9.0),
                  "toast: backwards post refused");
            check(queue.count() == 1,
                  "toast: backwards post leaves the queue alone");
            check(!queue.last_error().empty(),
                  "toast: backwards clock sets an error");
            // The same clock value is fine.
            check(queue.post(ToastKind::kInfo, "Same clock", 10.0),
                  "toast: equal clock post runs");
            check(queue.count() == 2,
                  "toast: equal clock post counts");
        }
        // Invalid posts are refused and leave the queue alone.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Kept", 0.0),
                  "toast: invalid-setup post runs");
            check(!queue.post(ToastKind::kInfo, "", 1.0),
                  "toast: empty text refused");
            check(!queue.post(ToastKind::kInfo, "NaN now", std::numeric_limits<double>::quiet_NaN()),
                  "toast: NaN now refused");
            check(!queue.post(ToastKind::kInfo, "Inf now", std::numeric_limits<double>::infinity()),
                  "toast: +inf now refused");
            check(!queue.post(ToastKind::kInfo, "Zero life", 1.0,
                              0.0),
                  "toast: zero lifetime refused");
            check(!queue.post(ToastKind::kInfo, "Negative life", 1.0,
                              -1.0),
                  "toast: negative lifetime refused");
            check(!queue.post(ToastKind::kInfo, "NaN life", 1.0, std::numeric_limits<double>::quiet_NaN()),
                  "toast: NaN lifetime refused");
            check(!queue.post(ToastKind::kInfo, "Inf life", 1.0, std::numeric_limits<double>::infinity()),
                  "toast: +inf lifetime refused");
            check(queue.count() == 1,
                  "toast: invalid posts leave the queue alone");
            check(!queue.last_error().empty(),
                  "toast: invalid post sets an error");
            check(!queue.tick(std::numeric_limits<double>::quiet_NaN()),
                  "toast: NaN tick refused");
            check(!queue.tick(std::numeric_limits<double>::infinity()),
                  "toast: +inf tick refused");
            check(queue.count() == 1,
                  "toast: invalid ticks leave the queue alone");
        }
        // dismiss_all clears; dismissing an empty queue is fine.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "One", 0.0),
                  "toast: dismiss setup post one runs");
            check(queue.post(ToastKind::kInfo, "Two", 0.0),
                  "toast: dismiss setup post two runs");
            queue.dismiss_all();
            check(queue.count() == 0, "toast: dismiss_all clears");
            check(queue.visible().empty(),
                  "toast: dismiss_all visible empty");
            queue.dismiss_all();
            check(queue.count() == 0,
                  "toast: dismiss_all on empty is fine");
        }
        // A refresh keeps its slot in oldest-first order.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "A", 0.0),
                  "toast: slot post A runs");
            check(queue.post(ToastKind::kInfo, "B", 1.0),
                  "toast: slot post B runs");
            check(queue.post(ToastKind::kInfo, "A", 2.0),
                  "toast: slot refresh runs");
            const std::vector<Toast> seen = queue.visible();
            check(seen.size() == 2, "toast: slot holds two");
            check(seen[0].text == "A" && seen[1].text == "B",
                  "toast: refresh keeps its slot");
            check(near(seen[0].posted_at_s, 2.0),
                  "toast: refreshed slot has the new time");
        }
        // A refresh at the cap drops nothing.
        {
            ToastQueue queue;
            for (int i = 1; i <= 4; ++i) {
                check(queue.post(ToastKind::kInfo,
                                 "C" + std::to_string(i),
                                 static_cast<double>(i)),
                      "toast: cap-refresh setup runs");
            }
            check(queue.post(ToastKind::kInfo, "C2", 5.0),
                  "toast: cap-refresh re-post runs");
            check(queue.count() == 4,
                  "toast: refresh at the cap drops nothing");
            check(queue.visible()[0].text == "C1",
                  "toast: cap-refresh oldest survives");
        }
        // Expired toasts do not count against the cap.
        {
            ToastQueue queue;
            check(queue.post(ToastKind::kInfo, "Old", 0.0, 1.0),
                  "toast: cap-count old post runs");
            check(queue.post(ToastKind::kInfo, "B", 0.0),
                  "toast: cap-count post B runs");
            check(queue.post(ToastKind::kInfo, "C", 0.0),
                  "toast: cap-count post C runs");
            check(queue.post(ToastKind::kInfo, "D", 0.0),
                  "toast: cap-count post D runs");
            check(queue.tick(1.0), "toast: cap-count tick runs");
            check(queue.count() == 3,
                  "toast: cap-count expired toast pruned");
            check(queue.post(ToastKind::kInfo, "E", 1.0),
                  "toast: cap-count post E runs");
            check(queue.count() == 4,
                  "toast: cap-count new post fits");
            check(queue.visible()[0].text == "B",
                  "toast: cap-count no live toast dropped");
        }
    }

    // --- M8.2 nearby radar ----------------------------------------------
    {
        const double kPi = 3.141592653589793;
        const double kHalfPi = 1.5707963267948966;
        const double kHead[3] = {0.0, 0.0, 1.6};
        const double kIdent[4] = {0.0, 0.0, 0.0, 1.0};  // looks along +X
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        auto make_landmark = [](const char* id, const char* name,
                                const char* region, double x, double y,
                                double z) {
            Landmark lm;
            lm.id = id;
            lm.name = name;
            lm.region = region;
            lm.position[0] = x;
            lm.position[1] = y;
            lm.position[2] = z;
            return lm;
        };

        // Kind names.
        check(std::string(radar_contact_kind_name(
                  RadarContactKind::kAvatar)) == "avatar",
              "radar: kind name avatar");
        check(std::string(radar_contact_kind_name(
                  RadarContactKind::kLandmark)) == "landmark",
              "radar: kind name landmark");
        check(std::string(radar_contact_kind_name(
                  static_cast<RadarContactKind>(99))) == "unknown",
              "radar: kind name unknown");

        // Config validation.
        check(valid_radar_config(RadarConfig()),
              "radar: default config valid");
        check(near(RadarConfig().max_range_m, 64.0),
              "radar: default range 64 m");
        check(RadarConfig().max_contacts == 32,
              "radar: default cap 32 contacts");
        RadarConfig bad_cfg;
        bad_cfg.max_range_m = 0.0;
        check(!valid_radar_config(bad_cfg), "radar: range 0 refused");
        bad_cfg = RadarConfig();
        bad_cfg.max_range_m = 1001.0;
        check(!valid_radar_config(bad_cfg), "radar: range 1001 refused");
        bad_cfg = RadarConfig();
        bad_cfg.max_range_m = 1000.0;
        check(valid_radar_config(bad_cfg), "radar: range 1000 allowed");
        bad_cfg = RadarConfig();
        bad_cfg.max_contacts = 0;
        check(!valid_radar_config(bad_cfg), "radar: cap 0 refused");
        bad_cfg = RadarConfig();
        bad_cfg.max_contacts = 513;
        check(!valid_radar_config(bad_cfg), "radar: cap 513 refused");
        bad_cfg = RadarConfig();
        bad_cfg.max_contacts = 512;
        check(valid_radar_config(bad_cfg), "radar: cap 512 allowed");

        // Invalid radars refuse every refresh.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar no_roster(nullptr, &store);
            check(!no_roster.is_valid(), "radar: null roster invalid");
            check(!no_roster.refresh(kHead, kIdent),
                  "radar: null roster refresh refused");
            check(no_roster.count() == 0, "radar: null roster empty");
            NearbyRadar no_store(&roster, nullptr);
            check(!no_store.is_valid(), "radar: null store invalid");
            check(!no_store.refresh(kHead, kIdent),
                  "radar: null store refresh refused");
            RadarConfig zero_range;
            zero_range.max_range_m = 0.0;
            NearbyRadar bad_range(&roster, &store, zero_range);
            check(!bad_range.is_valid(), "radar: bad config invalid");
            check(!bad_range.refresh(kHead, kIdent),
                  "radar: bad config refresh refused");
            NearbyRadar good(&roster, &store);
            check(good.is_valid(), "radar: live roster+store valid");
            check(good.count() == 0, "radar: fresh radar empty");
            check(good.contacts().empty(), "radar: fresh contacts empty");
            check(good.refresh(kHead, kIdent),
                  "radar: empty sources refresh runs");
            check(good.count() == 0, "radar: empty sources stay empty");
        }
        // One avatar straight ahead: bearing 0, distance kept.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("a1", "Ada", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: ahead add runs");
            check(radar.refresh(kHead, kIdent), "radar: ahead refresh runs");
            check(radar.count() == 1, "radar: ahead counts one");
            const RadarContact& c = radar.contacts()[0];
            check(c.kind == RadarContactKind::kAvatar,
                  "radar: ahead kind avatar");
            check(c.id == "a1", "radar: ahead id kept");
            check(c.name == "Ada", "radar: ahead name kept");
            check(near(c.bearing_rad, 0.0), "radar: ahead bearing 0");
            check(near(c.distance_m, 10.0), "radar: ahead distance 10");
            check(!c.speaking, "radar: silent avatar not speaking");
            check(!c.muted, "radar: unmuted avatar not muted");
        }
        // The four cardinal bearings from the identity head pose.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("r", "Right", 0.0, 10.0, 0.0, 0.0), 0.0),
                  "radar: right add runs");
            check(radar.refresh(kHead, kIdent), "radar: right refresh runs");
            check(near(radar.contacts()[0].bearing_rad, kHalfPi),
                  "radar: +Y is +pi/2 (right)");
            check(roster.update_presence(
                      make_presence("l", "Left", 0.0, -10.0, 0.0, 0.0), 0.0),
                  "radar: left add runs");
            check(radar.refresh(kHead, kIdent), "radar: left refresh runs");
            // Two contacts at the same distance: id order ("l" first).
            check(radar.contacts()[0].id == "l",
                  "radar: tie orders by id");
            check(near(radar.contacts()[0].bearing_rad, -kHalfPi),
                  "radar: -Y is -pi/2 (left)");
            check(near(radar.contacts()[1].bearing_rad, kHalfPi),
                  "radar: tie keeps right at +pi/2");
            check(roster.update_presence(
                      make_presence("b", "Back", -10.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: behind add runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: behind refresh runs");
            check(radar.count() == 3, "radar: three cardinals count");
            // "b" sorts first by id among the three tied contacts.
            check(radar.contacts()[0].id == "b",
                  "radar: behind sorts first by id");
            check(near(radar.contacts()[0].bearing_rad, kPi),
                  "radar: -X is +pi (behind)");
        }
        // Bearings follow the head yaw: at yaw +90 the wearer
        // faces +Y, so +Y is ahead and +X is to the left.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            const double kYaw90[4] = {0.0, 0.0, 0.7071067811865476,
                                      0.7071067811865476};
            check(roster.update_presence(
                      make_presence("n", "North", 0.0, 10.0, 0.0, 0.0), 0.0),
                  "radar: yaw90 add runs");
            check(radar.refresh(kHead, kYaw90), "radar: yaw90 refresh runs");
            check(near(radar.contacts()[0].bearing_rad, 0.0),
                  "radar: yaw90 +Y is ahead");
            check(roster.update_presence(
                      make_presence("e", "East", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: yaw90 east add runs");
            check(radar.refresh(kHead, kYaw90),
                  "radar: yaw90 east refresh runs");
            check(radar.contacts()[0].id == "e",
                  "radar: yaw90 east sorts first by id");
            check(near(radar.contacts()[0].bearing_rad, -kHalfPi),
                  "radar: yaw90 +X is -pi/2 (left)");
            check(near(radar.contacts()[1].bearing_rad, 0.0),
                  "radar: yaw90 +Y still ahead");
        }
        // Distance is ground-plane only: height does not count.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("h", "High", 10.0, 0.0, 100.0, 0.0),
                      0.0),
                  "radar: high add runs");
            check(radar.refresh(kHead, kIdent), "radar: high refresh runs");
            check(near(radar.contacts()[0].distance_m, 10.0),
                  "radar: height ignored in distance");
            check(near(radar.contacts()[0].bearing_rad, 0.0),
                  "radar: height ignored in bearing");
            check(roster.update_presence(
                      make_presence("o", "Overhead", 0.0, 0.0, 50.0, 0.0),
                      0.0),
                  "radar: overhead add runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: overhead refresh runs");
            check(radar.contacts()[0].id == "o",
                  "radar: overhead is nearest at distance 0");
            check(near(radar.contacts()[0].distance_m, 0.0),
                  "radar: overhead distance 0");
            check(near(radar.contacts()[0].bearing_rad, 0.0),
                  "radar: overhead bearing 0");
        }
        // Distance clamps at the range; ordering still uses the
        // true distance, so a 100 m contact sorts after a 70 m
        // one even though both read 64 m.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("far", "Far", 100.0, 0.0, 0.0, 0.0),
                      0.0),
                  "radar: clamp far add runs");
            check(roster.update_presence(
                      make_presence("mid", "Mid", 70.0, 0.0, 0.0, 0.0),
                      0.0),
                  "radar: clamp mid add runs");
            check(radar.refresh(kHead, kIdent), "radar: clamp refresh runs");
            check(radar.count() == 2, "radar: clamp counts two");
            check(radar.contacts()[0].id == "mid",
                  "radar: clamp orders by true distance");
            check(near(radar.contacts()[0].distance_m, 64.0),
                  "radar: 70 m clamps to 64");
            check(near(radar.contacts()[1].distance_m, 64.0),
                  "radar: 100 m clamps to 64");
            RadarConfig wide;
            wide.max_range_m = 200.0;
            NearbyRadar wide_radar(&roster, &store, wide);
            check(wide_radar.refresh(kHead, kIdent),
                  "radar: wide refresh runs");
            check(near(wide_radar.contacts()[0].distance_m, 70.0),
                  "radar: wide range keeps 70");
            check(near(wide_radar.contacts()[1].distance_m, 100.0),
                  "radar: wide range keeps 100");
        }
        // Nearest-first ordering across avatars and landmarks,
        // with landmarks carrying no speaking / mute state.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("a30", "Thirty", 30.0, 0.0, 0.0, 0.0),
                      0.0),
                  "radar: mixed avatar add runs");
            check(store.add_landmark(make_landmark(
                      "lm5", "Home Base", "Home", 5.0, 0.0, 0.0)),
                  "radar: mixed landmark add runs");
            check(store.add_landmark(make_landmark(
                      "lm20", "Club", "Downtown", 0.0, 20.0, 0.0)),
                  "radar: mixed landmark 2 add runs");
            check(roster.update_presence(
                      make_presence("a10", "Ten", 0.0, 10.0, 0.0, 0.0),
                      0.0),
                  "radar: mixed avatar 2 add runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: mixed refresh runs");
            check(radar.count() == 4, "radar: mixed counts four");
            check(radar.contacts()[0].id == "lm5",
                  "radar: mixed nearest is the 5 m landmark");
            check(radar.contacts()[0].kind == RadarContactKind::kLandmark,
                  "radar: mixed nearest kind landmark");
            check(radar.contacts()[0].name == "Home Base",
                  "radar: mixed landmark name kept");
            check(!radar.contacts()[0].speaking,
                  "radar: landmark never speaking");
            check(!radar.contacts()[0].muted,
                  "radar: landmark never muted");
            check(near(radar.contacts()[0].bearing_rad, 0.0),
                  "radar: mixed landmark bearing 0");
            check(radar.contacts()[1].id == "a10",
                  "radar: mixed second is the 10 m avatar");
            check(radar.contacts()[2].id == "lm20",
                  "radar: mixed third is the 20 m landmark");
            check(near(radar.contacts()[2].bearing_rad, kHalfPi),
                  "radar: mixed landmark +Y bearing +pi/2");
            check(radar.contacts()[3].id == "a30",
                  "radar: mixed last is the 30 m avatar");
        }
        // Speaking and mute state ride through from the roster.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("talk", "Talker", 5.0, 0.0, 0.0, 0.9),
                      0.0),
                  "radar: speaking add runs");
            check(roster.update_presence(
                      make_presence("quiet", "Quiet", 6.0, 0.0, 0.0, 0.0),
                      0.0),
                  "radar: quiet add runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: speaking refresh runs");
            check(radar.contacts()[0].speaking,
                  "radar: loud avatar speaking");
            check(!radar.contacts()[1].speaking,
                  "radar: silent avatar not speaking");
            check(roster.mute("talk"), "radar: mute runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: muted refresh runs");
            check(radar.contacts()[0].muted,
                  "radar: muted avatar flagged muted");
            check(!radar.contacts()[0].speaking,
                  "radar: muted avatar forced silent");
        }
        // The contact cap keeps the nearest; refresh rebuilds
        // from the live roster and store, so moves and removals
        // show up on the next refresh.
        {
            SocialRoster roster;
            LandmarkStore store;
            RadarConfig capped;
            capped.max_contacts = 2;
            NearbyRadar radar(&roster, &store, capped);
            check(roster.update_presence(
                      make_presence("a1", "One", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: cap add 1 runs");
            check(roster.update_presence(
                      make_presence("a2", "Two", 2.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: cap add 2 runs");
            check(roster.update_presence(
                      make_presence("a3", "Three", 3.0, 0.0, 0.0, 0.0),
                      0.0),
                  "radar: cap add 3 runs");
            check(radar.refresh(kHead, kIdent), "radar: cap refresh runs");
            check(radar.count() == 2, "radar: cap holds two");
            check(radar.contacts()[0].id == "a1",
                  "radar: cap keeps nearest");
            check(radar.contacts()[1].id == "a2",
                  "radar: cap keeps second nearest");
            check(roster.update_presence(
                      make_presence("a3", "Three", 0.5, 0.0, 0.0, 0.0),
                      1.0),
                  "radar: cap move runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: cap move refresh runs");
            check(radar.contacts()[0].id == "a3",
                  "radar: moved avatar becomes nearest");
            check(near(radar.contacts()[0].distance_m, 0.5),
                  "radar: moved avatar distance updated");
            check(roster.remove_presence("a3"), "radar: cap remove runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: cap remove refresh runs");
            check(radar.count() == 2, "radar: cap refills after remove");
            check(radar.contacts()[0].id == "a1",
                  "radar: a1 nearest after remove");
            check(radar.contacts()[1].id == "a2",
                  "radar: a2 second after remove");
        }
        // Refusals leave the contact list alone.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("a1", "Ada", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: refusal add runs");
            check(radar.refresh(kHead, kIdent),
                  "radar: refusal first refresh runs");
            check(radar.count() == 1, "radar: refusal list has one");
            double bad_head[3] = {0.0, 0.0, std::nan("")};
            check(!radar.refresh(bad_head, kIdent),
                  "radar: NaN head position refused");
            check(radar.count() == 1, "radar: NaN head leaves list alone");
            check(radar.contacts()[0].id == "a1",
                  "radar: NaN head keeps the contact");
            double bad_quat[4] = {0.0, 0.0, 0.0, std::nan("")};
            check(!radar.refresh(kHead, bad_quat),
                  "radar: NaN head orientation refused");
            check(radar.count() == 1,
                  "radar: NaN orientation leaves list alone");
            check(!radar.refresh(nullptr, kIdent),
                  "radar: null head position refused");
            check(!radar.refresh(kHead, nullptr),
                  "radar: null head orientation refused");
            check(radar.count() == 1,
                  "radar: null head args leave list alone");
        }
        // Looking straight down or up has no ground-plane
        // facing, so there is no bearing to measure.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("a1", "Ada", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: pitch add runs");
            // +90 deg about +Y: forward (1,0,0) -> (0,0,-1).
            const double kDown[4] = {0.0, 0.7071067811865476, 0.0,
                                     0.7071067811865476};
            check(!radar.refresh(kHead, kDown),
                  "radar: looking straight down refused");
            check(radar.count() == 0,
                  "radar: down refusal leaves list empty");
            // -90 deg about +Y: forward (1,0,0) -> (0,0,+1).
            const double kUp[4] = {0.0, -0.7071067811865476, 0.0,
                                   0.7071067811865476};
            check(!radar.refresh(kHead, kUp),
                  "radar: looking straight up refused");
            check(radar.count() == 0,
                  "radar: up refusal leaves list empty");
            check(radar.refresh(kHead, kIdent),
                  "radar: level refresh runs after pitch refusals");
            check(radar.count() == 1,
                  "radar: level refresh rebuilds after pitch refusals");
        }
        // A zero-norm quaternion reads as the identity (the
        // xr_math seam rule), so the radar still works.
        {
            SocialRoster roster;
            LandmarkStore store;
            NearbyRadar radar(&roster, &store);
            check(roster.update_presence(
                      make_presence("a1", "Ada", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "radar: zero-quat add runs");
            const double kZero[4] = {0.0, 0.0, 0.0, 0.0};
            check(radar.refresh(kHead, kZero),
                  "radar: zero quaternion refresh runs");
            check(near(radar.contacts()[0].bearing_rad, 0.0),
                  "radar: zero quaternion faces +X");
        }
    }

    // --- M8.3 nearby / friends panel -------------------------------------
    {
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        // v for the middle of `row` on a panel with `count` rows.
        auto v_for_row = [](int row, int count) {
            return 1.0 - (static_cast<double>(row) + 0.5) /
                             static_cast<double>(count);
        };

        // Kind / event names.
        check(std::string(FriendsPanel::row_kind_name(
                  FriendsPanelRowKind::kAvatar)) == "avatar",
              "friends: row kind name avatar");
        check(std::string(FriendsPanel::row_kind_name(
                  FriendsPanelRowKind::kClose)) == "close",
              "friends: row kind name close");
        check(std::string(FriendsPanel::row_kind_name(
                  FriendsPanelRowKind::kInvalid)) == "invalid",
              "friends: row kind name invalid");
        check(std::string(FriendsPanel::row_kind_name(
                  static_cast<FriendsPanelRowKind>(99))) == "unknown",
              "friends: row kind name unknown");
        check(std::string(FriendsPanel::event_name(
                  FriendsPanelEventKind::kFaced)) == "faced",
              "friends: event name faced");
        check(std::string(FriendsPanel::event_name(
                  FriendsPanelEventKind::kClosed)) == "closed",
              "friends: event name closed");
        check(std::string(FriendsPanel::event_name(
                  static_cast<FriendsPanelEventKind>(99))) == "unknown",
              "friends: event name unknown");

        // Config validation.
        check(valid_friends_panel_config(FriendsPanelConfig()),
              "friends: default config valid");
        check(FriendsPanelConfig().max_rows == 32,
              "friends: default cap 32 rows");
        FriendsPanelConfig bad_cfg;
        bad_cfg.max_rows = 0;
        check(!valid_friends_panel_config(bad_cfg),
              "friends: max_rows 0 refused");
        bad_cfg = FriendsPanelConfig();
        bad_cfg.max_rows = 513;
        check(!valid_friends_panel_config(bad_cfg),
              "friends: max_rows 513 refused");

        // Invalid construction refuses every click.
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel null_roster(nullptr, &rig);
            check(!null_roster.is_valid(), "friends: null roster invalid");
            check(null_roster.row_count() == 0,
                  "friends: null roster row count 0");
            check(!null_roster.handle_click(0.5, 0.5),
                  "friends: null roster click refused");
            FriendsPanel null_rig(&roster, nullptr);
            check(!null_rig.is_valid(), "friends: null rig invalid");
            check(!null_rig.handle_click(0.5, 0.5),
                  "friends: null rig click refused");
            UiPanel bad_panel = default_friends_panel();
            bad_panel.width_m = 0.0;
            FriendsPanel bad(&roster, &rig, bad_panel);
            check(!bad.is_valid(), "friends: bad panel invalid");
            check(!bad.handle_click(0.5, 0.5),
                  "friends: bad panel click refused");
            FriendsPanelConfig bad_config;
            bad_config.max_rows = 0;
            FriendsPanel bad_cfg_panel(&roster, &rig, bad_config);
            check(!bad_cfg_panel.is_valid(),
                  "friends: bad config invalid");
            check(!bad_cfg_panel.handle_click(0.5, 0.5),
                  "friends: bad config click refused");
        }

        // Empty roster: Close only.
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel panel(&roster, &rig);
            check(panel.is_valid(), "friends: empty roster valid");
            check(panel.row_count() == 1, "friends: empty row count 1");
            check(panel.row_kind(0) == FriendsPanelRowKind::kClose,
                  "friends: empty row 0 is Close");
            check(panel.row_kind(1) == FriendsPanelRowKind::kInvalid,
                  "friends: empty row 1 invalid");
            check(panel.row_label(0) == "Close",
                  "friends: empty Close label");
            check(panel.row_label(1).empty(),
                  "friends: empty out-of-range label empty");
            check(near(panel.panel().height_m, 0.1),
                  "friends: empty height one row");
            check(panel.row_at(1.0) == 0, "friends: empty row_at top");
            check(panel.row_at(0.0) == 0, "friends: empty row_at bottom");
            check(panel.handle_click(0.5, 0.5), "friends: empty Close runs");
            check(!panel.visible(), "friends: empty Close hides panel");
            check(panel.events().size() == 1,
                  "friends: empty Close one event");
            check(panel.events()[0].kind == FriendsPanelEventKind::kClosed,
                  "friends: empty Close event kind");
            check(!panel.handle_click(0.5, 0.5),
                  "friends: hidden panel click refused");
            check(panel.events().empty(),
                  "friends: refused click clears events");
            panel.set_visible(true);
            check(panel.visible(), "friends: panel reopens");
        }

        // Rows: nearest first, labels with distance, speaking,
        // mute. The rig stands at the origin facing +X (yaw 0).
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel panel(&roster, &rig);
            check(roster.update_presence(
                      make_presence("a1", "Ada", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: add Ada runs");
            check(roster.update_presence(
                      make_presence("a2", "Bo", 0.0, 20.0, 0.0, 0.0), 0.0),
                  "friends: add Bo runs");
            check(roster.update_presence(
                      make_presence("a3", "Cy", -5.0, 0.0, 100.0, 0.0), 0.0),
                  "friends: add Cy runs");
            panel.refresh();
            // Ground-plane distances: Cy 5, Ada 10, Bo 20 — z
            // ignored, so Cy's platform height does not count.
            check(panel.row_count() == 4, "friends: three avatars + Close");
            check(near(panel.panel().height_m, 0.4),
                  "friends: height four rows");
            check(panel.row_label(0) == "Cy — 5.0 m",
                  "friends: nearest label first");
            check(panel.row_label(1) == "Ada — 10.0 m",
                  "friends: second label");
            check(panel.row_label(2) == "Bo — 20.0 m",
                  "friends: third label");
            check(panel.row_label(3) == "Close",
                  "friends: last label Close");
            check(panel.row_kind(0) == FriendsPanelRowKind::kAvatar,
                  "friends: row 0 is avatar");
            check(panel.row_kind(3) == FriendsPanelRowKind::kClose,
                  "friends: row 3 is Close");

            // Speaking shows in the label.
            check(roster.update_presence(
                      make_presence("a3", "Cy", -5.0, 0.0, 100.0, 0.5), 0.0),
                  "friends: Cy speaks");
            check(panel.row_label(0) == "Cy — 5.0 m [speaking]",
                  "friends: speaking label");
            // Muting stops the speaking marker and shows muted.
            check(roster.mute("a3"), "friends: mute Cy runs");
            check(panel.row_label(0) == "Cy — 5.0 m [muted]",
                  "friends: muted label");
            check(roster.unmute("a3"), "friends: unmute Cy runs");
            check(panel.row_label(0) == "Cy — 5.0 m",
                  "friends: unmuted label plain again");

            // row_at: top, bottom, out of range, non-finite.
            check(panel.row_at(1.0) == 0, "friends: row_at top edge");
            check(panel.row_at(0.0) == 3, "friends: row_at bottom edge");
            check(panel.row_at(0.875) == 0, "friends: row_at row 0");
            check(panel.row_at(0.625) == 1, "friends: row_at row 1");
            check(panel.row_at(0.375) == 2, "friends: row_at row 2");
            check(panel.row_at(0.125) == 3, "friends: row_at Close row");
            check(panel.row_at(-0.1) == -1, "friends: row_at below refused");
            check(panel.row_at(1.01) == -1, "friends: row_at above refused");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "friends: row_at NaN refused");
            check(panel.row_at(
                      std::numeric_limits<double>::infinity()) == -1,
                  "friends: row_at infinite refused");

            // Click to face: the wearer turns in place, the
            // feet do not move. Cy is at (-5, 0): yaw 180.
            check(panel.handle_click(0.5, v_for_row(0, 4)),
                  "friends: click Cy runs");
            check(near(rig.yaw_degrees(), 180.0),
                  "friends: click Cy faces 180");
            check(near(rig.feet()[0], 0.0) && near(rig.feet()[1], 0.0) &&
                      near(rig.feet()[2], 0.0),
                  "friends: click Cy feet unchanged");
            check(panel.events().size() == 1,
                  "friends: click Cy one event");
            check(panel.events()[0].kind == FriendsPanelEventKind::kFaced,
                  "friends: click Cy event kind");
            check(panel.events()[0].agent_id == "a3",
                  "friends: click Cy event id");
            check(panel.events()[0].name == "Cy",
                  "friends: click Cy event name");
            check(near(panel.events()[0].yaw_degrees, 180.0),
                  "friends: click Cy event yaw");
            // Ada is at (+10, 0): yaw 0. Bo is at (0, +20):
            // yaw 90.
            check(panel.handle_click(0.5, v_for_row(1, 4)),
                  "friends: click Ada runs");
            check(near(rig.yaw_degrees(), 0.0),
                  "friends: click Ada faces 0");
            check(panel.handle_click(0.5, v_for_row(2, 4)),
                  "friends: click Bo runs");
            check(near(rig.yaw_degrees(), 90.0),
                  "friends: click Bo faces 90");

            // The avatar who left stops being a row: the
            // labels slide up and the height shrinks.
            check(roster.remove_presence("a1"), "friends: Ada leaves");
            panel.refresh();
            check(panel.row_count() == 3, "friends: leave shrinks rows");
            check(near(panel.panel().height_m, 0.3),
                  "friends: leave shrinks height");
            check(panel.row_label(0) == "Cy — 5.0 m",
                  "friends: leave row 0 now Cy");
            check(panel.row_label(1) == "Bo — 20.0 m",
                  "friends: leave row 1 now Bo");
            // Clicking the row that used to be Ada now faces
            // Bo — the click reads the live roster.
            check(panel.handle_click(0.5, v_for_row(1, 3)),
                  "friends: click after leave runs");
            check(near(rig.yaw_degrees(), 90.0),
                  "friends: click after leave faces Bo");
        }

        // Facing each compass point, and the avatar standing
        // on the wearer's feet (no direction to face).
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel panel(&roster, &rig);
            check(roster.update_presence(
                      make_presence("e1", "East", 8.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: compass add East runs");
            check(roster.update_presence(
                      make_presence("n1", "North", 0.0, 8.0, 0.0, 0.0), 0.0),
                  "friends: compass add North runs");
            check(roster.update_presence(
                      make_presence("w1", "West", -8.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: compass add West runs");
            check(roster.update_presence(
                      make_presence("s1", "South", 0.0, -8.0, 0.0, 0.0), 0.0),
                  "friends: compass add South runs");
            panel.refresh();
            check(panel.row_count() == 5, "friends: compass five rows");
            // All four are 8 m out: nearest() ties break by
            // id, so the order is e1, n1, s1, w1.
            check(panel.row_label(0) == "East — 8.0 m",
                  "friends: compass tie row 0");
            check(panel.row_label(1) == "North — 8.0 m",
                  "friends: compass tie row 1");
            check(panel.row_label(2) == "South — 8.0 m",
                  "friends: compass tie row 2");
            check(panel.row_label(3) == "West — 8.0 m",
                  "friends: compass tie row 3");
            check(panel.handle_click(0.5, v_for_row(0, 5)),
                  "friends: compass click East runs");
            check(near(rig.yaw_degrees(), 0.0),
                  "friends: compass East yaw 0");
            check(panel.handle_click(0.5, v_for_row(1, 5)),
                  "friends: compass click North runs");
            check(near(rig.yaw_degrees(), 90.0),
                  "friends: compass North yaw 90");
            check(panel.handle_click(0.5, v_for_row(2, 5)),
                  "friends: compass click South runs");
            check(near(rig.yaw_degrees(), 270.0),
                  "friends: compass South yaw 270");
            check(panel.handle_click(0.5, v_for_row(3, 5)),
                  "friends: compass click West runs");
            check(near(rig.yaw_degrees(), 180.0),
                  "friends: compass West yaw 180");
        }
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel panel(&roster, &rig);
            check(roster.update_presence(
                      make_presence("z1", "Zero", 0.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: zero add runs");
            panel.refresh();
            check(panel.row_count() == 2, "friends: zero two rows");
            check(panel.row_label(0) == "Zero — 0.0 m",
                  "friends: zero label distance 0");
            check(!panel.handle_click(0.5, v_for_row(0, 2)),
                  "friends: zero click refused");
            check(near(rig.yaw_degrees(), 0.0),
                  "friends: zero click yaw unchanged");
            check(panel.events().empty(),
                  "friends: zero click no event");
            check(!panel.last_error().empty(),
                  "friends: zero click sets error");
        }

        // The 1-1/7 ulp case, same shape as the teleport /
        // settings / logout panels: with five rows a click
        // exactly on the 4/5 boundary (v = 0.8) belongs to
        // row 1, not row 0 — (1.0 - 0.8) is 0.19999999999999996
        // in binary floating point, so without the +1e-9
        // epsilon it would land just under 1.0 and map to
        // row 0.
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel panel(&roster, &rig);
            check(roster.update_presence(
                      make_presence("b1", "One", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: epsilon add One runs");
            check(roster.update_presence(
                      make_presence("b2", "Two", 2.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: epsilon add Two runs");
            check(roster.update_presence(
                      make_presence("b3", "Three", 3.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: epsilon add Three runs");
            check(roster.update_presence(
                      make_presence("b4", "Four", 4.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: epsilon add Four runs");
            panel.refresh();
            check(panel.row_count() == 5, "friends: epsilon five rows");
            check(panel.row_at(0.8) == 1,
                  "friends: epsilon boundary v=0.8 is row 1");
            check(panel.row_at(0.6) == 2,
                  "friends: epsilon boundary v=0.6 is row 2");
            check(panel.row_at(1.0 - 1.0 / 5.0) == 1,
                  "friends: epsilon 1-1/5 boundary is row 1");
        }

        // The max-rows cap: only the nearest avatars list.
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanelConfig config;
            config.max_rows = 2;
            FriendsPanel panel(&roster, &rig, config);
            for (int i = 0; i < 4; ++i) {
                char id[8];
                char name[8];
                std::snprintf(id, sizeof(id), "c%d", i);
                std::snprintf(name, sizeof(name), "C%d", i);
                check(roster.update_presence(
                          make_presence(id, name, 10.0 * (i + 1), 0.0, 0.0,
                                        0.0),
                          0.0),
                      "friends: cap add runs");
            }
            panel.refresh();
            check(panel.row_count() == 3, "friends: cap two avatars + Close");
            check(panel.row_label(0) == "C0 — 10.0 m",
                  "friends: cap nearest first");
            check(panel.row_label(1) == "C1 — 20.0 m",
                  "friends: cap second nearest");
            check(panel.row_label(2) == "Close", "friends: cap Close row");
        }

        // handle_ui_event wiring: only a click on this
        // panel's id, with finite coordinates inside [0, 1].
        {
            SocialRoster roster;
            AvatarRig rig;
            FriendsPanel panel(&roster, &rig, default_friends_panel(7));
            check(roster.update_presence(
                      make_presence("u1", "Uma", 5.0, 0.0, 0.0, 0.0), 0.0),
                  "friends: ui add Uma runs");
            panel.refresh();
            check(panel.row_count() == 2, "friends: ui two rows");
            UiEvent press;
            press.kind = UiEventKind::kPress;
            press.panel_id = 7;
            press.u = 0.5;
            press.v = 0.75;
            check(!panel.handle_ui_event(press),
                  "friends: ui press ignored");
            check(near(rig.yaw_degrees(), 0.0),
                  "friends: ui press yaw unchanged");
            UiEvent other;
            other.kind = UiEventKind::kClick;
            other.panel_id = 8;
            other.u = 0.5;
            other.v = 0.75;
            check(!panel.handle_ui_event(other),
                  "friends: ui other panel ignored");
            check(near(rig.yaw_degrees(), 0.0),
                  "friends: ui other panel yaw unchanged");
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 7;
            click.u = 0.5;
            click.v = 0.75;
            // Start turned away, so the click visibly turns
            // the rig back to Uma (at +X, yaw 0).
            const double kFeet[3] = {0.0, 0.0, 0.0};
            check(rig.reset(kFeet, 90.0), "friends: ui rig turn away runs");
            check(panel.handle_ui_event(click), "friends: ui click runs");
            check(near(rig.yaw_degrees(), 0.0),
                  "friends: ui click faces Uma at yaw 0");
            check(panel.events().size() == 1,
                  "friends: ui click one event");
            UiEvent bad_v = click;
            bad_v.v = 1.5;
            check(!panel.handle_ui_event(bad_v),
                  "friends: ui v outside refused");
            UiEvent nan_u = click;
            nan_u.u = std::numeric_limits<double>::quiet_NaN();
            check(!panel.handle_ui_event(nan_u),
                  "friends: ui NaN u refused");
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.5),
                  "friends: direct NaN u refused");
            check(!panel.handle_click(
                      0.5, std::numeric_limits<double>::quiet_NaN()),
                  "friends: direct NaN v refused");
            // Close through the UI event hides the panel.
            UiEvent close;
            close.kind = UiEventKind::kClick;
            close.panel_id = 7;
            close.u = 0.5;
            close.v = 0.25;
            check(panel.handle_ui_event(close),
                  "friends: ui Close runs");
            check(!panel.visible(), "friends: ui Close hides panel");
            check(panel.events()[0].kind == FriendsPanelEventKind::kClosed,
                  "friends: ui Close event kind");
        }
    }

    // --- M8.4 teleport history -------------------------------------------
    {
        // Teleport the rig to `feet` at `yaw`, recording the
        // departure first — the call sequence the app makes
        // for a genuine new teleport (panel click, landmark
        // jump, teleport intent). History navigation itself
        // (back / forward) never records.
        auto teleport = [](TeleportHistory* history, AvatarRig* rig,
                           const double feet[3], double yaw) {
            const double from[3] = {rig->feet()[0], rig->feet()[1],
                                    rig->feet()[2]};
            return history->record(from, rig->yaw_degrees()) &&
                   rig->reset(feet, yaw);
        };

        // Config validation.
        check(valid_teleport_history_config(TeleportHistoryConfig()),
              "history: default config valid");
        check(TeleportHistoryConfig().max_entries == 32,
              "history: default cap 32 entries");
        TeleportHistoryConfig bad_cfg;
        bad_cfg.max_entries = 0;
        check(!valid_teleport_history_config(bad_cfg),
              "history: max_entries 0 refused");
        bad_cfg = TeleportHistoryConfig();
        bad_cfg.max_entries = 257;
        check(!valid_teleport_history_config(bad_cfg),
              "history: max_entries 257 refused");

        // Invalid construction refuses every call.
        {
            AvatarRig rig;
            TeleportHistory null_rig(nullptr);
            check(!null_rig.is_valid(), "history: null rig invalid");
            check(!null_rig.can_go_back(), "history: null rig no back");
            check(!null_rig.can_go_forward(),
                  "history: null rig no forward");
            check(null_rig.back_depth() == 0,
                  "history: null rig back depth 0");
            check(null_rig.forward_depth() == 0,
                  "history: null rig forward depth 0");
            const double kFeet[3] = {0.0, 0.0, 0.0};
            check(!null_rig.record(kFeet, 0.0),
                  "history: null rig record refused");
            check(!null_rig.back(), "history: null rig back refused");
            check(!null_rig.forward(),
                  "history: null rig forward refused");
            check(null_rig.status_line() == "history: empty",
                  "history: null rig status empty");
            TeleportHistory bad_config(&rig, bad_cfg);
            check(!bad_config.is_valid(),
                  "history: bad config invalid");
            check(!bad_config.record(kFeet, 0.0),
                  "history: bad config record refused");
        }

        // Empty history: nothing to go back or forward to, and
        // both are refused with the rig untouched.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            check(history.is_valid(), "history: empty valid");
            check(!history.can_go_back(), "history: empty no back");
            check(!history.can_go_forward(), "history: empty no forward");
            check(history.back_depth() == 0,
                  "history: empty back depth 0");
            check(history.forward_depth() == 0,
                  "history: empty forward depth 0");
            check(history.status_line() == "history: empty",
                  "history: empty status line");
            const double kFeet[3] = {1.0, 2.0, 0.0};
            check(rig.reset(kFeet, 45.0), "history: empty rig set runs");
            check(!history.back(), "history: empty back refused");
            check(near3(rig.feet(), 1.0, 2.0, 0.0),
                  "history: empty back rig untouched");
            check(near(rig.yaw_degrees(), 45.0),
                  "history: empty back yaw untouched");
            check(!history.last_error().empty(),
                  "history: empty back sets error");
            check(!history.forward(), "history: empty forward refused");
            check(near3(rig.feet(), 1.0, 2.0, 0.0),
                  "history: empty forward rig untouched");
        }

        // The basic chain: O -> A -> B -> C, then back three
        // times to O, forward twice to B, and the yaw comes
        // back with the feet each time.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kB[3] = {10.0, 20.0, 0.0};
            const double kC[3] = {30.0, 20.0, 5.0};
            check(teleport(&history, &rig, kA, 90.0),
                  "history: chain to A runs");
            check(history.back_depth() == 1,
                  "history: chain one back after A");
            check(teleport(&history, &rig, kB, 180.0),
                  "history: chain to B runs");
            check(teleport(&history, &rig, kC, 270.0),
                  "history: chain to C runs");
            check(history.back_depth() == 3,
                  "history: chain three back after C");
            check(!history.can_go_forward(),
                  "history: chain no forward yet");
            check(history.status_line() == "history: 3 back, 0 forward",
                  "history: chain status line");
            check(history.back(), "history: chain back 1 runs");
            check(near3(rig.feet(), 10.0, 20.0, 0.0),
                  "history: chain back 1 at B");
            check(near(rig.yaw_degrees(), 180.0),
                  "history: chain back 1 yaw 180");
            check(history.back_depth() == 2,
                  "history: chain two back left");
            check(history.forward_depth() == 1,
                  "history: chain one forward after back 1");
            check(history.back(), "history: chain back 2 runs");
            check(near3(rig.feet(), 10.0, 0.0, 0.0),
                  "history: chain back 2 at A");
            check(near(rig.yaw_degrees(), 90.0),
                  "history: chain back 2 yaw 90");
            check(history.back(), "history: chain back 3 runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: chain back 3 at O");
            check(near(rig.yaw_degrees(), 0.0),
                  "history: chain back 3 yaw 0");
            check(!history.can_go_back(),
                  "history: chain no back at the start");
            check(!history.back(), "history: chain back past start refused");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: chain refused back rig untouched");
            check(history.forward_depth() == 3,
                  "history: chain three forward at the start");
            check(history.forward(), "history: chain forward 1 runs");
            check(near3(rig.feet(), 10.0, 0.0, 0.0),
                  "history: chain forward 1 at A");
            check(near(rig.yaw_degrees(), 90.0),
                  "history: chain forward 1 yaw 90");
            check(history.forward(), "history: chain forward 2 runs");
            check(near3(rig.feet(), 10.0, 20.0, 0.0),
                  "history: chain forward 2 at B");
            check(near(rig.yaw_degrees(), 180.0),
                  "history: chain forward 2 yaw 180");
            check(history.forward(), "history: chain forward 3 runs");
            check(near3(rig.feet(), 30.0, 20.0, 5.0),
                  "history: chain forward 3 at C");
            check(near(rig.yaw_degrees(), 270.0),
                  "history: chain forward 3 yaw 270");
            check(!history.can_go_forward(),
                  "history: chain no forward at the end");
            check(!history.forward(),
                  "history: chain forward past end refused");
            check(near3(rig.feet(), 30.0, 20.0, 5.0),
                  "history: chain refused forward rig untouched");
            check(history.status_line() == "history: 3 back, 0 forward",
                  "history: chain round trip status line");
        }

        // A new teleport after going back clears the forward
        // stack: the positions ahead are abandoned.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kB[3] = {10.0, 20.0, 0.0};
            const double kD[3] = {50.0, 50.0, 0.0};
            check(teleport(&history, &rig, kA, 0.0),
                  "history: diverge to A runs");
            check(teleport(&history, &rig, kB, 0.0),
                  "history: diverge to B runs");
            check(history.back(), "history: diverge back runs");
            check(near3(rig.feet(), 10.0, 0.0, 0.0),
                  "history: diverge back at A");
            check(history.forward_depth() == 1,
                  "history: diverge one forward before new hop");
            check(teleport(&history, &rig, kD, 45.0),
                  "history: diverge to D runs");
            check(history.forward_depth() == 0,
                  "history: diverge new hop clears forward");
            check(!history.can_go_forward(),
                  "history: diverge no forward after new hop");
            check(!history.forward(),
                  "history: diverge forward refused after new hop");
            check(near3(rig.feet(), 50.0, 50.0, 0.0),
                  "history: diverge rig still at D");
            check(history.back_depth() == 2,
                  "history: diverge two back after new hop");
            check(history.back(), "history: diverge back to A runs");
            check(near3(rig.feet(), 10.0, 0.0, 0.0),
                  "history: diverge back lands at A");
            check(history.back(), "history: diverge back to O runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: diverge back lands at O");
        }

        // A duplicate departure records once: two records of
        // the same position stack one entry, not two, so one
        // Back lands the wearer where they already are and
        // the next Back is the one that moves them.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kO[3] = {0.0, 0.0, 0.0};
            const double kA[3] = {10.0, 0.0, 0.0};
            check(history.record(kO, 0.0), "history: dup first runs");
            check(history.record(kO, 0.0), "history: dup second runs");
            check(history.back_depth() == 1,
                  "history: dup one entry not two");
            check(teleport(&history, &rig, kA, 90.0),
                  "history: dup to A runs");
            // The teleport helper recorded the departure (O,
            // yaw 0) — a duplicate of the top — so the depth
            // is still 1, not 2.
            check(history.back_depth() == 1,
                  "history: dup teleport keeps depth 1");
            check(history.back(), "history: dup back runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: dup back at O");
            // Same feet, different yaw is a different
            // departure and records.
            check(history.record(kO, 180.0),
                  "history: dup yaw differs runs");
            check(history.back_depth() == 1,
                  "history: dup yaw differs records");
            check(history.forward_depth() == 0,
                  "history: dup yaw differs clears forward");
            check(!history.forward(),
                  "history: dup forward refused after record");
            check(history.back(), "history: dup back runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: dup back at O");
            check(near(rig.yaw_degrees(), 180.0),
                  "history: dup back yaw 180");
        }

        // The cap drops the oldest entry: with max_entries 3
        // and four departures, the first one is gone and Back
        // walks B -> C -> D, then stops.
        {
            AvatarRig rig;
            TeleportHistoryConfig config;
            config.max_entries = 3;
            TeleportHistory history(&rig, config);
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kB[3] = {20.0, 0.0, 0.0};
            const double kC[3] = {30.0, 0.0, 0.0};
            const double kD[3] = {40.0, 0.0, 0.0};
            const double kE[3] = {50.0, 0.0, 0.0};
            check(teleport(&history, &rig, kA, 0.0),
                  "history: cap to A runs");
            check(teleport(&history, &rig, kB, 0.0),
                  "history: cap to B runs");
            check(teleport(&history, &rig, kC, 0.0),
                  "history: cap to C runs");
            check(history.back_depth() == 3,
                  "history: cap three at the cap");
            check(teleport(&history, &rig, kD, 0.0),
                  "history: cap to D runs");
            check(history.back_depth() == 3,
                  "history: cap stays at three");
            check(teleport(&history, &rig, kE, 0.0),
                  "history: cap to E runs");
            check(history.back_depth() == 3,
                  "history: cap still three");
            check(history.back(), "history: cap back 1 runs");
            check(near3(rig.feet(), 40.0, 0.0, 0.0),
                  "history: cap back 1 at D");
            check(history.back(), "history: cap back 2 runs");
            check(near3(rig.feet(), 30.0, 0.0, 0.0),
                  "history: cap back 2 at C");
            check(history.back(), "history: cap back 3 runs");
            check(near3(rig.feet(), 20.0, 0.0, 0.0),
                  "history: cap back 3 at B, not A");
            check(!history.can_go_back(),
                  "history: cap no back past B");
            check(!history.back(), "history: cap back past B refused");
            check(near3(rig.feet(), 20.0, 0.0, 0.0),
                  "history: cap refused back rig untouched");
        }

        // Walking between teleports still records: the
        // departure is wherever the feet are when the
        // teleport fires, not the last destination.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kB[3] = {10.0, 20.0, 0.0};
            check(teleport(&history, &rig, kA, 0.0),
                  "history: walk to A runs");
            // Walk 5 m east with the smooth move (yaw 0 faces
            // +X), then teleport: the departure is the
            // walked-to spot.
            // Ten frames at dt 1/6 s (under the rig's 0.25 s
            // clamp) at 3 m/s is exactly 5 m.
            LocomotionIntent intent;
            intent.move_forward = 1.0;
            for (int i = 0; i < 10; ++i) {
                check(rig.apply_intent(intent, 1.0 / 6.0, nullptr),
                      "history: walk move runs");
            }
            check(near3(rig.feet(), 15.0, 0.0, 0.0),
                  "history: walk feet at 15, 0");
            check(teleport(&history, &rig, kB, 0.0),
                  "history: walk to B runs");
            check(history.back(), "history: walk back runs");
            check(near3(rig.feet(), 15.0, 0.0, 0.0),
                  "history: walk back at the walked-to spot");
            check(history.back(), "history: walk back 2 runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: walk back 2 at O");
        }

        // Yaw is normalised on record: 370 and -90 store as
        // 10 and 270, and Back restores the normalised yaw.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kO[3] = {0.0, 0.0, 0.0};
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kB[3] = {20.0, 0.0, 0.0};
            check(rig.reset(kO, 370.0), "history: yaw rig set 370 runs");
            check(near(rig.yaw_degrees(), 10.0),
                  "history: yaw rig holds 10");
            check(teleport(&history, &rig, kA, -90.0),
                  "history: yaw to A runs");
            check(near(rig.yaw_degrees(), 270.0),
                  "history: yaw rig holds 270 at A");
            check(teleport(&history, &rig, kB, 0.0),
                  "history: yaw to B runs");
            check(history.back_depth() == 2,
                  "history: yaw two entries");
            check(history.back(), "history: yaw back 1 runs");
            check(near3(rig.feet(), 10.0, 0.0, 0.0),
                  "history: yaw back 1 at A");
            check(near(rig.yaw_degrees(), 270.0),
                  "history: yaw back 1 restores 270");
            check(history.back(), "history: yaw back 2 runs");
            check(near3(rig.feet(), 0.0, 0.0, 0.0),
                  "history: yaw back 2 at O");
            check(near(rig.yaw_degrees(), 10.0),
                  "history: yaw back 2 restores 10");
        }

        // Refused records leave the stacks alone.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kO[3] = {0.0, 0.0, 0.0};
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kNan[3] = {
                std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0};
            check(history.record(kO, 0.0), "history: refuse seed runs");
            check(!history.record(nullptr, 0.0),
                  "history: refuse null feet refused");
            check(!history.record(kNan, 0.0),
                  "history: refuse NaN feet refused");
            check(!history.record(kO,
                                  std::numeric_limits<double>::quiet_NaN()),
                  "history: refuse NaN yaw refused");
            check(history.back_depth() == 1,
                  "history: refuse depth still 1");
            check(history.forward_depth() == 0,
                  "history: refuse forward still 0");
            check(teleport(&history, &rig, kA, 0.0),
                  "history: refuse to A runs");
            check(history.back_depth() == 1,
                  "history: refuse teleport depth still 1");
        }

        // clear() empties both stacks and leaves the rig
        // exactly where it is.
        {
            AvatarRig rig;
            TeleportHistory history(&rig);
            const double kA[3] = {10.0, 0.0, 0.0};
            const double kB[3] = {10.0, 20.0, 0.0};
            check(teleport(&history, &rig, kA, 0.0),
                  "history: clear to A runs");
            check(teleport(&history, &rig, kB, 0.0),
                  "history: clear to B runs");
            check(history.back(), "history: clear back runs");
            check(history.forward_depth() == 1,
                  "history: clear one forward before clear");
            history.clear();
            check(history.back_depth() == 0,
                  "history: clear back depth 0");
            check(history.forward_depth() == 0,
                  "history: clear forward depth 0");
            check(!history.can_go_back(), "history: clear no back");
            check(!history.can_go_forward(), "history: clear no forward");
            check(history.status_line() == "history: empty",
                  "history: clear status empty");
            check(near3(rig.feet(), 10.0, 0.0, 0.0),
                  "history: clear rig still at A");
            check(!history.back(), "history: clear back refused");
        }
    }

    // --- M8.5 region info panel -------------------------------------------
    {
        // The panel is six fixed rows: region / parcel / owner /
        // position / facing / Close. The first three read the
        // RegionInfo the app fed in ("—" until then); position
        // and facing read live from the rig; only Close does
        // anything when clicked.
        auto row_v = [](int row) {
            // v at the middle of `row` (row 0 is the top row).
            return 1.0 - (static_cast<double>(row) + 0.5) / 6.0;
        };

        // Default geometry + RegionInfo::has_data.
        check(near(default_region_panel().width_m, 0.9),
              "region: default panel 0.9 m wide");
        check(near(default_region_panel().height_m, 0.6),
              "region: default panel 0.6 m high");
        check(near3(default_region_panel().center, 1.5, 0.0, 1.6),
              "region: default panel centre 1.5 m out, 1.6 m up");
        check(default_region_panel().id == 0,
              "region: default panel id 0");
        check(!RegionInfo().has_data(), "region: empty info has no data");
        RegionInfo named;
        named.region_name = "Home Island";
        check(named.has_data(), "region: named info has data");

        // Invalid construction refuses every call.
        {
            AvatarRig rig;
            RegionInfoPanel null_rig(nullptr);
            check(!null_rig.is_valid(), "region: null rig invalid");
            check(null_rig.row_count() == 0, "region: null rig 0 rows");
            check(null_rig.row_label(0).empty(),
                  "region: null rig empty label");
            check(null_rig.summary_line() == "region: no data",
                  "region: null rig summary no data");
            check(!null_rig.set_region_info(named),
                  "region: null rig set refused");
            check(!null_rig.handle_click(0.5, row_v(5)),
                  "region: null rig click refused");
            UiPanel bad = default_region_panel();
            bad.width_m = 0.0;
            RegionInfoPanel bad_panel(&rig, bad);
            check(!bad_panel.is_valid(), "region: bad panel invalid");
            check(!bad_panel.handle_click(0.5, row_v(5)),
                  "region: bad panel click refused");
        }

        // No data yet: the name rows read "—" and the position
        // / facing rows still show where the wearer stands.
        {
            AvatarRig rig;
            RegionInfoPanel panel(&rig);
            check(panel.is_valid(), "region: empty valid");
            check(panel.row_count() == 6, "region: empty 6 rows");
            check(panel.row_kind(0) == RegionPanelRowKind::kRegion,
                  "region: row 0 region");
            check(panel.row_kind(1) == RegionPanelRowKind::kParcel,
                  "region: row 1 parcel");
            check(panel.row_kind(2) == RegionPanelRowKind::kOwner,
                  "region: row 2 owner");
            check(panel.row_kind(3) == RegionPanelRowKind::kPosition,
                  "region: row 3 position");
            check(panel.row_kind(4) == RegionPanelRowKind::kFacing,
                  "region: row 4 facing");
            check(panel.row_kind(5) == RegionPanelRowKind::kClose,
                  "region: row 5 close");
            check(panel.row_kind(-1) == RegionPanelRowKind::kInvalid,
                  "region: row -1 invalid");
            check(panel.row_kind(6) == RegionPanelRowKind::kInvalid,
                  "region: row 6 invalid");
            check(panel.row_label(0) == "Region: —",
                  "region: empty region label dash");
            check(panel.row_label(1) == "Parcel: —",
                  "region: empty parcel label dash");
            check(panel.row_label(2) == "Owner: —",
                  "region: empty owner label dash");
            check(panel.row_label(3) == "Position: (0.0, 0.0, 0.0)",
                  "region: empty position at origin");
            check(panel.row_label(4) == "Facing: 0.0 deg",
                  "region: empty facing 0 deg");
            check(panel.row_label(5) == "Close",
                  "region: empty close label");
            check(panel.row_label(-1).empty(),
                  "region: label -1 empty");
            check(panel.row_label(6).empty(), "region: label 6 empty");
            check(panel.summary_line() == "region: no data",
                  "region: empty summary no data");
            check(std::string(RegionInfoPanel::event_name(
                      RegionPanelEventKind::kClosed)) == "closed",
                  "region: event name closed");
            check(std::string(RegionInfoPanel::row_kind_name(
                      RegionPanelRowKind::kRegion)) == "region",
                  "region: row kind name region");
            check(std::string(RegionInfoPanel::row_kind_name(
                      RegionPanelRowKind::kInvalid)) == "invalid",
                  "region: row kind name invalid");
        }

        // row_at: boundaries belong to the row below, and the
        // 5/6 boundary is the epsilon case (1.0 - 5.0/6.0 is
        // 0.16666666666666663, so (1.0 - 5.0/6.0) * 6 lands
        // just under 1.0 without the epsilon).
        {
            AvatarRig rig;
            RegionInfoPanel panel(&rig);
            check(panel.row_at(1.0) == 0, "region: v 1.0 row 0");
            check(panel.row_at(0.0) == 5, "region: v 0.0 row 5");
            check(panel.row_at(5.0 / 6.0) == 1,
                  "region: v 5/6 boundary row 1");
            check(panel.row_at(4.0 / 6.0) == 2,
                  "region: v 4/6 boundary row 2");
            check(panel.row_at(1.0 / 6.0) == 5,
                  "region: v 1/6 boundary row 5");
            check(panel.row_at(0.5) == 3, "region: v 0.5 row 3");
            check(panel.row_at(-0.1) == -1, "region: v -0.1 no row");
            check(panel.row_at(1.1) == -1, "region: v 1.1 no row");
            check(panel.row_at(std::numeric_limits<double>::quiet_NaN()) == -1,
                  "region: v NaN no row");
        }

        // Feeding in region data updates the name rows, and
        // the position / facing rows follow the rig live.
        {
            AvatarRig rig;
            RegionInfoPanel panel(&rig);
            RegionInfo info;
            info.region_name = "Home Island";
            info.parcel_name = "My Parcel";
            info.parcel_owner = "Ada Lovelace";
            check(panel.set_region_info(info), "region: set runs");
            check(panel.region_info().region_name == "Home Island",
                  "region: stored region name");
            check(panel.region_info().parcel_name == "My Parcel",
                  "region: stored parcel name");
            check(panel.row_label(0) == "Region: Home Island",
                  "region: region label set");
            check(panel.row_label(1) == "Parcel: My Parcel",
                  "region: parcel label set");
            check(panel.row_label(2) == "Owner: Ada Lovelace",
                  "region: owner label set");
            check(panel.summary_line() ==
                      "region: Home Island — My Parcel (0.0, 0.0, 0.0)",
                  "region: summary at origin");
            const double feet[3] = {128.0, 64.0, 21.5};
            check(rig.reset(feet, 135.0), "region: rig moved runs");
            check(panel.row_label(3) == "Position: (128.0, 64.0, 21.5)",
                  "region: position follows the rig");
            check(panel.row_label(4) == "Facing: 135.0 deg",
                  "region: facing follows the rig");
            check(panel.summary_line() ==
                      "region: Home Island — My Parcel (128.0, 64.0, 21.5)",
                  "region: summary follows the rig");
            // A region with no parcel: the summary still
            // reads, with a dash for the parcel.
            info.parcel_name.clear();
            info.parcel_owner.clear();
            check(panel.set_region_info(info),
                  "region: set without parcel runs");
            check(panel.row_label(1) == "Parcel: —",
                  "region: cleared parcel label dash");
            check(panel.summary_line() ==
                      "region: Home Island — — (128.0, 64.0, 21.5)",
                  "region: summary without parcel");
            // clear() forgets the data; the position rows
            // keep reading the rig.
            panel.clear();
            check(!panel.region_info().has_data(),
                  "region: cleared info has no data");
            check(panel.row_label(0) == "Region: —",
                  "region: cleared region label dash");
            check(panel.summary_line() == "region: no data",
                  "region: cleared summary no data");
            check(panel.row_label(3) == "Position: (128.0, 64.0, 21.5)",
                  "region: cleared position still live");
        }

        // Clicks: the info rows are read-only and refused
        // with the rig untouched; only Close hides the panel.
        {
            AvatarRig rig;
            const double feet[3] = {10.0, 20.0, 5.0};
            check(rig.reset(feet, 90.0), "region: click rig set runs");
            RegionInfoPanel panel(&rig);
            check(!panel.handle_click(0.5, row_v(0)),
                  "region: click region row refused");
            check(!panel.last_error().empty(),
                  "region: click region row sets error");
            check(panel.visible(), "region: refused click stays visible");
            check(panel.events().empty(),
                  "region: refused click emits nothing");
            check(near3(rig.feet(), 10.0, 20.0, 5.0),
                  "region: refused click rig untouched");
            check(near(rig.yaw_degrees(), 90.0),
                  "region: refused click yaw untouched");
            check(!panel.handle_click(0.5, row_v(3)),
                  "region: click position row refused");
            check(!panel.handle_click(0.5, row_v(4)),
                  "region: click facing row refused");
            check(!panel.handle_click(0.5, -0.1),
                  "region: click v outside refused");
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.5),
                  "region: click u NaN refused");
            check(panel.handle_click(0.5, row_v(5)),
                  "region: click Close runs");
            check(!panel.visible(), "region: Close hides the panel");
            check(panel.events().size() == 1,
                  "region: Close emits one event");
            check(panel.events()[0].kind == RegionPanelEventKind::kClosed,
                  "region: Close event is kClosed");
            check(!panel.handle_click(0.5, row_v(5)),
                  "region: click while hidden refused");
        }

        // handle_ui_event: only a click on this panel's id
        // applies; other kinds and other ids are ignored.
        {
            AvatarRig rig;
            RegionInfoPanel panel(&rig, default_region_panel(9));
            UiEvent press;
            press.kind = UiEventKind::kPress;
            press.panel_id = 9;
            press.u = 0.5;
            press.v = row_v(5);
            check(!panel.handle_ui_event(press),
                  "region: press event ignored");
            check(panel.visible(), "region: press leaves panel visible");
            UiEvent other;
            other.kind = UiEventKind::kClick;
            other.panel_id = 10;
            other.u = 0.5;
            other.v = row_v(5);
            check(!panel.handle_ui_event(other),
                  "region: click on another panel ignored");
            check(panel.visible(),
                  "region: other-panel click leaves panel visible");
            UiEvent info_click;
            info_click.kind = UiEventKind::kClick;
            info_click.panel_id = 9;
            info_click.u = 0.5;
            info_click.v = row_v(1);
            check(!panel.handle_ui_event(info_click),
                  "region: ui click on info row refused");
            check(panel.visible(),
                  "region: info-row ui click leaves panel visible");
            UiEvent close_click;
            close_click.kind = UiEventKind::kClick;
            close_click.panel_id = 9;
            close_click.u = 0.5;
            close_click.v = row_v(5);
            check(panel.handle_ui_event(close_click),
                  "region: ui click on Close applies");
            check(!panel.visible(), "region: ui Close hides the panel");
        }

        // End to end: the panel registered in a UiPointer,
        // aimed at with the ray, clicked with the trigger —
        // the click event drives the panel and hides it.
        {
            AvatarRig rig;
            RegionInfoPanel panel(&rig);
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "region: panel registers in the pointer");
            const double origin[3] = {0.0, 0.0, 1.6};
            const double dir[3] = {1.0, 0.0, 0.0};
            check(pointer.update(origin, dir, false),
                  "region: first pointer update lands");
            check(pointer.events().empty(),
                  "region: first update is silent");
            check(pointer.hover().panel_id == 0,
                  "region: ray hovers the panel");
            check(near(pointer.hover().u, 0.5), "region: hover u 0.5");
            check(near(pointer.hover().v, 0.5),
                  "region: hover v 0.5 (position row)");
            check(pointer.update(origin, dir, true),
                  "region: trigger press update lands");
            check(pointer.update(origin, dir, false),
                  "region: trigger release update lands");
            const UiEvent* click_event = nullptr;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) click_event = &event;
            }
            check(click_event != nullptr,
                  "region: pointer click event exists");
            if (click_event != nullptr) {
                check(!panel.handle_ui_event(*click_event),
                      "region: pointer click on info row refused");
                check(panel.visible(),
                      "region: pointer info click leaves panel visible");
            }
        }
    }

    // --- M8.6 session clock / play-time ----------------------------------
    {
        // format_duration: H:MM:SS, whole seconds truncated,
        // "—" when no duration is known.
        check(SessionClock::format_duration(0.0) == "0:00:00",
              "clock: 0 s formats 0:00:00");
        check(SessionClock::format_duration(7.0) == "0:00:07",
              "clock: 7 s formats 0:00:07");
        check(SessionClock::format_duration(59.0) == "0:00:59",
              "clock: 59 s formats 0:00:59");
        check(SessionClock::format_duration(60.0) == "0:01:00",
              "clock: 60 s formats 0:01:00");
        check(SessionClock::format_duration(61.0) == "0:01:01",
              "clock: 61 s formats 0:01:01");
        check(SessionClock::format_duration(3599.0) == "0:59:59",
              "clock: 3599 s formats 0:59:59");
        check(SessionClock::format_duration(3600.0) == "1:00:00",
              "clock: 3600 s formats 1:00:00");
        check(SessionClock::format_duration(5025.0) == "1:23:45",
              "clock: 5025 s formats 1:23:45");
        check(SessionClock::format_duration(86399.0) == "23:59:59",
              "clock: 86399 s formats 23:59:59");
        check(SessionClock::format_duration(86400.0) == "24:00:00",
              "clock: 86400 s formats 24:00:00");
        check(SessionClock::format_duration(90061.0) == "25:01:01",
              "clock: 90061 s formats 25:01:01");
        check(SessionClock::format_duration(7.9) == "0:00:07",
              "clock: 7.9 s truncates to 0:00:07");
        check(SessionClock::format_duration(59.999) == "0:00:59",
              "clock: 59.999 s truncates to 0:00:59");
        check(SessionClock::format_duration(
                  std::numeric_limits<double>::quiet_NaN()) == "—",
              "clock: NaN formats as a dash");
        check(SessionClock::format_duration(
                  std::numeric_limits<double>::infinity()) == "—",
              "clock: infinity formats as a dash");
        check(SessionClock::format_duration(-1.0) == "—",
              "clock: negative formats as a dash");

        // A fresh clock: nothing running, nothing played.
        {
            SessionClock clock;
            check(!clock.is_running(), "clock: fresh not running");
            check(clock.session_count() == 0,
                  "clock: fresh session count 0");
            check(clock.start_s() == 0.0, "clock: fresh start 0");
            check(clock.last_session_s() == 0.0,
                  "clock: fresh last session 0");
            check(clock.last_seen_s() == 0.0, "clock: fresh last seen 0");
            check(clock.elapsed_s(0.0) == 0.0, "clock: fresh elapsed 0");
            check(clock.total_play_s(0.0) == 0.0,
                  "clock: fresh total 0");
            check(clock.status_line(0.0) ==
                      "in-world 0:00:00, total 0:00:00",
                  "clock: fresh status line");
            check(clock.in_world_line(0.0) == "In-world: 0:00:00",
                  "clock: fresh in-world line");
            check(clock.total_line(0.0) == "Total play-time: 0:00:00",
                  "clock: fresh total line");
        }

        // One session: elapsed and total grow while running,
        // the stop banks the session and freezes the readout.
        {
            SessionClock clock;
            check(clock.start(100.0), "clock: start runs");
            check(clock.events().size() == 1,
                  "clock: start emits one event");
            check(clock.events()[0].kind ==
                      SessionClockEventKind::kStarted,
                  "clock: start event is kStarted");
            check(clock.events()[0].seconds == 0.0,
                  "clock: start event carries 0");
            check(std::string(SessionClock::event_name(
                      SessionClockEventKind::kStarted)) == "started",
                  "clock: event name started");
            check(clock.is_running(), "clock: running after start");
            check(clock.session_count() == 1,
                  "clock: session count 1 after start");
            check(clock.start_s() == 100.0, "clock: start time kept");
            check(near(clock.elapsed_s(160.0), 60.0),
                  "clock: elapsed 60 s mid-session");
            check(near(clock.total_play_s(160.0), 60.0),
                  "clock: total 60 s mid-session");
            check(clock.status_line(160.0) ==
                      "in-world 0:01:00, total 0:01:00",
                  "clock: status line mid-session");
            check(clock.in_world_line(160.0) == "In-world: 0:01:00",
                  "clock: in-world line mid-session");
            check(clock.stop(200.0), "clock: stop runs");
            check(clock.events().size() == 1,
                  "clock: stop emits one event");
            check(clock.events()[0].kind ==
                      SessionClockEventKind::kStopped,
                  "clock: stop event is kStopped");
            check(near(clock.events()[0].seconds, 100.0),
                  "clock: stop event carries 100 s");
            check(std::string(SessionClock::event_name(
                      SessionClockEventKind::kStopped)) == "stopped",
                  "clock: event name stopped");
            check(!clock.is_running(), "clock: not running after stop");
            check(near(clock.last_session_s(), 100.0),
                  "clock: last session 100 s");
            check(near(clock.elapsed_s(200.0), 100.0),
                  "clock: elapsed frozen at 100 s after stop");
            check(near(clock.total_play_s(200.0), 100.0),
                  "clock: total 100 s after stop");
            check(clock.status_line(300.0) ==
                      "in-world 0:01:40, total 0:01:40",
                  "clock: status line frozen after stop");
        }

        // A second session accumulates onto the first.
        {
            SessionClock clock;
            check(clock.start(100.0), "clock: second-run start runs");
            check(clock.stop(200.0), "clock: second-run stop runs");
            check(clock.start(300.0),
                  "clock: second session start runs");
            check(near(clock.elapsed_s(330.0), 30.0),
                  "clock: second session elapsed 30 s");
            check(near(clock.total_play_s(330.0), 130.0),
                  "clock: total 130 s across sessions");
            check(clock.stop(360.0), "clock: second session stop runs");
            check(clock.session_count() == 2,
                  "clock: session count 2 after two sessions");
            check(near(clock.last_session_s(), 60.0),
                  "clock: second session lasted 60 s");
            check(near(clock.total_play_s(360.0), 160.0),
                  "clock: total 160 s after two sessions");
            check(clock.status_line(360.0) ==
                      "in-world 0:01:00, total 0:02:40",
                  "clock: status line after two sessions");
        }

        // A zero-length session counts, with 0 s elapsed.
        {
            SessionClock clock;
            check(clock.start(400.0), "clock: zero-length start runs");
            check(clock.stop(400.0), "clock: zero-length stop runs");
            check(clock.session_count() == 1,
                  "clock: zero-length session counts");
            check(near(clock.events()[0].seconds, 0.0),
                  "clock: zero-length stop carries 0 s");
            check(near(clock.total_play_s(400.0), 0.0),
                  "clock: zero-length session adds nothing");
        }

        // Refusals: a bad clock or a bad state leaves the clock
        // untouched and emits no event.
        {
            SessionClock clock;
            check(clock.start(500.0), "clock: refusal-run start runs");
            check(!clock.start(510.0),
                  "clock: start while running refused");
            check(clock.events().empty(),
                  "clock: refused start emits nothing");
            check(clock.is_running(),
                  "clock: refused start leaves it running");
            check(clock.start_s() == 500.0,
                  "clock: refused start leaves the start alone");
            check(!clock.last_error().empty(),
                  "clock: refused start sets an error");
            check(!clock.start(
                      std::numeric_limits<double>::quiet_NaN()),
                  "clock: start NaN refused");
            check(!clock.start(-1.0), "clock: start negative refused");
            check(!clock.start(400.0),
                  "clock: start backwards refused");
            check(!clock.stop(
                      std::numeric_limits<double>::quiet_NaN()),
                  "clock: stop NaN refused");
            check(!clock.stop(-1.0), "clock: stop negative refused");
            check(!clock.stop(450.0),
                  "clock: stop backwards refused");
            check(clock.is_running(),
                  "clock: refused stops leave it running");
            check(!clock.reset(450.0),
                  "clock: reset backwards refused");
            check(clock.stop(600.0), "clock: refusal-run stop runs");
            check(!clock.stop(610.0),
                  "clock: stop with no session refused");
            check(clock.events().empty(),
                  "clock: refused stop emits nothing");
            check(near(clock.total_play_s(610.0), 100.0),
                  "clock: refused stop leaves the total alone");
        }

        // reset(): forgets the sessions and the total, then a
        // new session can start at the reset time.
        {
            SessionClock clock;
            check(clock.start(100.0), "clock: reset-run start runs");
            check(clock.stop(200.0), "clock: reset-run stop runs");
            check(clock.reset(600.0), "clock: reset runs");
            check(clock.events().size() == 1,
                  "clock: reset emits one event");
            check(clock.events()[0].kind ==
                      SessionClockEventKind::kReset,
                  "clock: reset event is kReset");
            check(std::string(SessionClock::event_name(
                      SessionClockEventKind::kReset)) == "reset",
                  "clock: event name reset");
            check(!clock.is_running(), "clock: reset stops the clock");
            check(clock.session_count() == 0,
                  "clock: reset clears the session count");
            check(near(clock.total_play_s(600.0), 0.0),
                  "clock: reset clears the total");
            check(near(clock.elapsed_s(600.0), 0.0),
                  "clock: reset clears the elapsed");
            check(!clock.start(599.0),
                  "clock: start before the reset refused");
            check(clock.start(600.0),
                  "clock: start at the reset time runs");
        }

        // set_total_play_s: the store's number becomes the
        // accumulated total, and a live session adds on top.
        {
            SessionClock clock;
            check(clock.set_total_play_s(3600.0),
                  "clock: set total runs");
            check(near(clock.total_play_s(0.0), 3600.0),
                  "clock: set total reads back");
            check(clock.start(10.0), "clock: set-total start runs");
            check(near(clock.total_play_s(70.0), 3660.0),
                  "clock: live session adds to the set total");
            check(clock.stop(70.0), "clock: set-total stop runs");
            check(near(clock.total_play_s(70.0), 3660.0),
                  "clock: set total banked after stop");
            check(!clock.set_total_play_s(
                      std::numeric_limits<double>::quiet_NaN()),
                  "clock: set total NaN refused");
            check(!clock.set_total_play_s(-5.0),
                  "clock: set total negative refused");
            check(near(clock.total_play_s(70.0), 3660.0),
                  "clock: refused set leaves the total alone");
            check(clock.start(100.0),
                  "clock: set-while-running start runs");
            check(clock.set_total_play_s(7200.0),
                  "clock: set total while running runs");
            check(near(clock.total_play_s(130.0), 7230.0),
                  "clock: set total while running adds live time");
        }

        // Read-only queries never refuse: a bad time reads
        // what is known for sure.
        {
            SessionClock clock;
            check(clock.start(100.0), "clock: readout start runs");
            check(clock.elapsed_s(
                      std::numeric_limits<double>::quiet_NaN()) == 0.0,
                  "clock: elapsed NaN reads 0");
            check(clock.elapsed_s(50.0) == 0.0,
                  "clock: elapsed before the start reads 0");
            check(clock.stop(200.0), "clock: readout stop runs");
            check(clock.total_play_s(
                      std::numeric_limits<double>::quiet_NaN()) == 100.0,
                  "clock: total NaN reads the banked total");
            check(clock.total_play_s(150.0) == 100.0,
                  "clock: total before last seen reads the banked total");
        }
    }

    // --- M8.6 persisted play-time --------------------------------------
    {
        const std::filesystem::path clock_tmp =
            unique_harness_dir("lpoculus_clock_harness");
        std::filesystem::remove_all(clock_tmp);
        std::filesystem::create_directories(clock_tmp);
        const std::string play_file =
            (clock_tmp / "play_time.txt").string();

        // Default path.
        check(!PlayTimeStore::default_play_time_path().empty(),
              "clock: default play-time path set");
        check(PlayTimeStore::default_play_time_path().find(
                  "play_time.txt") != std::string::npos,
              "clock: default play-time path named");

        // In-memory only: no file, save() fails, the total
        // still accumulates.
        {
            PlayTimeStore store;
            check(store.total_s() == 0.0,
                  "clock: in-memory store starts at 0");
            check(!store.save(), "clock: in-memory save refused");
            check(store.set_total_s(3600.0),
                  "clock: in-memory set total runs");
            check(store.total_s() == 3600.0,
                  "clock: in-memory total set");
            check(store.add_session_s(60.0),
                  "clock: in-memory add session runs");
            check(store.total_s() == 3660.0,
                  "clock: in-memory total accumulates");
            check(!store.add_session_s(-1.0),
                  "clock: in-memory negative add refused");
            check(store.total_s() == 3660.0,
                  "clock: refused add leaves the total alone");
            check(!store.set_total_s(
                      std::numeric_limits<double>::quiet_NaN()),
                  "clock: in-memory set total NaN refused");
            check(store.total_s() == 3660.0,
                  "clock: refused set leaves the total alone");
        }

        // Missing file starts at 0; saving writes one line;
        // a reload reads it back bit for bit.
        {
            PlayTimeStore store(play_file);
            check(store.total_s() == 0.0,
                  "clock: missing file starts at 0");
            check(store.file_path() == play_file,
                  "clock: file path kept");
            check(store.save(), "clock: save of 0 succeeds");
            check(std::filesystem::exists(play_file),
                  "clock: save creates the file");
            check(store.set_total_s(12345.678901234567),
                  "clock: set total with fractions runs");
            std::ifstream in(play_file);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(in, line)) lines.push_back(line);
            check(lines.size() == 1, "clock: file holds one line");
            if (lines.size() == 1) {
                check(lines[0].rfind("total_s=", 0) == 0,
                      "clock: line is the total");
                std::size_t used = 0;
                check(std::stod(lines[0].substr(
                          std::string("total_s=").size()), &used) ==
                          12345.678901234567,
                      "clock: total line parses back exactly");
            }
        }
        {
            PlayTimeStore reloaded(play_file);
            check(reloaded.total_s() == 12345.678901234567,
                  "clock: total survives reload exactly");
        }

        // Write-through: the file already holds the new total
        // after add_session_s, before any explicit save().
        {
            PlayTimeStore store(play_file);
            check(store.add_session_s(60.0),
                  "clock: add session writes through");
            PlayTimeStore reloaded(play_file);
            check(reloaded.total_s() == 12405.678901234567,
                  "clock: added session survives reload");
        }

        // Malformed lines are ignored; a bad value leaves the
        // stored total alone; a later valid line wins.
        {
            const std::string junk_file =
                (clock_tmp / "junk.txt").string();
            {
                std::ofstream out(junk_file, std::ios::trunc);
                out << "garbage\n";
                out << "=5\n";
                out << "total_s=junk\n";
                out << "total_s=90\n";
                out << "total_s=1.5junk\n";
                out << "unknown=42\n";
                out << "total_s=180\n";
            }
            PlayTimeStore store(junk_file);
            check(store.total_s() == 180.0,
                  "clock: later valid line wins over junk");
        }
        {
            const std::string neg_file =
                (clock_tmp / "negative.txt").string();
            {
                std::ofstream out(neg_file, std::ios::trunc);
                out << "total_s=90\n";
                out << "total_s=-5\n";
            }
            PlayTimeStore store(neg_file);
            check(store.total_s() == 90.0,
                  "clock: negative line leaves the total alone");
        }
        {
            const std::string bad_file =
                (clock_tmp / "badonly.txt").string();
            {
                std::ofstream out(bad_file, std::ios::trunc);
                out << "total_s=-10\n";
            }
            PlayTimeStore store(bad_file);
            check(store.total_s() == 0.0,
                  "clock: negative-only file starts at 0");
        }

        // End to end: a finished session's elapsed joins the
        // persisted total, and the next launch's clock picks
        // it up.
        {
            SessionClock clock;
            PlayTimeStore store(play_file);
            check(store.set_total_s(3600.0),
                  "clock: e2e set total runs");
            check(clock.set_total_play_s(store.total_s()),
                  "clock: e2e clock takes the stored total");
            check(clock.start(100.0), "clock: e2e start runs");
            check(clock.stop(200.0), "clock: e2e stop runs");
            check(store.add_session_s(clock.last_session_s()),
                  "clock: e2e session added to the store");
            check(store.total_s() == 3700.0,
                  "clock: e2e total 3700 s after the session");
            PlayTimeStore relaunched(play_file);
            SessionClock next_clock;
            check(next_clock.set_total_play_s(relaunched.total_s()),
                  "clock: e2e next clock takes the total");
            check(near(next_clock.total_play_s(0.0), 3700.0),
                  "clock: e2e next clock reads 3700 s");
            check(next_clock.status_line(0.0) ==
                      "in-world 0:00:00, total 1:01:40",
                  "clock: e2e next clock status line");
        }

        std::filesystem::remove_all(clock_tmp);
    }

    // --- M8.7 object context menu -----------------------------------------
    {
        // The menu is four fixed rows on the M7.1 panel pattern:
        // Touch / Sit here / Pay / Close. A picker's kContext
        // event opens it for one object; choosing an action
        // emits kAction and closes the menu (kClosed follows);
        // Close emits kClosed alone. Executing the action
        // waits on the lp_* object-action surface — the menu
        // only names the choice.
        auto row_v = [](int row) {
            // v at the middle of `row` (row 0 is the top row).
            return 1.0 - (static_cast<double>(row) + 0.5) / 4.0;
        };
        const std::string kChair =
            "00000000-0000-0000-0000-000000000001";
        const std::string kLamp =
            "00000000-0000-0000-0000-000000000002";

        // Default geometry + names.
        check(near(default_context_menu_panel().width_m, 0.9),
              "context: default panel 0.9 m wide");
        check(near(default_context_menu_panel().height_m, 0.4),
              "context: default panel 0.4 m high");
        check(near3(default_context_menu_panel().center, 1.5, 0.0, 1.6),
              "context: default panel centre 1.5 m out, 1.6 m up");
        check(default_context_menu_panel().id == 0,
              "context: default panel id 0");
        check(std::string(ObjectContextMenu::event_name(
                  ContextMenuEventKind::kOpened)) == "opened",
              "context: event name opened");
        check(std::string(ObjectContextMenu::event_name(
                  ContextMenuEventKind::kAction)) == "action",
              "context: event name action");
        check(std::string(ObjectContextMenu::event_name(
                  ContextMenuEventKind::kClosed)) == "closed",
              "context: event name closed");
        check(std::string(ObjectContextMenu::event_name(
                  static_cast<ContextMenuEventKind>(99))) == "unknown",
              "context: event name unknown");
        check(std::string(ObjectContextMenu::row_kind_name(
                  ContextMenuRowKind::kTouch)) == "touch",
              "context: row kind name touch");
        check(std::string(ObjectContextMenu::row_kind_name(
                  ContextMenuRowKind::kSit)) == "sit",
              "context: row kind name sit");
        check(std::string(ObjectContextMenu::row_kind_name(
                  ContextMenuRowKind::kPay)) == "pay",
              "context: row kind name pay");
        check(std::string(ObjectContextMenu::row_kind_name(
                  ContextMenuRowKind::kClose)) == "close",
              "context: row kind name close");
        check(std::string(ObjectContextMenu::row_kind_name(
                  ContextMenuRowKind::kInvalid)) == "invalid",
              "context: row kind name invalid");
        check(std::string(ObjectContextMenu::action_name(
                  ContextAction::kTouch)) == "touch",
              "context: action name touch");
        check(std::string(ObjectContextMenu::action_name(
                  ContextAction::kSit)) == "sit",
              "context: action name sit");
        check(std::string(ObjectContextMenu::action_name(
                  ContextAction::kPay)) == "pay",
              "context: action name pay");
        check(std::string(ObjectContextMenu::action_name(
                  ContextAction::kInvalid)) == "invalid",
              "context: action name invalid");

        // Invalid construction refuses every call.
        {
            UiPanel bad = default_context_menu_panel();
            bad.width_m = 0.0;
            ObjectContextMenu menu(bad);
            check(!menu.is_valid(), "context: bad panel invalid");
            check(menu.row_count() == 0, "context: bad panel 0 rows");
            check(menu.row_label(0).empty(),
                  "context: bad panel empty label");
            check(!menu.open(kChair), "context: bad panel open refused");
            check(!menu.close(), "context: bad panel close refused");
            check(!menu.set_available(ContextAction::kPay, false),
                  "context: bad panel set_available refused");
            check(!menu.is_available(ContextAction::kPay),
                  "context: bad panel is_available false");
            check(menu.summary_line() == "menu: closed",
                  "context: bad panel summary closed");
            check(!menu.handle_click(0.5, row_v(0)),
                  "context: bad panel click refused");
            PickEvent context;
            context.kind = PickEventKind::kContext;
            context.object_id = kChair;
            check(!menu.handle_pick_event(context),
                  "context: bad panel pick event refused");
        }

        // A fresh menu is closed: four fixed rows, all actions
        // available, no object, summary "closed".
        {
            ObjectContextMenu menu;
            check(menu.is_valid(), "context: fresh valid");
            check(!menu.is_open(), "context: fresh closed");
            check(!menu.visible(), "context: fresh not visible");
            check(menu.object_id().empty(), "context: fresh no object");
            check(menu.row_count() == 4, "context: fresh 4 rows");
            check(menu.row_kind(0) == ContextMenuRowKind::kTouch,
                  "context: row 0 touch");
            check(menu.row_kind(1) == ContextMenuRowKind::kSit,
                  "context: row 1 sit");
            check(menu.row_kind(2) == ContextMenuRowKind::kPay,
                  "context: row 2 pay");
            check(menu.row_kind(3) == ContextMenuRowKind::kClose,
                  "context: row 3 close");
            check(menu.row_kind(-1) == ContextMenuRowKind::kInvalid,
                  "context: row -1 invalid");
            check(menu.row_kind(4) == ContextMenuRowKind::kInvalid,
                  "context: row 4 invalid");
            check(menu.action_for_row(0) == ContextAction::kTouch,
                  "context: action row 0 touch");
            check(menu.action_for_row(1) == ContextAction::kSit,
                  "context: action row 1 sit");
            check(menu.action_for_row(2) == ContextAction::kPay,
                  "context: action row 2 pay");
            check(menu.action_for_row(3) == ContextAction::kInvalid,
                  "context: close row has no action");
            check(menu.action_for_row(4) == ContextAction::kInvalid,
                  "context: row 4 no action");
            check(menu.row_label(0) == "Touch",
                  "context: touch label");
            check(menu.row_label(1) == "Sit here",
                  "context: sit label");
            check(menu.row_label(2) == "Pay", "context: pay label");
            check(menu.row_label(3) == "Close",
                  "context: close label");
            check(menu.row_label(-1).empty(),
                  "context: label -1 empty");
            check(menu.row_label(4).empty(), "context: label 4 empty");
            check(menu.is_available(ContextAction::kTouch),
                  "context: touch available by default");
            check(menu.is_available(ContextAction::kSit),
                  "context: sit available by default");
            check(menu.is_available(ContextAction::kPay),
                  "context: pay available by default");
            check(!menu.is_available(ContextAction::kInvalid),
                  "context: invalid action never available");
            check(!menu.set_available(ContextAction::kInvalid, false),
                  "context: set invalid action refused");
            check(menu.summary_line() == "menu: closed",
                  "context: closed summary");
            check(!menu.close(), "context: close when closed refused");
            check(!menu.open(""), "context: empty id open refused");
            check(!menu.is_open(), "context: refused open stays closed");
            check(!menu.handle_click(0.5, row_v(0)),
                  "context: click when closed refused");
        }

        // row_at: boundaries belong to the row below, and the
        // out-of-range / NaN cases map to no row.
        {
            ObjectContextMenu menu;
            check(menu.row_at(1.0) == 0, "context: v 1.0 row 0");
            check(menu.row_at(0.0) == 3, "context: v 0.0 row 3");
            check(menu.row_at(0.75) == 1,
                  "context: v 0.75 boundary row 1");
            check(menu.row_at(0.5) == 2, "context: v 0.5 boundary row 2");
            check(menu.row_at(0.25) == 3,
                  "context: v 0.25 boundary row 3");
            check(menu.row_at(0.875) == 0,
                  "context: v 0.875 row 0");
            check(menu.row_at(-0.1) == -1, "context: v -0.1 no row");
            check(menu.row_at(1.1) == -1, "context: v 1.1 no row");
            check(menu.row_at(std::numeric_limits<double>::quiet_NaN()) == -1,
                  "context: v NaN no row");
        }

        // Open / close: opening emits kOpened, closing emits
        // kClosed, and retargeting replaces the object.
        {
            ObjectContextMenu menu;
            check(menu.open(kChair), "context: open runs");
            check(menu.is_open(), "context: open is open");
            check(menu.visible(), "context: open is visible");
            check(menu.object_id() == kChair,
                  "context: open object id");
            check(menu.events().size() == 1,
                  "context: open one event");
            check(menu.events()[0].kind == ContextMenuEventKind::kOpened,
                  "context: open event kind");
            check(menu.events()[0].object_id == kChair,
                  "context: open event object");
            check(menu.summary_line() ==
                      "menu: " + kChair + " (touch, sit, pay)",
                  "context: open summary lists actions");
            check(menu.close(), "context: close runs");
            check(!menu.is_open(), "context: close is closed");
            check(menu.object_id().empty(),
                  "context: close clears object");
            check(menu.events().size() == 1,
                  "context: close one event");
            check(menu.events()[0].kind == ContextMenuEventKind::kClosed,
                  "context: close event kind");
            check(menu.events()[0].object_id == kChair,
                  "context: close event object");
            check(menu.summary_line() == "menu: closed",
                  "context: closed summary again");
            // Retarget: opening while open replaces the object
            // and emits kOpened again.
            check(menu.open(kChair), "context: retarget open runs");
            check(menu.open(kLamp), "context: retarget second runs");
            check(menu.object_id() == kLamp,
                  "context: retarget object replaced");
            check(menu.events().size() == 1,
                  "context: retarget one event");
            check(menu.events()[0].kind == ContextMenuEventKind::kOpened,
                  "context: retarget event kind");
            check(menu.events()[0].object_id == kLamp,
                  "context: retarget event object");
            check(menu.close(), "context: retarget close runs");
        }

        // Availability: the app narrows what the object offers;
        // an unavailable row is labelled and its click is
        // refused, and opening resets availability so a stale
        // refusal never leaks to the next object.
        {
            ObjectContextMenu menu;
            check(menu.open(kChair), "context: avail open runs");
            check(menu.set_available(ContextAction::kPay, false),
                  "context: avail pay off runs");
            check(!menu.is_available(ContextAction::kPay),
                  "context: avail pay off");
            check(menu.row_label(2) == "Pay (unavailable)",
                  "context: avail pay label");
            check(menu.row_label(0) == "Touch",
                  "context: avail touch label unchanged");
            check(menu.summary_line() ==
                      "menu: " + kChair + " (touch, sit)",
                  "context: avail summary omits pay");
            check(!menu.handle_click(0.5, row_v(2)),
                  "context: avail pay click refused");
            check(menu.is_open(),
                  "context: avail refused click stays open");
            check(menu.events().empty(),
                  "context: avail refused click no event");
            check(menu.set_available(ContextAction::kPay, true),
                  "context: avail pay on runs");
            check(menu.is_available(ContextAction::kPay),
                  "context: avail pay on again");
            check(menu.row_label(2) == "Pay",
                  "context: avail pay label restored");
            // All three off: the summary says so, and only
            // Close still works.
            check(menu.set_available(ContextAction::kTouch, false),
                  "context: avail touch off runs");
            check(menu.set_available(ContextAction::kSit, false),
                  "context: avail sit off runs");
            check(menu.set_available(ContextAction::kPay, false),
                  "context: avail pay off again runs");
            check(menu.summary_line() ==
                      "menu: " + kChair + " (no actions)",
                  "context: avail none summary");
            check(!menu.handle_click(0.5, row_v(0)),
                  "context: avail touch off click refused");
            check(menu.handle_click(0.5, row_v(3)),
                  "context: avail Close still runs");
            check(!menu.is_open(),
                  "context: avail Close hides menu");
            // A fresh open resets availability: the next
            // object offers everything again until the app
            // narrows it.
            check(menu.open(kLamp), "context: avail reopen runs");
            check(menu.is_available(ContextAction::kTouch),
                  "context: avail reopen touch available");
            check(menu.is_available(ContextAction::kSit),
                  "context: avail reopen sit available");
            check(menu.is_available(ContextAction::kPay),
                  "context: avail reopen pay available");
            check(menu.row_label(2) == "Pay",
                  "context: avail reopen pay label");
            check(menu.close(), "context: avail reopen close runs");
        }

        // Clicks: an action row emits kAction then kClosed
        // and closes the menu; Close emits kClosed alone.
        {
            ObjectContextMenu menu;
            check(menu.open(kChair), "context: click open runs");
            check(menu.handle_click(0.5, row_v(0)),
                  "context: click Touch runs");
            check(!menu.is_open(),
                  "context: click Touch closes menu");
            check(menu.events().size() == 2,
                  "context: click Touch two events");
            check(menu.events()[0].kind == ContextMenuEventKind::kAction,
                  "context: click Touch first event action");
            check(menu.events()[0].action == ContextAction::kTouch,
                  "context: click Touch action kind");
            check(menu.events()[0].object_id == kChair,
                  "context: click Touch action object");
            check(menu.events()[1].kind == ContextMenuEventKind::kClosed,
                  "context: click Touch second event closed");
            check(menu.events()[1].object_id == kChair,
                  "context: click Touch closed object");
            check(menu.open(kChair), "context: click reopen runs");
            check(menu.handle_click(0.5, row_v(1)),
                  "context: click Sit runs");
            check(menu.events().size() == 2,
                  "context: click Sit two events");
            check(menu.events()[0].action == ContextAction::kSit,
                  "context: click Sit action kind");
            check(menu.open(kChair), "context: click reopen again runs");
            check(menu.handle_click(0.5, row_v(2)),
                  "context: click Pay runs");
            check(menu.events()[0].action == ContextAction::kPay,
                  "context: click Pay action kind");
            check(menu.open(kChair), "context: click Close open runs");
            check(menu.handle_click(0.5, row_v(3)),
                  "context: click Close runs");
            check(!menu.is_open(), "context: click Close hides menu");
            check(menu.events().size() == 1,
                  "context: click Close one event");
            check(menu.events()[0].kind == ContextMenuEventKind::kClosed,
                  "context: click Close event kind");
        }

        // Refused clicks leave the menu open and alone.
        {
            ObjectContextMenu menu;
            check(menu.open(kChair), "context: refused open runs");
            check(!menu.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.5),
                  "context: refused NaN u");
            check(!menu.handle_click(
                      0.5, std::numeric_limits<double>::quiet_NaN()),
                  "context: refused NaN v");
            check(!menu.handle_click(0.5, 1.5),
                  "context: refused v outside");
            check(menu.is_open(), "context: refused clicks stay open");
            check(menu.object_id() == kChair,
                  "context: refused clicks keep object");
            // A refused click clears the event list (the
            // family pattern: events() is this click's
            // events, and a refused click has none) — the
            // kOpened event from open() is gone with it.
            check(menu.events().empty(),
                  "context: refused clicks leave no events");
            check(menu.close(), "context: refused close runs");
        }

        // handle_ui_event wiring: only a click on this
        // panel's id, with finite coordinates inside [0, 1].
        {
            ObjectContextMenu menu(default_context_menu_panel(7));
            check(menu.open(kChair), "context: ui open runs");
            UiEvent press;
            press.kind = UiEventKind::kPress;
            press.panel_id = 7;
            press.u = 0.5;
            press.v = row_v(0);
            check(!menu.handle_ui_event(press),
                  "context: ui press ignored");
            check(menu.is_open(), "context: ui press stays open");
            UiEvent other;
            other.kind = UiEventKind::kClick;
            other.panel_id = 8;
            other.u = 0.5;
            other.v = row_v(0);
            check(!menu.handle_ui_event(other),
                  "context: ui other panel ignored");
            check(menu.is_open(), "context: ui other stays open");
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 7;
            click.u = 0.5;
            click.v = row_v(1);
            check(menu.handle_ui_event(click), "context: ui click runs");
            check(menu.events().size() == 2,
                  "context: ui click two events");
            check(menu.events()[0].action == ContextAction::kSit,
                  "context: ui click action sit");
            UiEvent bad_v = click;
            bad_v.v = 1.5;
            check(menu.open(kChair), "context: ui reopen runs");
            check(!menu.handle_ui_event(bad_v),
                  "context: ui v outside refused");
            UiEvent nan_u = click;
            nan_u.u = std::numeric_limits<double>::quiet_NaN();
            check(!menu.handle_ui_event(nan_u),
                  "context: ui NaN u refused");
            check(menu.close(), "context: ui close runs");
        }

        // handle_pick_event wiring: only a kContext event
        // opens the menu, for the event's object.
        {
            ObjectContextMenu menu;
            PickEvent click;
            click.kind = PickEventKind::kClick;
            click.object_id = kChair;
            check(!menu.handle_pick_event(click),
                  "context: pick click ignored");
            check(!menu.is_open(),
                  "context: pick click stays closed");
            PickEvent context;
            context.kind = PickEventKind::kContext;
            context.object_id = "";
            check(!menu.handle_pick_event(context),
                  "context: pick empty id refused");
            context.object_id = kChair;
            check(menu.handle_pick_event(context),
                  "context: pick context opens");
            check(menu.is_open(), "context: pick context is open");
            check(menu.object_id() == kChair,
                  "context: pick context object");
            check(menu.events().size() == 1,
                  "context: pick context one event");
            check(menu.events()[0].kind == ContextMenuEventKind::kOpened,
                  "context: pick context event kind");
            check(menu.close(), "context: pick close runs");
        }

        // End to end: the picker emits kContext for a
        // squeeze-click on an object, the menu opens for it,
        // and a laser-pointer click on the Touch row chooses
        // the action and closes the menu.
        {
            ObjectPicker picker;
            PickableObject chair;
            chair.id = kChair;
            chair.center[0] = 2.0;
            chair.center[1] = 0.0;
            chair.center[2] = 1.6;
            chair.radius_m = 0.5;
            check(picker.add_object(chair), "context: e2e add runs");
            const double origin[3] = {0.0, 0.0, 1.6};
            const double aim[3] = {1.0, 0.0, 0.0};
            check(picker.update(origin, aim, false, false),
                  "context: e2e aim runs");
            check(picker.update(origin, aim, true, true),
                  "context: e2e squeeze press runs");
            check(picker.update(origin, aim, false, true),
                  "context: e2e squeeze release runs");
            bool saw_context = false;
            std::string context_id;
            for (const PickEvent& event : picker.events()) {
                if (event.kind == PickEventKind::kContext) {
                    saw_context = true;
                    context_id = event.object_id;
                }
            }
            check(saw_context, "context: e2e picker emits context");
            check(context_id == kChair,
                  "context: e2e context object is the chair");
            ObjectContextMenu menu(default_context_menu_panel(11));
            PickEvent context_event;
            context_event.kind = PickEventKind::kContext;
            context_event.object_id = context_id;
            check(menu.handle_pick_event(context_event),
                  "context: e2e menu opens from the picker");
            check(menu.is_open(), "context: e2e menu is open");
            // The pointer aims at the Touch row: the panel
            // centre is (1.5, 0, 1.6), 0.9 m wide, 0.4 m
            // high, so the middle of row 0 sits at
            // (1.5, 0, 1.75) — v 0.875 — and the ray from the
            // origin through it is (1.5, 0, 0.15).
            UiPointer pointer;
            check(pointer.add_panel(menu.panel()),
                  "context: e2e pointer add panel runs");
            const double ray_origin[3] = {0.0, 0.0, 1.6};
            const double ray_dir[3] = {1.5, 0.0, 0.15};
            check(pointer.update(ray_origin, ray_dir, false),
                  "context: e2e pointer aim runs");
            check(pointer.hover().panel_id == 11,
                  "context: e2e pointer hovers the menu");
            check(near(pointer.hover().v, 0.875),
                  "context: e2e pointer hover v is the Touch row");
            check(pointer.update(ray_origin, ray_dir, true),
                  "context: e2e pointer press runs");
            check(pointer.update(ray_origin, ray_dir, false),
                  "context: e2e pointer release runs");
            bool saw_click = false;
            UiEvent click_event;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) {
                    saw_click = true;
                    click_event = event;
                }
            }
            check(saw_click, "context: e2e pointer emits click");
            check(click_event.panel_id == 11,
                  "context: e2e click is on the menu");
            check(menu.handle_ui_event(click_event),
                  "context: e2e menu takes the click");
            check(!menu.is_open(), "context: e2e menu closed");
            check(menu.events().size() == 2,
                  "context: e2e two events");
            check(menu.events()[0].kind == ContextMenuEventKind::kAction,
                  "context: e2e first event action");
            check(menu.events()[0].action == ContextAction::kTouch,
                  "context: e2e action is touch");
            check(menu.events()[0].object_id == kChair,
                  "context: e2e action object is the chair");
            check(menu.events()[1].kind == ContextMenuEventKind::kClosed,
                  "context: e2e second event closed");
        }
    }

    // --- M9.1 in-VR chat panel --------------------------------------------
    {
        // The M4 ChatLog as rows on the M7.1 panel pattern: one
        // row per recent message (oldest first), then a Type
        // row that asks the app to open the M6 keyboard, then
        // Close. Opening the panel marks the log read (the
        // unread badge clears); message rows are read-only.
        auto row_v = [](int row, int count) {
            // v at the middle of `row` (row 0 is the top row).
            return 1.0 -
                   (static_cast<double>(row) + 0.5) /
                       static_cast<double>(count);
        };
        auto post = [](ChatLog& log, const std::string& id,
                       const std::string& name,
                       const std::string& text, bool self,
                       double now_s) {
            ChatMessage message;
            message.agent_id = id;
            message.display_name = name;
            message.text = text;
            message.from_self = self;
            return log.post(message, now_s);
        };
        const std::string kAda =
            "00000000-0000-0000-0000-000000000001";
        const std::string kBo =
            "00000000-0000-0000-0000-000000000002";
        const std::string kMe =
            "00000000-0000-0000-0000-000000000003";

        // Default geometry + names.
        check(near(default_chat_panel().width_m, 0.9),
              "chatpanel: default panel 0.9 m wide");
        check(near(default_chat_panel().height_m, 0.3),
              "chatpanel: default panel 0.3 m high (Search + Type + Close)");
        check(near3(default_chat_panel().center, 1.5, 0.0, 1.6),
              "chatpanel: default panel centre 1.5 m out, 1.6 m up");
        check(default_chat_panel().id == 0,
              "chatpanel: default panel id 0");
        check(std::string(ChatPanel::event_name(
                  ChatPanelEventKind::kOpened)) == "opened",
              "chatpanel: event name opened");
        check(std::string(ChatPanel::event_name(
                  ChatPanelEventKind::kTypeRequested)) ==
                  "type requested",
              "chatpanel: event name type requested");
        check(std::string(ChatPanel::event_name(
                  ChatPanelEventKind::kClosed)) == "closed",
              "chatpanel: event name closed");
        check(std::string(ChatPanel::event_name(
                  ChatPanelEventKind::kSearchRequested)) ==
                  "search requested",
              "chatpanel: event name search requested");
        check(std::string(ChatPanel::event_name(
                  ChatPanelEventKind::kSearchSet)) == "search set",
              "chatpanel: event name search set");
        check(std::string(ChatPanel::event_name(
                  ChatPanelEventKind::kSearchCleared)) ==
                  "search cleared",
              "chatpanel: event name search cleared");
        check(std::string(ChatPanel::event_name(
                  static_cast<ChatPanelEventKind>(99))) == "unknown",
              "chatpanel: event name unknown");
        check(std::string(ChatPanel::row_kind_name(
                  ChatPanelRowKind::kMessage)) == "message",
              "chatpanel: row kind name message");
        check(std::string(ChatPanel::row_kind_name(
                  ChatPanelRowKind::kType)) == "type",
              "chatpanel: row kind name type");
        check(std::string(ChatPanel::row_kind_name(
                  ChatPanelRowKind::kClose)) == "close",
              "chatpanel: row kind name close");
        check(std::string(ChatPanel::row_kind_name(
                  ChatPanelRowKind::kSearch)) == "search",
              "chatpanel: row kind name search");
        check(std::string(ChatPanel::row_kind_name(
                  ChatPanelRowKind::kInvalid)) == "invalid",
              "chatpanel: row kind name invalid");
        check(valid_chat_panel_config(ChatPanelConfig()),
              "chatpanel: default config valid");
        check(!valid_chat_panel_config(
                  ChatPanelConfig{0}),
              "chatpanel: max_rows 0 invalid");
        check(!valid_chat_panel_config(
                  ChatPanelConfig{101}),
              "chatpanel: max_rows 101 invalid");

        // Invalid panels refuse everything.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanel null_log(nullptr, &keyboard);
            check(!null_log.is_valid(),
                  "chatpanel: null log invalid");
            check(null_log.row_count() == 0,
                  "chatpanel: null log row count 0");
            check(!null_log.show(), "chatpanel: null log show refused");
            check(!null_log.handle_click(0.5, 0.5),
                  "chatpanel: null log click refused");
            check(null_log.summary_line() == "chat: invalid",
                  "chatpanel: null log summary invalid");
            ChatPanel bad_config(&log, &keyboard,
                                 ChatPanelConfig{0});
            check(!bad_config.is_valid(),
                  "chatpanel: bad config invalid");
            UiPanel bad = default_chat_panel();
            bad.height_m = 0.0;
            ChatPanel bad_panel(&log, &keyboard, bad);
            check(!bad_panel.is_valid(),
                  "chatpanel: zero-height panel invalid");
        }

        // Empty log: Search + Type + Close only.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanel panel(&log, &keyboard, default_chat_panel(1));
            check(panel.is_valid(), "chatpanel: empty panel valid");
            check(panel.row_count() == 3,
                  "chatpanel: empty log 3 rows");
            check(panel.row_kind(0) == ChatPanelRowKind::kSearch,
                  "chatpanel: empty row 0 is Search");
            check(panel.row_kind(1) == ChatPanelRowKind::kType,
                  "chatpanel: empty row 1 is Type");
            check(panel.row_kind(2) == ChatPanelRowKind::kClose,
                  "chatpanel: empty row 2 is Close");
            check(panel.row_kind(3) == ChatPanelRowKind::kInvalid,
                  "chatpanel: empty row 3 invalid");
            check(panel.row_kind(-1) == ChatPanelRowKind::kInvalid,
                  "chatpanel: empty row -1 invalid");
            check(panel.row_label(0) == "Search... (no filter)",
                  "chatpanel: empty Search label no filter");
            check(panel.row_label(1) == "Type...",
                  "chatpanel: empty Type label");
            check(panel.row_label(2) == "Close",
                  "chatpanel: empty Close label");
            check(panel.row_label(3).empty(),
                  "chatpanel: empty out-of-range label empty");
            check(near(panel.panel().height_m, 0.3),
                  "chatpanel: empty height 0.3 m");
            check(panel.unread_badge().empty(),
                  "chatpanel: empty unread badge empty");
            check(panel.draft_line().empty(),
                  "chatpanel: empty draft line empty");
            check(panel.filter_line().empty(),
                  "chatpanel: empty filter line empty");
            check(panel.search_query().empty(),
                  "chatpanel: empty search query empty");
            check(!panel.is_filtering(),
                  "chatpanel: empty not filtering");
            check(panel.summary_line() ==
                      "chat: 0 messages (0 unread)",
                  "chatpanel: empty summary line");
        }

        // Messages: order, labels, self prefix, truncation.
        {
            ChatLog log;
            VrKeyboard keyboard;
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatpanel: post Ada runs");
            check(post(log, kBo, "Bo", "hi there", false, 101.0),
                  "chatpanel: post Bo runs");
            check(post(log, kMe, "Me", "hey", true, 102.0),
                  "chatpanel: post self runs");
            ChatPanel panel(&log, &keyboard, default_chat_panel(2));
            check(panel.row_count() == 6,
                  "chatpanel: 3 messages 6 rows");
            check(panel.row_kind(0) == ChatPanelRowKind::kMessage,
                  "chatpanel: row 0 is message");
            check(panel.row_kind(3) == ChatPanelRowKind::kSearch,
                  "chatpanel: row 3 is Search");
            check(panel.row_kind(4) == ChatPanelRowKind::kType,
                  "chatpanel: row 4 is Type");
            check(panel.row_kind(5) == ChatPanelRowKind::kClose,
                  "chatpanel: row 5 is Close");
            check(panel.row_label(0) == "Ada: hello",
                  "chatpanel: label row 0 Ada");
            check(panel.row_label(1) == "Bo: hi there",
                  "chatpanel: label row 1 Bo");
            check(panel.row_label(2) == "You: hey",
                  "chatpanel: label row 2 self You");
            check(panel.unread_badge() == "3 unread",
                  "chatpanel: unread badge 3");
            check(panel.summary_line() ==
                      "chat: 3 messages (3 unread)",
                  "chatpanel: summary 3 messages 3 unread");
            // A long message truncates to 80 chars with "...".
            const std::string long_text(100, 'x');
            check(post(log, kAda, "Ada", long_text, false, 103.0),
                  "chatpanel: post long runs");
            check(panel.row_count() == 7,
                  "chatpanel: long message 7 rows");
            const std::string label = panel.row_label(3);
            check(label.size() == 80,
                  "chatpanel: long label truncated to 80");
            check(label.substr(label.size() - 3) == "...",
                  "chatpanel: long label ends with ellipsis");
            check(label.substr(0, 5) == "Ada: ",
                  "chatpanel: long label keeps the prefix");
            // Prune drops the oldest; the panel follows live.
            check(log.prune(100.0 + 300.0 + 1.0) == 1,
                  "chatpanel: prune drops one");
            panel.refresh();
            check(panel.row_count() == 6,
                  "chatpanel: pruned row count 6");
            check(panel.row_label(0) == "Bo: hi there",
                  "chatpanel: pruned first row is Bo");
        }

        // max_rows caps the listing to the most recent.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanelConfig config;
            config.max_rows = 2;
            ChatPanel panel(&log, &keyboard, default_chat_panel(3),
                            config);
            check(post(log, kAda, "Ada", "one", false, 100.0),
                  "chatpanel: cap post one runs");
            check(post(log, kBo, "Bo", "two", false, 101.0),
                  "chatpanel: cap post two runs");
            check(post(log, kAda, "Ada", "three", false, 102.0),
                  "chatpanel: cap post three runs");
            check(panel.row_count() == 5,
                  "chatpanel: cap row count 5");
            check(panel.row_label(0) == "Bo: two",
                  "chatpanel: cap oldest listed is two");
            check(panel.row_label(1) == "Ada: three",
                  "chatpanel: cap newest listed is three");
            panel.refresh();
            check(near(panel.panel().height_m, 0.5),
                  "chatpanel: cap height follows rows");
        }

        // show() marks the log read; hide() hides; show()
        // on a visible panel still marks read.
        {
            ChatLog log;
            VrKeyboard keyboard;
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatpanel: show post runs");
            check(post(log, kBo, "Bo", "hi", false, 101.0),
                  "chatpanel: show post two runs");
            ChatPanel panel(&log, &keyboard, default_chat_panel(4));
            panel.set_visible(false);
            check(!panel.visible(), "chatpanel: hidden to start");
            check(panel.show(), "chatpanel: show runs");
            check(panel.visible(), "chatpanel: visible after show");
            check(log.unread_count() == 0,
                  "chatpanel: show marks log read");
            check(panel.unread_badge().empty(),
                  "chatpanel: badge empty after show");
            check(panel.events().size() == 1,
                  "chatpanel: show one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kOpened,
                  "chatpanel: show event opened");
            check(post(log, kAda, "Ada", "again", false, 102.0),
                  "chatpanel: show post again runs");
            check(log.unread_count() == 1,
                  "chatpanel: new message unread again");
            check(panel.show(), "chatpanel: show again runs");
            check(log.unread_count() == 0,
                  "chatpanel: show again marks read");
            check(panel.hide(), "chatpanel: hide runs");
            check(!panel.visible(), "chatpanel: hidden after hide");
            check(panel.events().size() == 1,
                  "chatpanel: hide one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kClosed,
                  "chatpanel: hide event closed");
            check(!panel.hide(), "chatpanel: hide twice refused");
            check(!panel.handle_click(0.5, 0.5),
                  "chatpanel: click while hidden refused");
            check(panel.last_error() == "panel is hidden",
                  "chatpanel: hidden click error");
        }

        // Clicks: message rows refused, Search asks for the
        // keyboard, Type asks for the keyboard, Close hides.
        {
            ChatLog log;
            VrKeyboard keyboard;
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatpanel: click post runs");
            ChatPanel panel(&log, &keyboard, default_chat_panel(5));
            const int count = panel.row_count();
            check(count == 4, "chatpanel: click panel 4 rows");
            check(!panel.handle_click(0.5, row_v(0, count)),
                  "chatpanel: message click refused");
            check(panel.last_error() == "message rows are not clickable",
                  "chatpanel: message click error");
            check(panel.events().empty(),
                  "chatpanel: refused click no events");
            // No filter attached: the Search row is refused.
            check(panel.row_label(1) == "Search... (no filter)",
                  "chatpanel: click Search label no filter");
            check(!panel.handle_click(0.5, row_v(1, count)),
                  "chatpanel: Search click without filter refused");
            check(panel.last_error() == "no filter attached",
                  "chatpanel: Search click no-filter error");
            check(panel.events().empty(),
                  "chatpanel: refused Search click no events");
            check(panel.handle_click(0.5, row_v(2, count)),
                  "chatpanel: Type click runs");
            check(panel.events().size() == 1,
                  "chatpanel: Type click one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kTypeRequested,
                  "chatpanel: Type event type requested");
            check(panel.visible(), "chatpanel: Type keeps panel open");
            check(panel.handle_click(0.5, row_v(3, count)),
                  "chatpanel: Close click runs");
            check(!panel.visible(), "chatpanel: Close hides panel");
            check(panel.events().size() == 1,
                  "chatpanel: Close click one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kClosed,
                  "chatpanel: Close event closed");
            // Bad coordinates refused.
            check(panel.show(), "chatpanel: reshow runs");
            check(!panel.handle_click(0.5, 1.5),
                  "chatpanel: v above panel refused");
            check(!panel.handle_click(0.5, -0.5),
                  "chatpanel: v below panel refused");
            check(!panel.handle_click(0.5,
                                      std::numeric_limits<double>::quiet_NaN()),
                  "chatpanel: NaN v refused");
        }

        // row_at: the family boundary convention + epsilon.
        {
            ChatLog log;
            VrKeyboard keyboard;
            check(post(log, kAda, "Ada", "a", false, 100.0),
                  "chatpanel: rowat post one runs");
            check(post(log, kBo, "Bo", "b", false, 101.0),
                  "chatpanel: rowat post two runs");
            check(post(log, kMe, "Me", "c", true, 102.0),
                  "chatpanel: rowat post three runs");
            ChatPanel panel(&log, &keyboard, default_chat_panel(6));
            check(panel.row_count() == 6,
                  "chatpanel: rowat 6 rows");
            check(panel.row_at(1.0) == 0,
                  "chatpanel: rowat v 1.0 row 0");
            check(panel.row_at(0.0) == 5,
                  "chatpanel: rowat v 0.0 last row");
            check(panel.row_at(0.9) == 0,
                  "chatpanel: rowat v 0.9 row 0");
            check(panel.row_at(0.8) == 1,
                  "chatpanel: rowat v 0.8 row 1 (epsilon)");
            check(panel.row_at(0.6) == 2,
                  "chatpanel: rowat v 0.6 row 2");
            check(panel.row_at(0.5) == 3,
                  "chatpanel: rowat v 0.5 Search row");
            check(panel.row_at(0.4) == 3,
                  "chatpanel: rowat v 0.4 Search row");
            check(panel.row_at(0.2) == 4,
                  "chatpanel: rowat v 0.2 Type row");
            check(panel.row_at(0.1) == 5,
                  "chatpanel: rowat v 0.1 Close row");
            check(panel.row_at(1.5) == -1,
                  "chatpanel: rowat v 1.5 invalid");
            check(panel.row_at(-0.5) == -1,
                  "chatpanel: rowat v -0.5 invalid");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "chatpanel: rowat NaN invalid");
        }

        // No keyboard: the Type row is refused, labelled so.
        {
            ChatLog log;
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatpanel: nokey post runs");
            ChatPanel panel(&log, nullptr, default_chat_panel(7));
            check(panel.is_valid(),
                  "chatpanel: null keyboard still valid");
            check(panel.row_label(1) == "Search... (no keyboard)",
                  "chatpanel: nokey Search label");
            check(panel.row_label(2) == "Type... (no keyboard)",
                  "chatpanel: nokey Type label");
            check(!panel.handle_click(0.5, row_v(1, 4)),
                  "chatpanel: nokey Search click refused");
            check(panel.last_error() == "no keyboard attached",
                  "chatpanel: nokey Search error");
            check(!panel.handle_click(0.5, row_v(2, 4)),
                  "chatpanel: nokey Type click refused");
            check(panel.last_error() == "no keyboard attached",
                  "chatpanel: nokey Type error");
            check(panel.visible(),
                  "chatpanel: nokey refusal keeps panel open");
            check(panel.draft_line().empty(),
                  "chatpanel: nokey draft line empty");
        }

        // Keyboard end to end: type, draft line, submit to
        // the log, the panel shows the local echo.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanel panel(&log, &keyboard, default_chat_panel(8));
            check(keyboard.press_key(2, 5),
                  "chatpanel: e2e type h runs");
            check(keyboard.press_key(1, 7),
                  "chatpanel: e2e type i runs");
            check(panel.draft_line() == "Draft: hi",
                  "chatpanel: e2e draft line");
            check(keyboard.submit_to_log(log, kMe, "Me", 100.0),
                  "chatpanel: e2e submit to log runs");
            check(panel.draft_line().empty(),
                  "chatpanel: e2e draft clears after submit");
            panel.refresh();
            check(panel.row_count() == 4,
                  "chatpanel: e2e 4 rows after submit");
            check(panel.row_label(0) == "You: hi",
                  "chatpanel: e2e local echo row");
            check(log.unread_count() == 1,
                  "chatpanel: e2e echo unread");
            check(panel.show(), "chatpanel: e2e show runs");
            check(log.unread_count() == 0,
                  "chatpanel: e2e show marks echo read");
        }

        // UiPointer end to end: the whole path the app will
        // wire — aim the ray at the Type row, press, release,
        // the panel asks for the keyboard.
        {
            ChatLog log;
            VrKeyboard keyboard;
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatpanel: pointer post runs");
            ChatPanel panel(&log, &keyboard, default_chat_panel(13));
            check(panel.row_count() == 4,
                  "chatpanel: pointer panel 4 rows");
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "chatpanel: pointer add panel runs");
            // The panel centre is (1.5, 0, 1.6), 0.9 m wide,
            // 0.4 m high, so the middle of the Type row (row
            // 2 of 4) sits at (1.5, 0, 1.55) — v 0.375 — and
            // the ray from the origin through it is
            // (1.5, 0, 0) from (0, 0, 1.55).
            const double ray_origin[3] = {0.0, 0.0, 1.55};
            const double ray_dir[3] = {1.5, 0.0, 0.0};
            check(pointer.update(ray_origin, ray_dir, false),
                  "chatpanel: pointer aim runs");
            check(pointer.hover().panel_id == 13,
                  "chatpanel: pointer hovers the panel");
            check(near(pointer.hover().v, 0.375),
                  "chatpanel: pointer hover v is the Type row");
            check(pointer.update(ray_origin, ray_dir, true),
                  "chatpanel: pointer press runs");
            check(pointer.update(ray_origin, ray_dir, false),
                  "chatpanel: pointer release runs");
            bool saw_click = false;
            UiEvent click_event;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) {
                    saw_click = true;
                    click_event = event;
                }
            }
            check(saw_click, "chatpanel: pointer emits click");
            check(click_event.panel_id == 13,
                  "chatpanel: click is on the panel");
            check(panel.handle_ui_event(click_event),
                  "chatpanel: panel takes the click");
            check(panel.events().size() == 1,
                  "chatpanel: pointer click one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kTypeRequested,
                  "chatpanel: pointer click asks for keyboard");
            // A hover on another panel id is ignored.
            UiEvent wrong;
            wrong.kind = UiEventKind::kClick;
            wrong.panel_id = 99;
            wrong.u = 0.5;
            wrong.v = 0.5;
            check(!panel.handle_ui_event(wrong),
                  "chatpanel: wrong panel id ignored");
            UiEvent hover_only;
            hover_only.kind = UiEventKind::kHoverEnter;
            hover_only.panel_id = 13;
            hover_only.u = 0.5;
            hover_only.v = 0.5;
            check(!panel.handle_ui_event(hover_only),
                  "chatpanel: hover event ignored");
        }
    }

    // --- M9.2 avatar details panel ----------------------------------------
    {
        // One nearby avatar as rows on the M7.1 panel pattern:
        // name, distance, speaking state, the local mute
        // toggle, Close. Opened from a friends-panel click
        // (open_from_friends_event takes a kFaced event); the
        // mute toggle is the roster's local mute set, and the
        // panel survives the avatar leaving (the name row
        // keeps the stored name, the live rows read "—").
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        auto v_for_row = [](int row, int count) {
            // v at the middle of `row` (row 0 is the top row).
            return 1.0 -
                   (static_cast<double>(row) + 0.5) /
                       static_cast<double>(count);
        };
        const std::string kAda =
            "00000000-0000-0000-0000-000000000001";
        const std::string kBo =
            "00000000-0000-0000-0000-000000000002";

        // Default geometry + names.
        check(near(default_avatar_details_panel().width_m, 0.9),
              "details: default panel 0.9 m wide");
        check(near(default_avatar_details_panel().height_m, 0.5),
              "details: default panel 0.5 m high (five rows)");
        check(near3(default_avatar_details_panel().center, 1.5, 0.0, 1.6),
              "details: default panel centre 1.5 m out, 1.6 m up");
        check(default_avatar_details_panel().id == 0,
              "details: default panel id 0");
        check(std::string(AvatarDetailsPanel::event_name(
                  AvatarDetailsEventKind::kOpened)) == "opened",
              "details: event name opened");
        check(std::string(AvatarDetailsPanel::event_name(
                  AvatarDetailsEventKind::kMuted)) == "muted",
              "details: event name muted");
        check(std::string(AvatarDetailsPanel::event_name(
                  AvatarDetailsEventKind::kUnmuted)) == "unmuted",
              "details: event name unmuted");
        check(std::string(AvatarDetailsPanel::event_name(
                  AvatarDetailsEventKind::kClosed)) == "closed",
              "details: event name closed");
        check(std::string(AvatarDetailsPanel::event_name(
                  static_cast<AvatarDetailsEventKind>(99))) == "unknown",
              "details: event name unknown");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  AvatarDetailsRowKind::kName)) == "name",
              "details: row kind name name");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  AvatarDetailsRowKind::kDistance)) == "distance",
              "details: row kind name distance");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  AvatarDetailsRowKind::kSpeaking)) == "speaking",
              "details: row kind name speaking");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  AvatarDetailsRowKind::kMute)) == "mute",
              "details: row kind name mute");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  AvatarDetailsRowKind::kClose)) == "close",
              "details: row kind name close");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  AvatarDetailsRowKind::kInvalid)) == "invalid",
              "details: row kind name invalid");
        check(std::string(AvatarDetailsPanel::row_kind_name(
                  static_cast<AvatarDetailsRowKind>(99))) == "unknown",
              "details: row kind name unknown");

        // Invalid panels refuse everything.
        {
            SocialRoster roster;
            AvatarRig rig;
            AvatarDetailsPanel null_roster(nullptr, &rig);
            check(!null_roster.is_valid(),
                  "details: null roster invalid");
            check(null_roster.row_count() == 0,
                  "details: null roster row count 0");
            check(!null_roster.open(kAda),
                  "details: null roster open refused");
            check(!null_roster.handle_click(0.5, 0.5),
                  "details: null roster click refused");
            check(null_roster.summary_line() == "details: invalid",
                  "details: null roster summary invalid");
            AvatarDetailsPanel null_rig(&roster, nullptr);
            check(!null_rig.is_valid(), "details: null rig invalid");
            check(!null_rig.open(kAda),
                  "details: null rig open refused");
            UiPanel bad = default_avatar_details_panel();
            bad.width_m = 0.0;
            AvatarDetailsPanel bad_panel(&roster, &rig, bad);
            check(!bad_panel.is_valid(),
                  "details: zero-width panel invalid");
            check(!bad_panel.open(kAda),
                  "details: bad panel open refused");
        }

        // No subject open: hidden, no rows, clicks refused.
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 9.0, 12.0, 0.0,
                                    0.0),
                      100.0),
                  "details: nosubject post runs");
            AvatarDetailsPanel panel(&roster, &rig,
                                     default_avatar_details_panel(1));
            check(panel.is_valid(), "details: nosubject panel valid");
            check(!panel.visible(),
                  "details: panel starts hidden");
            check(panel.row_count() == 0,
                  "details: no subject 0 rows");
            check(near(panel.panel().height_m, 0.0),
                  "details: no subject 0 m high");
            check(panel.row_kind(0) ==
                      AvatarDetailsRowKind::kInvalid,
                  "details: no subject row kind invalid");
            check(panel.row_label(0).empty(),
                  "details: no subject label empty");
            check(panel.subject_id().empty(),
                  "details: no subject id empty");
            check(!panel.subject_present(),
                  "details: no subject not present");
            check(panel.summary_line() == "details: none",
                  "details: no subject summary none");
            check(!panel.handle_click(0.5, 0.5),
                  "details: no subject click refused");
            check(panel.last_error() == "panel is hidden",
                  "details: no subject click error is hidden");
            // Shown without a subject (the app called
            // set_visible directly): the click reaches the
            // no-subject refusal.
            panel.set_visible(true);
            check(!panel.handle_click(0.5, 0.5),
                  "details: shown no subject click refused");
            check(panel.last_error() == "no subject open",
                  "details: shown no subject click error");
            panel.set_visible(false);
            check(!panel.close(), "details: no subject close refused");
            check(!panel.open(""),
                  "details: empty id open refused");
            check(panel.last_error() == "agent id must not be empty",
                  "details: empty id error");
            check(!panel.open(kBo),
                  "details: unknown id open refused");
            check(panel.last_error() == "avatar is not in the roster",
                  "details: unknown id error");
            check(!panel.visible(),
                  "details: refused opens keep panel hidden");
        }

        // Open for Ada at (9, 12, 0): 15.0 m ground-plane
        // from the rig's feet, speaking at level 0.5.
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 9.0, 12.0, 0.0,
                                    0.5),
                      100.0),
                  "details: open post runs");
            AvatarDetailsPanel panel(&roster, &rig,
                                     default_avatar_details_panel(2));
            check(panel.open(kAda), "details: open runs");
            check(panel.visible(), "details: open shows panel");
            check(panel.row_count() == 5,
                  "details: open 5 rows");
            check(near(panel.panel().height_m, 0.5),
                  "details: open 0.5 m high");
            check(panel.subject_id() == kAda,
                  "details: subject id is Ada");
            check(panel.subject_name() == "Ada",
                  "details: subject name is Ada");
            check(panel.subject_present(),
                  "details: subject present");
            check(panel.events().size() == 1,
                  "details: open one event");
            check(panel.events()[0].kind ==
                      AvatarDetailsEventKind::kOpened,
                  "details: open event opened");
            check(panel.events()[0].agent_id == kAda,
                  "details: open event id");
            check(panel.events()[0].name == "Ada",
                  "details: open event name");
            check(panel.row_kind(0) ==
                      AvatarDetailsRowKind::kName,
                  "details: row 0 is name");
            check(panel.row_kind(1) ==
                      AvatarDetailsRowKind::kDistance,
                  "details: row 1 is distance");
            check(panel.row_kind(2) ==
                      AvatarDetailsRowKind::kSpeaking,
                  "details: row 2 is speaking");
            check(panel.row_kind(3) ==
                      AvatarDetailsRowKind::kMute,
                  "details: row 3 is mute");
            check(panel.row_kind(4) ==
                      AvatarDetailsRowKind::kClose,
                  "details: row 4 is close");
            check(panel.row_kind(5) ==
                      AvatarDetailsRowKind::kInvalid,
                  "details: row 5 invalid");
            check(panel.row_kind(-1) ==
                      AvatarDetailsRowKind::kInvalid,
                  "details: row -1 invalid");
            check(panel.row_label(0) == "Name: Ada",
                  "details: name label");
            check(panel.row_label(1) == "Distance: 15.0 m",
                  "details: distance label 15 m");
            check(panel.row_label(2) == "Speaking: yes",
                  "details: speaking label yes");
            check(panel.row_label(3) == "Mute",
                  "details: mute label Mute");
            check(panel.row_label(4) == "Close",
                  "details: close label");
            check(panel.row_label(5).empty(),
                  "details: label out of range empty");
            check(panel.summary_line() == "Ada — 15.0 m, speaking",
                  "details: summary speaking");

            // row_at: top, bottom, each row middle, the
            // 0.8 boundary (the +1e-9 epsilon case: 1.0-0.8
            // is 0.19999999999999996, so (1.0-0.8)*5 lands
            // just under 1.0 without the epsilon).
            check(panel.row_at(1.0) == 0, "details: row_at top edge");
            check(panel.row_at(0.0) == 4,
                  "details: row_at bottom edge");
            check(panel.row_at(v_for_row(0, 5)) == 0,
                  "details: row_at row 0");
            check(panel.row_at(v_for_row(1, 5)) == 1,
                  "details: row_at row 1");
            check(panel.row_at(v_for_row(2, 5)) == 2,
                  "details: row_at row 2");
            check(panel.row_at(v_for_row(3, 5)) == 3,
                  "details: row_at row 3");
            check(panel.row_at(v_for_row(4, 5)) == 4,
                  "details: row_at row 4");
            check(panel.row_at(0.8) == 1,
                  "details: row_at 0.8 boundary is row 1");
            check(panel.row_at(0.6) == 2,
                  "details: row_at 0.6 boundary is row 2");
            check(panel.row_at(0.4) == 3,
                  "details: row_at 0.4 boundary is row 3");
            check(panel.row_at(0.2) == 4,
                  "details: row_at 0.2 boundary is row 4");
            check(panel.row_at(-0.1) == -1,
                  "details: row_at below refused");
            check(panel.row_at(1.01) == -1,
                  "details: row_at above refused");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "details: row_at NaN refused");

            // Read-only rows refuse clicks and stay open.
            check(!panel.handle_click(0.5, v_for_row(0, 5)),
                  "details: name click refused");
            check(panel.last_error() == "info rows are read-only",
                  "details: name click error");
            check(!panel.handle_click(0.5, v_for_row(1, 5)),
                  "details: distance click refused");
            check(!panel.handle_click(0.5, v_for_row(2, 5)),
                  "details: speaking click refused");
            check(panel.visible(),
                  "details: refused clicks keep panel open");
            check(panel.events().empty(),
                  "details: refused clicks emit nothing");

            // Mute toggle: mute, then unmute; the roster's
            // speaking state follows the mute.
            check(panel.handle_click(0.5, v_for_row(3, 5)),
                  "details: mute click runs");
            check(panel.events().size() == 1,
                  "details: mute one event");
            check(panel.events()[0].kind ==
                      AvatarDetailsEventKind::kMuted,
                  "details: mute event muted");
            check(panel.events()[0].agent_id == kAda,
                  "details: mute event id");
            check(panel.events()[0].name == "Ada",
                  "details: mute event name");
            check(roster.is_muted(kAda),
                  "details: roster muted after click");
            check(panel.row_label(3) == "Unmute",
                  "details: mute label Unmute after mute");
            check(panel.row_label(2) == "Speaking: no",
                  "details: muted avatar not speaking");
            check(panel.summary_line() == "Ada — 15.0 m, muted",
                  "details: summary muted");
            check(panel.handle_click(0.5, v_for_row(3, 5)),
                  "details: unmute click runs");
            check(panel.events()[0].kind ==
                      AvatarDetailsEventKind::kUnmuted,
                  "details: unmute event unmuted");
            check(!roster.is_muted(kAda),
                  "details: roster unmuted after click");
            check(panel.row_label(3) == "Mute",
                  "details: mute label Mute after unmute");
            // Speaking stays off until the next presence
            // update refreshes the level (the roster only
            // applies voice on update_presence).
            check(panel.row_label(2) == "Speaking: no",
                  "details: speaking still off after unmute");
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 9.0, 12.0, 0.0,
                                    0.5),
                      200.0),
                  "details: re-post after unmute runs");
            check(panel.row_label(2) == "Speaking: yes",
                  "details: speaking back after re-post");

            // A move re-reads live: Ada walks to (0, 20, 0).
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 0.0, 20.0, 0.0,
                                    0.5),
                      300.0),
                  "details: Ada moves runs");
            check(panel.row_label(1) == "Distance: 20.0 m",
                  "details: distance follows the move");
            check(panel.summary_line() == "Ada — 20.0 m, speaking",
                  "details: summary follows the move");

            // Close via the Close row, then close() refuses.
            check(panel.handle_click(0.5, v_for_row(4, 5)),
                  "details: close row runs");
            check(!panel.visible(),
                  "details: close row hides panel");
            check(panel.events().size() == 1,
                  "details: close one event");
            check(panel.events()[0].kind ==
                      AvatarDetailsEventKind::kClosed,
                  "details: close event closed");
            check(panel.events()[0].agent_id == kAda,
                  "details: close event id");
            check(!panel.close(), "details: close hidden refused");
            check(panel.last_error() == "panel is hidden",
                  "details: close hidden error");
            check(!panel.handle_click(0.5, v_for_row(3, 5)),
                  "details: hidden click refused");
            // Re-opening the same avatar re-reads live.
            check(panel.open(kAda), "details: re-open runs");
            check(panel.visible(), "details: re-open shows panel");
            check(panel.row_label(1) == "Distance: 20.0 m",
                  "details: re-open distance live");
            check(panel.close(), "details: close() runs");
            check(!panel.visible(), "details: close() hides panel");
        }

        // Avatar leaves while the panel is open: the name
        // row keeps the stored name, the live rows read "—",
        // the mute toggle still works (the roster's mute set
        // survives leaves).
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 9.0, 12.0, 0.0,
                                    0.5),
                      100.0),
                  "details: leave post runs");
            AvatarDetailsPanel panel(&roster, &rig,
                                     default_avatar_details_panel(3));
            check(panel.open(kAda), "details: leave open runs");
            check(roster.remove_presence(kAda),
                  "details: leave remove runs");
            check(!panel.subject_present(),
                  "details: subject not present after leave");
            check(panel.row_label(0) == "Name: Ada (left)",
                  "details: name row after leave");
            check(panel.row_label(1) == "Distance: —",
                  "details: distance row after leave");
            check(panel.row_label(2) == "Speaking: —",
                  "details: speaking row after leave");
            check(panel.row_label(3) == "Mute",
                  "details: mute label after leave");
            check(panel.summary_line() == "Ada (left)",
                  "details: summary after leave");
            check(panel.handle_click(0.5, v_for_row(3, 5)),
                  "details: mute after leave runs");
            check(roster.is_muted(kAda),
                  "details: mute sticks after leave");
            check(panel.row_label(3) == "Unmute",
                  "details: unmute label after leave mute");
            check(panel.handle_click(0.5, v_for_row(4, 5)),
                  "details: close after leave runs");
            check(!panel.visible(),
                  "details: close after leave hides panel");
        }

        // Wiring from the friends panel: a kFaced event
        // opens the details for that avatar; a kClosed
        // event and a faced event for an avatar who left
        // are refused.
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 9.0, 12.0, 0.0,
                                    0.0),
                      100.0),
                  "details: wiring post Ada runs");
            check(roster.update_presence(
                      make_presence(kBo.c_str(), "Bo", 0.0, 20.0, 0.0,
                                    0.0),
                      100.0),
                  "details: wiring post Bo runs");
            FriendsPanel friends(&roster, &rig,
                                 default_friends_panel(4));
            // Ada is the nearest row (15.0 m ground-plane
            // vs Bo's 20.0 m). Click Ada's row (row 0 of 3)
            // to face her.
            check(friends.row_label(0) == "Ada — 15.0 m",
                  "details: wiring friends row 0 is Ada");
            check(friends.handle_click(0.5, v_for_row(0, 3)),
                  "details: wiring friends click runs");
            check(friends.events().size() == 1,
                  "details: wiring friends one event");
            check(friends.events()[0].kind ==
                      FriendsPanelEventKind::kFaced,
                  "details: wiring friends event faced");
            AvatarDetailsPanel panel(&roster, &rig,
                                     default_avatar_details_panel(5));
            check(panel.open_from_friends_event(friends.events()[0]),
                  "details: wiring open from faced runs");
            check(panel.visible(),
                  "details: wiring panel visible");
            check(panel.subject_id() == kAda,
                  "details: wiring subject is Ada");
            check(panel.row_label(0) == "Name: Ada",
                  "details: wiring name label");
            FriendsPanelEvent closed;
            closed.kind = FriendsPanelEventKind::kClosed;
            check(!panel.open_from_friends_event(closed),
                  "details: wiring closed event refused");
            check(panel.last_error() ==
                      "only a faced event opens the details panel",
                  "details: wiring closed event error");
            // Bo leaves, then a fabricated faced event for
            // him is refused (the roster no longer lists
            // him).
            check(roster.remove_presence(kBo),
                  "details: wiring Bo leaves runs");
            FriendsPanelEvent stale;
            stale.kind = FriendsPanelEventKind::kFaced;
            stale.agent_id = kBo;
            stale.name = "Bo";
            check(!panel.open_from_friends_event(stale),
                  "details: wiring stale faced refused");
            check(panel.last_error() == "avatar is not in the roster",
                  "details: wiring stale faced error");
            check(panel.subject_id() == kAda,
                  "details: wiring refused open keeps subject");
        }

        // UiPointer end to end: the whole path the app will
        // wire — aim the ray at the Mute row, press, release,
        // the panel mutes the avatar.
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 9.0, 12.0, 0.0,
                                    0.0),
                      100.0),
                  "details: pointer post runs");
            AvatarDetailsPanel panel(&roster, &rig,
                                     default_avatar_details_panel(13));
            check(panel.open(kAda), "details: pointer open runs");
            check(panel.row_count() == 5,
                  "details: pointer panel 5 rows");
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "details: pointer add panel runs");
            // The panel centre is (1.5, 0, 1.6), 0.9 m wide,
            // 0.5 m high, so the middle of the Mute row (row
            // 3 of 5, v 0.3) sits at (1.5, 0, 1.5) — and the
            // ray from (0, 0, 1.5) through it is (1.5, 0, 0).
            const double ray_origin[3] = {0.0, 0.0, 1.5};
            const double ray_dir[3] = {1.5, 0.0, 0.0};
            check(pointer.update(ray_origin, ray_dir, false),
                  "details: pointer aim runs");
            check(pointer.hover().panel_id == 13,
                  "details: pointer hovers the panel");
            check(near(pointer.hover().v, 0.3),
                  "details: pointer hover v is the Mute row");
            check(pointer.update(ray_origin, ray_dir, true),
                  "details: pointer press runs");
            check(pointer.update(ray_origin, ray_dir, false),
                  "details: pointer release runs");
            bool saw_click = false;
            UiEvent click_event;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) {
                    saw_click = true;
                    click_event = event;
                }
            }
            check(saw_click, "details: pointer emits click");
            check(click_event.panel_id == 13,
                  "details: click is on the panel");
            check(panel.handle_ui_event(click_event),
                  "details: panel takes the click");
            check(panel.events().size() == 1,
                  "details: pointer click one event");
            check(panel.events()[0].kind ==
                      AvatarDetailsEventKind::kMuted,
                  "details: pointer click mutes");
            check(roster.is_muted(kAda),
                  "details: pointer click muted the roster");
            // A hover on another panel id is ignored.
            UiEvent wrong;
            wrong.kind = UiEventKind::kClick;
            wrong.panel_id = 99;
            wrong.u = 0.5;
            wrong.v = 0.3;
            check(!panel.handle_ui_event(wrong),
                  "details: wrong panel id ignored");
            UiEvent hover_only;
            hover_only.kind = UiEventKind::kHoverEnter;
            hover_only.panel_id = 13;
            hover_only.u = 0.5;
            hover_only.v = 0.3;
            check(!panel.handle_ui_event(hover_only),
                  "details: hover event ignored");
            // Non-finite click coordinates are refused.
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.5),
                  "details: NaN u refused");
            check(panel.last_error() ==
                      "click coordinates must be finite",
                  "details: NaN u error");
        }
    }

    // --- M9.3 mute / block panel ----------------------------------------
    {
        // The local mute set as rows on the M7.1 panel pattern:
        // one row per muted avatar in display-name order, an
        // Unmute-all row, Close. A muted avatar who left
        // stays listed by id + " (left)" (the mute set
        // survives leaves, the M4 rule); unmute-all covers
        // the whole set, including avatars past the display
        // cap.
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        auto v_for_row = [](int row, int count) {
            // v at the middle of `row` (row 0 is the top row).
            return 1.0 -
                   (static_cast<double>(row) + 0.5) /
                       static_cast<double>(count);
        };
        const std::string kAda =
            "00000000-0000-0000-0000-000000000001";
        const std::string kBo =
            "00000000-0000-0000-0000-000000000002";
        const std::string kCy =
            "00000000-0000-0000-0000-000000000003";

        // Default geometry + names.
        check(near(default_mute_panel().width_m, 0.9),
              "mute: default panel 0.9 m wide");
        check(near(default_mute_panel().height_m, 0.1),
              "mute: default panel 0.1 m high (Close only)");
        check(near3(default_mute_panel().center, 1.5, 0.0, 1.6),
              "mute: default panel centre 1.5 m out, 1.6 m up");
        check(default_mute_panel().id == 0,
              "mute: default panel id 0");
        check(std::string(MutePanel::event_name(
                  MutePanelEventKind::kUnmuted)) == "unmuted",
              "mute: event name unmuted");
        check(std::string(MutePanel::event_name(
                  MutePanelEventKind::kUnmutedAll)) == "unmuted_all",
              "mute: event name unmuted_all");
        check(std::string(MutePanel::event_name(
                  MutePanelEventKind::kClosed)) == "closed",
              "mute: event name closed");
        check(std::string(MutePanel::event_name(
                  static_cast<MutePanelEventKind>(99))) == "unknown",
              "mute: event name unknown");
        check(std::string(MutePanel::row_kind_name(
                  MutePanelRowKind::kMuted)) == "muted",
              "mute: row kind name muted");
        check(std::string(MutePanel::row_kind_name(
                  MutePanelRowKind::kUnmuteAll)) == "unmute_all",
              "mute: row kind name unmute_all");
        check(std::string(MutePanel::row_kind_name(
                  MutePanelRowKind::kClose)) == "close",
              "mute: row kind name close");
        check(std::string(MutePanel::row_kind_name(
                  MutePanelRowKind::kInvalid)) == "invalid",
              "mute: row kind name invalid");
        check(std::string(MutePanel::row_kind_name(
                  static_cast<MutePanelRowKind>(99))) == "unknown",
              "mute: row kind name unknown");
        check(valid_mute_panel_config(MutePanelConfig()),
              "mute: default config valid");
        check(MutePanelConfig().max_rows == 32,
              "mute: default max rows 32");
        {
            MutePanelConfig bad_cfg;
            bad_cfg.max_rows = 0;
            check(!valid_mute_panel_config(bad_cfg),
                  "mute: max rows 0 invalid");
            bad_cfg.max_rows = 513;
            check(!valid_mute_panel_config(bad_cfg),
                  "mute: max rows 513 invalid");
            bad_cfg.max_rows = 512;
            check(valid_mute_panel_config(bad_cfg),
                  "mute: max rows 512 valid");
        }

        // Invalid panels refuse everything.
        {
            SocialRoster roster;
            MutePanel null_roster(nullptr);
            check(!null_roster.is_valid(),
                  "mute: null roster invalid");
            check(null_roster.row_count() == 0,
                  "mute: null roster row count 0");
            check(!null_roster.handle_click(0.5, 0.5),
                  "mute: null roster click refused");
            check(null_roster.summary_line() == "mute panel: invalid",
                  "mute: null roster summary invalid");
            UiPanel bad = default_mute_panel();
            bad.width_m = 0.0;
            MutePanel bad_panel(&roster, bad);
            check(!bad_panel.is_valid(),
                  "mute: zero-width panel invalid");
            check(!bad_panel.handle_click(0.5, 0.5),
                  "mute: bad panel click refused");
            MutePanelConfig bad_config;
            bad_config.max_rows = 0;
            MutePanel bad_cfg_panel(&roster, bad_config);
            check(!bad_cfg_panel.is_valid(),
                  "mute: bad config invalid");
            check(!bad_cfg_panel.handle_click(0.5, 0.5),
                  "mute: bad config click refused");
        }

        // The muted_ids() enumerator: mute order, survival
        // after a leave, unmute removal, null refused.
        {
            SocialRoster roster;
            std::vector<std::string> ids;
            check(roster.muted_ids(&ids) && ids.empty(),
                  "mute: muted_ids empty at first");
            check(!roster.muted_ids(nullptr),
                  "mute: muted_ids null refused");
            check(roster.update_presence(
                      make_presence(kBo.c_str(), "Bo", 5.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Bo arrives");
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 2.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Ada arrives");
            check(roster.mute(kBo), "mute: Bo muted");
            check(roster.mute(kAda), "mute: Ada muted");
            check(roster.mute(kCy), "mute: absent Cy pre-muted");
            check(roster.muted_ids(&ids) && ids.size() == 3 &&
                      ids[0] == kBo && ids[1] == kAda && ids[2] == kCy,
                  "mute: muted_ids in mute order");
            check(roster.remove_presence(kBo), "mute: Bo leaves");
            check(roster.muted_ids(&ids) && ids.size() == 3 &&
                      ids[0] == kBo,
                  "mute: muted_ids survives a leave");
            check(roster.unmute(kAda), "mute: Ada unmuted");
            check(roster.muted_ids(&ids) && ids.size() == 2 &&
                      ids[0] == kBo && ids[1] == kCy,
                  "mute: muted_ids drops the unmuted id");
            check(!roster.unmute(kAda),
                  "mute: second unmute refused");
        }

        // Empty mute set: Close only.
        {
            SocialRoster roster;
            MutePanel panel(&roster);
            check(panel.is_valid(), "mute: empty panel valid");
            check(panel.visible(), "mute: empty panel visible");
            check(panel.row_count() == 1,
                  "mute: empty row count 1");
            check(panel.row_kind(0) == MutePanelRowKind::kClose,
                  "mute: empty row 0 is Close");
            check(panel.row_kind(1) == MutePanelRowKind::kInvalid,
                  "mute: empty row 1 invalid");
            check(panel.row_label(0) == "Close",
                  "mute: empty Close label");
            check(panel.row_label(1).empty(),
                  "mute: empty row 1 label empty");
            check(near(panel.panel().height_m, 0.1),
                  "mute: empty height 0.1 m");
            check(panel.summary_line() == "Muted: none",
                  "mute: empty summary");
            check(panel.handle_click(0.5, v_for_row(0, 1)),
                  "mute: empty Close click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          MutePanelEventKind::kClosed,
                  "mute: empty Close event");
            check(!panel.visible(), "mute: empty panel hidden");
            check(!panel.handle_click(0.5, 0.5),
                  "mute: hidden click refused");
            check(panel.last_error() == "panel is hidden",
                  "mute: hidden click error");
        }

        // Rows: name order regardless of mute order, Unmute
        // all, Close, labels, summary, height.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence(kCy.c_str(), "Cy", 9.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Cy arrives");
            check(roster.update_presence(
                      make_presence(kBo.c_str(), "Bo", 5.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Bo arrives");
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 2.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Ada arrives");
            // Mute in reverse name order on purpose.
            check(roster.mute(kCy), "mute: Cy muted");
            check(roster.mute(kBo), "mute: Bo muted");
            check(roster.mute(kAda), "mute: Ada muted");
            MutePanel panel(&roster);
            check(panel.row_count() == 5,
                  "mute: three muted row count 5");
            check(panel.row_kind(0) == MutePanelRowKind::kMuted,
                  "mute: row 0 muted");
            check(panel.row_kind(1) == MutePanelRowKind::kMuted,
                  "mute: row 1 muted");
            check(panel.row_kind(2) == MutePanelRowKind::kMuted,
                  "mute: row 2 muted");
            check(panel.row_kind(3) ==
                      MutePanelRowKind::kUnmuteAll,
                  "mute: row 3 unmute all");
            check(panel.row_kind(4) == MutePanelRowKind::kClose,
                  "mute: row 4 close");
            check(panel.row_kind(5) == MutePanelRowKind::kInvalid,
                  "mute: row 5 invalid");
            check(panel.row_label(0) == "Ada",
                  "mute: row 0 label Ada");
            check(panel.row_label(1) == "Bo",
                  "mute: row 1 label Bo");
            check(panel.row_label(2) == "Cy",
                  "mute: row 2 label Cy");
            check(panel.row_label(3) == "Unmute all",
                  "mute: row 3 label Unmute all");
            check(panel.row_label(4) == "Close",
                  "mute: row 4 label Close");
            check(near(panel.panel().height_m, 0.5),
                  "mute: three muted height 0.5 m");
            check(panel.summary_line() == "Muted: Ada, Bo, Cy (3)",
                  "mute: three muted summary");
            // row_at() boundaries, including the 0.8
            // epsilon case (the 4/5 boundary).
            check(panel.row_at(1.0) == 0, "mute: v 1.0 row 0");
            check(panel.row_at(0.9) == 0, "mute: v 0.9 row 0");
            check(panel.row_at(0.8) == 1, "mute: v 0.8 row 1");
            check(panel.row_at(0.7) == 1, "mute: v 0.7 row 1");
            check(panel.row_at(0.6) == 2, "mute: v 0.6 row 2");
            check(panel.row_at(0.4) == 3, "mute: v 0.4 row 3");
            check(panel.row_at(0.2) == 4, "mute: v 0.2 row 4");
            check(panel.row_at(0.0) == 4, "mute: v 0.0 row 4");
            check(panel.row_at(-0.1) == -1, "mute: v -0.1 no row");
            check(panel.row_at(1.1) == -1, "mute: v 1.1 no row");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "mute: NaN v no row");
            // Per-avatar unmute: Bo's row unmutes Bo only.
            check(panel.handle_click(0.5, v_for_row(1, 5)),
                  "mute: Bo row click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          MutePanelEventKind::kUnmuted &&
                      panel.events()[0].agent_id == kBo &&
                      panel.events()[0].name == "Bo",
                  "mute: Bo unmuted event");
            check(!roster.is_muted(kBo), "mute: Bo unmuted");
            check(roster.is_muted(kAda) && roster.is_muted(kCy),
                  "mute: Ada and Cy still muted");
            check(panel.row_count() == 4,
                  "mute: row count 4 after one unmute");
            check(panel.row_label(0) == "Ada",
                  "mute: row 0 Ada after unmute");
            check(panel.row_label(1) == "Cy",
                  "mute: row 1 Cy after unmute");
            check(panel.row_label(2) == "Unmute all",
                  "mute: row 2 Unmute all after unmute");
            check(panel.summary_line() == "Muted: Ada, Cy (2)",
                  "mute: summary after one unmute");
            // Unmute all: both remaining avatars at once.
            check(panel.handle_click(0.5, v_for_row(2, 4)),
                  "mute: Unmute all click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          MutePanelEventKind::kUnmutedAll &&
                      panel.events()[0].count == 2,
                  "mute: unmuted-all event count 2");
            check(roster.muted_count() == 0,
                  "mute: nobody muted after unmute all");
            check(panel.row_count() == 1,
                  "mute: row count 1 after unmute all");
            check(panel.summary_line() == "Muted: none",
                  "mute: summary none after unmute all");
        }

        // A muted avatar who left stays listed by id +
        // " (left)", and can still be unmuted.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 2.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Ada arrives for leave test");
            check(roster.mute(kAda), "mute: Ada muted for leave");
            check(roster.remove_presence(kAda), "mute: Ada leaves");
            MutePanel panel(&roster);
            check(panel.row_count() == 3,
                  "mute: left row count 3");
            check(panel.row_label(0) == kAda + " (left)",
                  "mute: left row label id + left");
            check(panel.summary_line() ==
                      "Muted: " + kAda + " (left) (1)",
                  "mute: left summary");
            check(panel.handle_click(0.5, v_for_row(0, 3)),
                  "mute: left row click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          MutePanelEventKind::kUnmuted &&
                      panel.events()[0].agent_id == kAda &&
                      panel.events()[0].name == kAda,
                  "mute: left unmuted event carries the id");
            check(roster.muted_count() == 0,
                  "mute: left avatar unmuted");
        }

        // Same display name twice: ties break by id.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence(kBo.c_str(), "Ada", 5.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: second Ada arrives");
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 2.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: first Ada arrives");
            check(roster.mute(kBo), "mute: second Ada muted");
            check(roster.mute(kAda), "mute: first Ada muted");
            MutePanel panel(&roster);
            check(panel.row_label(0) == "Ada" &&
                      panel.row_label(1) == "Ada",
                  "mute: tie labels both Ada");
            check(panel.handle_click(0.5, v_for_row(0, 4)),
                  "mute: tie row 0 click runs");
            check(panel.events()[0].agent_id == kAda,
                  "mute: tie row 0 is the lower id");
            check(!roster.is_muted(kAda) && roster.is_muted(kBo),
                  "mute: tie lower id unmuted, other still muted");
        }

        // Display cap: only max_rows avatars listed, but
        // Unmute all still covers the whole set.
        {
            SocialRoster roster;
            MutePanelConfig config;
            config.max_rows = 2;
            for (int i = 0; i < 4; ++i) {
                std::string id = "00000000-0000-0000-0000-0000000000" +
                                 std::to_string(10 + i);
                std::string name(1, static_cast<char>('A' + i));
                check(roster.update_presence(
                          make_presence(id.c_str(), name.c_str(),
                                        static_cast<double>(i), 0.0, 0.0,
                                        0.0),
                          100.0),
                      "mute: cap avatar arrives");
                check(roster.mute(id), "mute: cap avatar muted");
            }
            MutePanel panel(&roster, config);
            check(panel.row_count() == 4,
                  "mute: cap row count 4");
            check(panel.row_label(0) == "A",
                  "mute: cap row 0 A");
            check(panel.row_label(1) == "B",
                  "mute: cap row 1 B");
            check(panel.row_label(2) == "Unmute all",
                  "mute: cap row 2 Unmute all");
            check(panel.handle_click(0.5, v_for_row(2, 4)),
                  "mute: cap Unmute all click runs");
            check(panel.events()[0].count == 4,
                  "mute: cap unmuted-all count 4");
            check(roster.muted_count() == 0,
                  "mute: cap set empty after unmute all");
        }

        // UiPointer end-to-end: aim at a row, press,
        // release, the roster is unmuted.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence(kAda.c_str(), "Ada", 2.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Ada arrives for pointer test");
            check(roster.update_presence(
                      make_presence(kBo.c_str(), "Bo", 5.0, 0.0, 0.0,
                                    0.0),
                      100.0),
                  "mute: Bo arrives for pointer test");
            check(roster.mute(kAda), "mute: Ada muted for pointer");
            check(roster.mute(kBo), "mute: Bo muted for pointer");
            UiPanel ui = default_mute_panel(13);
            MutePanel panel(&roster, ui);
            check(panel.row_count() == 4,
                  "mute: pointer row count 4");
            // The panel centre is (1.5, 0, 1.6), 0.9 m wide,
            // 0.4 m high, so the middle of Ada's row (row 0
            // of 4, v 0.875) sits at (1.5, 0, 1.75) — and the
            // ray from (0, 0, 1.75) through it is (1.5, 0, 0).
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "mute: pointer add panel runs");
            const double ray_origin[3] = {0.0, 0.0, 1.75};
            const double ray_dir[3] = {1.5, 0.0, 0.0};
            check(pointer.update(ray_origin, ray_dir, false),
                  "mute: pointer aim runs");
            check(pointer.hover().panel_id == 13,
                  "mute: pointer hovers the panel");
            check(near(pointer.hover().v, 0.875),
                  "mute: pointer hover v is Ada's row");
            check(pointer.update(ray_origin, ray_dir, true),
                  "mute: pointer press runs");
            check(pointer.update(ray_origin, ray_dir, false),
                  "mute: pointer release runs");
            bool saw_click = false;
            UiEvent click_event;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) {
                    saw_click = true;
                    click_event = event;
                }
            }
            check(saw_click, "mute: pointer emits click");
            check(click_event.panel_id == 13,
                  "mute: click is on the panel");
            check(panel.handle_ui_event(click_event),
                  "mute: pointer click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          MutePanelEventKind::kUnmuted &&
                      panel.events()[0].agent_id == kAda,
                  "mute: pointer click unmuted Ada");
            check(!roster.is_muted(kAda) && roster.is_muted(kBo),
                  "mute: pointer Ada unmuted, Bo still muted");
            // A hover on another panel id is ignored.
            UiEvent wrong;
            wrong.kind = UiEventKind::kClick;
            wrong.panel_id = 99;
            wrong.u = 0.5;
            wrong.v = 0.3;
            check(!panel.handle_ui_event(wrong),
                  "mute: wrong panel id ignored");
            UiEvent hover_only;
            hover_only.kind = UiEventKind::kHoverEnter;
            hover_only.panel_id = 13;
            hover_only.u = 0.5;
            hover_only.v = 0.3;
            check(!panel.handle_ui_event(hover_only),
                  "mute: hover event ignored");
            // Non-finite click coordinates are refused.
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.5),
                  "mute: NaN u refused");
            check(panel.last_error() ==
                      "click coordinates must be finite",
                  "mute: NaN u error");
            check(!panel.handle_click(0.5, 2.0),
                  "mute: v outside refused");
            check(panel.last_error() == "click v outside the panel",
                  "mute: v outside error");
        }
    }

    // --- M9.4 gestures / emotes ------------------------------------------
    {
        // The local gesture state machine: one gesture at a
        // time, one-shot gestures finishing on their own after
        // their default duration, looping gestures playing
        // until stopped, a start replacing the playing gesture
        // (old one stopped first), an absolute clock with
        // backwards refusals — no grid traffic, no animation
        // execution.
        check(all_gestures().size() == 8, "gesture: table has 8 gestures");
        const std::vector<GestureKind> kOrder = {
            GestureKind::kWave, GestureKind::kNod, GestureKind::kPoint,
            GestureKind::kShrug, GestureKind::kBow, GestureKind::kClap,
            GestureKind::kLaugh, GestureKind::kDance};
        check(all_gestures() == kOrder, "gesture: table in display order");
        check(std::string(gesture_name(GestureKind::kWave)) == "wave",
              "gesture: wave name");
        check(std::string(gesture_name(GestureKind::kNod)) == "nod",
              "gesture: nod name");
        check(std::string(gesture_name(GestureKind::kPoint)) == "point",
              "gesture: point name");
        check(std::string(gesture_name(GestureKind::kShrug)) == "shrug",
              "gesture: shrug name");
        check(std::string(gesture_name(GestureKind::kBow)) == "bow",
              "gesture: bow name");
        check(std::string(gesture_name(GestureKind::kClap)) == "clap",
              "gesture: clap name");
        check(std::string(gesture_name(GestureKind::kLaugh)) == "laugh",
              "gesture: laugh name");
        check(std::string(gesture_name(GestureKind::kDance)) == "dance",
              "gesture: dance name");
        check(std::string(gesture_name(GestureKind::kInvalid)) == "",
              "gesture: invalid name empty");
        check(std::string(gesture_name(
                  static_cast<GestureKind>(99))) == "",
              "gesture: unknown kind name empty");

        GestureInfo info;
        check(gesture_info(GestureKind::kWave, &info) && info.looping &&
                  near(info.default_duration_s, -1.0),
              "gesture: wave loops, no duration");
        check(gesture_info(GestureKind::kNod, &info) && !info.looping &&
                  near(info.default_duration_s, 1.5),
              "gesture: nod one-shot 1.5 s");
        check(gesture_info(GestureKind::kPoint, &info) && info.looping,
              "gesture: point loops");
        check(gesture_info(GestureKind::kShrug, &info) && !info.looping &&
                  near(info.default_duration_s, 1.2),
              "gesture: shrug one-shot 1.2 s");
        check(gesture_info(GestureKind::kBow, &info) && !info.looping &&
                  near(info.default_duration_s, 2.0),
              "gesture: bow one-shot 2.0 s");
        check(gesture_info(GestureKind::kClap, &info) && info.looping,
              "gesture: clap loops");
        check(gesture_info(GestureKind::kLaugh, &info) && !info.looping &&
                  near(info.default_duration_s, 2.5),
              "gesture: laugh one-shot 2.5 s");
        check(gesture_info(GestureKind::kDance, &info) && info.looping,
              "gesture: dance loops");
        check(!gesture_info(GestureKind::kInvalid, &info),
              "gesture: invalid kind no info");
        check(!gesture_info(static_cast<GestureKind>(99), &info),
              "gesture: unknown kind no info");
        check(!gesture_info(GestureKind::kWave, nullptr),
              "gesture: null info out refused");

        GestureKind found = GestureKind::kInvalid;
        check(gesture_from_name("wave", &found) &&
                  found == GestureKind::kWave,
              "gesture: lookup wave");
        check(gesture_from_name("nod", &found) &&
                  found == GestureKind::kNod,
              "gesture: lookup nod");
        check(gesture_from_name("point", &found) &&
                  found == GestureKind::kPoint,
              "gesture: lookup point");
        check(gesture_from_name("shrug", &found) &&
                  found == GestureKind::kShrug,
              "gesture: lookup shrug");
        check(gesture_from_name("bow", &found) &&
                  found == GestureKind::kBow,
              "gesture: lookup bow");
        check(gesture_from_name("clap", &found) &&
                  found == GestureKind::kClap,
              "gesture: lookup clap");
        check(gesture_from_name("laugh", &found) &&
                  found == GestureKind::kLaugh,
              "gesture: lookup laugh");
        check(gesture_from_name("dance", &found) &&
                  found == GestureKind::kDance,
              "gesture: lookup dance");
        check(!gesture_from_name("Wave", &found),
              "gesture: lookup is exact case");
        check(!gesture_from_name("", &found),
              "gesture: empty name refused");
        check(!gesture_from_name("jump", &found),
              "gesture: unknown name refused");
        check(!gesture_from_name("wave", nullptr),
              "gesture: null kind out refused");

        check(std::string(GesturePlayer::event_name(
                  GestureEventKind::kStarted)) == "started",
              "gesture: started event name");
        check(std::string(GesturePlayer::event_name(
                  GestureEventKind::kStopped)) == "stopped",
              "gesture: stopped event name");
        check(std::string(GesturePlayer::event_name(
                  GestureEventKind::kFinished)) == "finished",
              "gesture: finished event name");
        check(std::string(GesturePlayer::event_name(
                  static_cast<GestureEventKind>(99))) == "unknown",
              "gesture: unknown event name");

        // A fresh player is idle.
        GesturePlayer player;
        check(!player.is_playing(), "gesture: fresh player idle");
        check(player.current_kind() == GestureKind::kInvalid,
              "gesture: fresh current invalid");
        check(near(player.elapsed(10.0), -1.0),
              "gesture: fresh elapsed -1");
        check(near(player.progress(10.0), -1.0),
              "gesture: fresh progress -1");
        check(player.summary_line(10.0) == "Gesture: none",
              "gesture: fresh summary none");
        check(player.events().empty(), "gesture: fresh events empty");

        // A looping gesture plays until stopped.
        check(player.start(GestureKind::kWave, 10.0),
              "gesture: start wave runs");
        check(player.is_playing(), "gesture: wave playing");
        check(player.current_kind() == GestureKind::kWave,
              "gesture: current wave");
        check(player.events().size() == 1 &&
                  player.events()[0].kind == GestureEventKind::kStarted &&
                  player.events()[0].gesture == GestureKind::kWave &&
                  near(player.events()[0].at_s, 10.0),
              "gesture: start wave one started event");
        check(near(player.elapsed(10.0), 0.0),
              "gesture: wave elapsed 0 at start");
        check(near(player.elapsed(13.2), 3.2),
              "gesture: wave elapsed 3.2 s");
        check(near(player.progress(13.2), -1.0),
              "gesture: looping progress -1");
        check(player.summary_line(13.2) ==
                  "Gesture: wave (looping, 3.2 s)",
              "gesture: wave summary");
        check(player.tick(100.0), "gesture: looping tick runs");
        check(player.is_playing(), "gesture: looping tick never finishes");
        check(player.events().empty(),
              "gesture: looping tick no events");
        check(player.stop(101.0), "gesture: stop wave runs");
        check(!player.is_playing(), "gesture: stopped idle");
        check(player.current_kind() == GestureKind::kInvalid,
              "gesture: stopped current invalid");
        check(player.events().size() == 1 &&
                  player.events()[0].kind == GestureEventKind::kStopped &&
                  player.events()[0].gesture == GestureKind::kWave &&
                  near(player.events()[0].at_s, 101.0),
              "gesture: stop wave one stopped event");
        check(player.summary_line(101.0) == "Gesture: none",
              "gesture: stopped summary none");
        check(!player.stop(102.0), "gesture: stop when idle refused");
        check(player.last_error() == "no gesture playing",
              "gesture: stop idle error");
        check(player.events().empty(),
              "gesture: refused stop clears events");

        // An invalid kind never starts.
        check(!player.start(GestureKind::kInvalid, 110.0),
              "gesture: invalid kind refused");
        check(player.last_error() == "unknown gesture",
              "gesture: invalid kind error");
        check(!player.is_playing(), "gesture: invalid start stays idle");
        check(!player.start(static_cast<GestureKind>(99), 110.0),
              "gesture: unknown kind refused");

        // A one-shot gesture: progress, then finishing on a
        // tick at exactly the end time (inclusive boundary).
        // Times keep rising through the section — the
        // player's clock never moves backwards (the wave
        // section above left it at 101 s).
        check(player.start(GestureKind::kNod, 120.0),
              "gesture: start nod runs");
        check(near(player.progress(120.0), 0.0),
              "gesture: nod progress 0 at start");
        check(near(player.progress(120.75), 0.5),
              "gesture: nod progress half way");
        check(near(player.elapsed(120.6), 0.6),
              "gesture: nod elapsed 0.6 s");
        check(player.summary_line(120.6) == "Gesture: nod (0.6 / 1.5 s)",
              "gesture: nod summary");
        check(player.tick(121.0), "gesture: nod tick before end runs");
        check(player.is_playing(), "gesture: nod still playing before end");
        check(player.events().empty(),
              "gesture: nod tick before end no events");
        check(player.tick(121.5), "gesture: nod tick at end runs");
        check(!player.is_playing(), "gesture: nod finished at end");
        check(player.events().size() == 1 &&
                  player.events()[0].kind == GestureEventKind::kFinished &&
                  player.events()[0].gesture == GestureKind::kNod &&
                  near(player.events()[0].at_s, 121.5),
              "gesture: nod finished event at exact end");
        check(near(player.elapsed(122.0), -1.0),
              "gesture: finished elapsed -1");
        check(near(player.progress(122.0), -1.0),
              "gesture: finished progress -1");

        // A tick past the end finishes at the exact end time,
        // not at the tick time.
        check(player.start(GestureKind::kNod, 130.0),
              "gesture: restart nod runs");
        check(player.tick(132.0), "gesture: nod tick past end runs");
        check(!player.is_playing(), "gesture: nod finished past end");
        check(player.events().size() == 1 &&
                  player.events()[0].kind == GestureEventKind::kFinished &&
                  near(player.events()[0].at_s, 131.5),
              "gesture: finished event at exact end, not tick time");
        // Progress clamps at 1 past the end (a query, not a
        // clock check — the gesture is still playing until a
        // tick finishes it).
        check(player.start(GestureKind::kShrug, 140.0),
              "gesture: start shrug runs");
        check(near(player.progress(142.0), 1.0),
              "gesture: shrug progress clamps at 1");
        check(player.summary_line(141.2) == "Gesture: shrug (1.2 / 1.2 s)",
              "gesture: shrug summary at end");
        check(player.tick(141.2), "gesture: shrug tick at end runs");
        check(!player.is_playing(), "gesture: shrug finished at end");

        // Starting while playing stops the old gesture first.
        check(player.start(GestureKind::kWave, 150.0),
              "gesture: start wave again runs");
        check(player.start(GestureKind::kNod, 151.0),
              "gesture: replace wave with nod runs");
        check(player.current_kind() == GestureKind::kNod,
              "gesture: replace current nod");
        check(player.events().size() == 2 &&
                  player.events()[0].kind == GestureEventKind::kStopped &&
                  player.events()[0].gesture == GestureKind::kWave &&
                  near(player.events()[0].at_s, 151.0) &&
                  player.events()[1].kind == GestureEventKind::kStarted &&
                  player.events()[1].gesture == GestureKind::kNod &&
                  near(player.events()[1].at_s, 151.0),
              "gesture: replace stops old then starts new");
        // The new gesture's clock restarts from its own start.
        check(near(player.elapsed(151.0), 0.0),
              "gesture: replaced elapsed restarts");
        check(player.tick(152.5), "gesture: replaced nod tick at end runs");
        check(!player.is_playing(), "gesture: replaced nod finished");

        // Backwards-clock and non-finite refusals leave the
        // state untouched.
        check(player.start(GestureKind::kWave, 160.0),
              "gesture: start wave for clock checks runs");
        check(!player.tick(159.9), "gesture: backwards tick refused");
        check(player.last_error() == "clock moved backwards",
              "gesture: backwards tick error");
        check(player.is_playing() &&
                  player.current_kind() == GestureKind::kWave,
              "gesture: backwards tick leaves state");
        check(!player.start(GestureKind::kNod, 159.9),
              "gesture: backwards start refused");
        check(player.current_kind() == GestureKind::kWave,
              "gesture: backwards start leaves state");
        check(!player.stop(159.9), "gesture: backwards stop refused");
        check(player.is_playing(), "gesture: backwards stop leaves state");
        const double kNaN = std::numeric_limits<double>::quiet_NaN();
        check(!player.start(GestureKind::kNod, kNaN),
              "gesture: NaN start refused");
        check(player.last_error() == "time must be finite",
              "gesture: NaN start error");
        check(!player.tick(kNaN), "gesture: NaN tick refused");
        check(!player.stop(kNaN), "gesture: NaN stop refused");
        check(player.is_playing() &&
                  player.current_kind() == GestureKind::kWave,
              "gesture: NaN calls leave state");
        check(player.stop(161.0), "gesture: stop after refusals runs");

        // An idle tick still advances the clock, so a later
        // start before it is a backwards clock.
        GesturePlayer idle_clock;
        check(idle_clock.tick(5.0), "gesture: idle tick runs");
        check(!idle_clock.start(GestureKind::kWave, 4.9),
              "gesture: start before idle tick refused");
        check(idle_clock.last_error() == "clock moved backwards",
              "gesture: idle tick advanced the clock");
        // Queries before the start read 0, never an error.
        check(idle_clock.start(GestureKind::kBow, 170.0),
              "gesture: start bow runs");
        check(near(idle_clock.elapsed(169.5), 0.0),
              "gesture: elapsed before start reads 0");
        check(near(idle_clock.progress(169.5), 0.0),
              "gesture: progress before start reads 0");
        check(idle_clock.summary_line(169.5) == "Gesture: bow (0.0 / 2.0 s)",
              "gesture: summary before start reads 0");
        check(idle_clock.tick(172.0), "gesture: bow tick at end runs");
        check(!idle_clock.is_playing(), "gesture: bow finished at end");
        check(idle_clock.events().size() == 1 &&
                  idle_clock.events()[0].kind ==
                      GestureEventKind::kFinished &&
                  near(idle_clock.events()[0].at_s, 172.0),
              "gesture: bow finished event");

        // Every gesture starts, and a looping one never ends
        // on its own.
        for (GestureKind kind : all_gestures()) {
            GesturePlayer probe;
            check(probe.start(kind, 100.0), "gesture: every kind starts");
            GestureInfo probe_info;
            check(gesture_info(kind, &probe_info),
                  "gesture: every kind has info");
            check(probe.tick(1000.0) == true,
                  "gesture: every kind ticks");
            if (probe_info.looping) {
                check(probe.is_playing(),
                      "gesture: looping kind still playing at 1000 s");
            } else {
                check(!probe.is_playing(),
                      "gesture: one-shot kind finished by 1000 s");
            }
        }
    }

    // --- M9.5 typing indicator ------------------------------------------
    {
        // The wearer's local typing state (from the keyboard
        // draft) and the per-avatar typing records the roster
        // will carry once the core reports them — no grid
        // traffic, no typing protocol invented.
        TypingConfig bad_idle;
        bad_idle.local_idle_after_s = 0.0;
        check(!valid_typing_config(bad_idle), "typing: idle 0 refused");
        TypingConfig bad_idle2;
        bad_idle2.local_idle_after_s = 61.0;
        check(!valid_typing_config(bad_idle2),
              "typing: idle over 60 refused");
        TypingConfig bad_timeout;
        bad_timeout.remote_timeout_s = 0.0;
        check(!valid_typing_config(bad_timeout),
              "typing: timeout 0 refused");
        TypingConfig bad_cap;
        bad_cap.max_typers = 0;
        check(!valid_typing_config(bad_cap), "typing: cap 0 refused");
        check(valid_typing_config(TypingConfig()),
              "typing: defaults valid");
        check(std::string(TypingIndicator::event_name(
                  TypingEventKind::kTypingStarted)) == "typing_started",
              "typing: started event name");
        check(std::string(TypingIndicator::event_name(
                  TypingEventKind::kTypingStopped)) == "typing_stopped",
              "typing: stopped event name");
        check(std::string(TypingIndicator::event_name(
                  TypingEventKind::kTypingExpired)) == "typing_expired",
              "typing: expired event name");

        // Local: nothing typed yet — idle, and the line is
        // empty.
        TypingIndicator local;
        check(!local.local_typing(0.0), "typing: fresh local idle");
        check(local.typing_line(0.0).empty(), "typing: fresh line empty");
        check(local.remote_count(0.0) == 0, "typing: fresh remote count 0");
        check(local.typing_ids(0.0).empty(), "typing: fresh ids empty");
        VrKeyboard kb;
        check(local.note_local_keystroke(kb, 10.0),
              "typing: note empty keyboard runs");
        check(!local.local_typing(10.0),
              "typing: empty draft is not typing");
        check(local.typing_line(10.0).empty(),
              "typing: empty draft line empty");
        // One character, then the wearer is typing.
        check(kb.press_key(1, 0), "typing: keyboard q press runs");
        check(local.note_local_keystroke(kb, 11.0),
              "typing: note after q runs");
        check(local.local_typing(11.0), "typing: q press is typing");
        check(local.typing_line(11.0) == "You are typing…",
              "typing: local-only line");
        check(local.local_typing(16.0),
              "typing: exactly at idle still typing");
        check(!local.local_typing(16.000001),
              "typing: past idle is idle");
        check(local.typing_line(16.000001).empty(),
              "typing: past idle line empty");
        // Backspace to an empty draft clears typing at once.
        check(kb.press_key(3, 8), "typing: backspace press runs");
        check(kb.empty(), "typing: draft empty after backspace");
        check(local.note_local_keystroke(kb, 17.0),
              "typing: note after backspace runs");
        check(!local.local_typing(17.0),
              "typing: emptied draft is not typing");
        // A submit / dismiss empties the draft the same way:
        // the app reports the empty draft, not a keystroke.
        check(kb.press_key(1, 0), "typing: keyboard q again runs");
        check(local.note_local_keystroke(kb, 18.0),
              "typing: note second q runs");
        check(local.local_typing(18.0), "typing: second q is typing");
        check(local.note_local_activity(false, 19.0),
              "typing: note empty activity runs");
        check(!local.local_typing(19.0),
              "typing: empty activity clears typing");
        // Backwards and non-finite clocks are refused and
        // leave the state untouched.
        check(!local.note_local_activity(true, 18.5),
              "typing: backwards local note refused");
        check(local.last_error() == "clock moved backwards",
              "typing: backwards local error");
        check(!local.local_typing(18.5),
              "typing: refused note leaves state");
        const double kNaNLocal =
            std::numeric_limits<double>::quiet_NaN();
        check(!local.note_local_activity(true, kNaNLocal),
              "typing: NaN local note refused");
        check(!local.local_typing(19.0),
              "typing: NaN note leaves state");
        check(local.note_local_keystroke(kb, 20.0),
              "typing: note after refusals runs");

        // Remote: invalid ids / names refused, no events.
        TypingIndicator remote;
        check(!remote.set_remote_typing("", "Alice", 30.0),
              "typing: empty id refused");
        check(!remote.set_remote_typing(std::string(129, 'x'), "Alice",
                                        30.0),
              "typing: long id refused");
        check(!remote.set_remote_typing("a1", "", 30.0),
              "typing: empty name refused");
        check(!remote.set_remote_typing("a1", std::string(129, 'y'),
                                        30.0),
              "typing: long name refused");
        check(remote.events().empty(),
              "typing: refused sets emit nothing");
        check(remote.remote_count(30.0) == 0,
              "typing: refused sets add nobody");
        // A new typer starts, with the started event.
        check(remote.set_remote_typing("a1", "Alice", 30.0),
              "typing: Alice set runs");
        check(remote.events().size() == 1 &&
                  remote.events()[0].kind ==
                      TypingEventKind::kTypingStarted &&
                  remote.events()[0].agent_id == "a1" &&
                  near(remote.events()[0].at_s, 30.0),
              "typing: Alice started event");
        check(remote.is_typing("a1", 30.0), "typing: Alice is typing");
        check(remote.remote_count(30.0) == 1,
              "typing: one remote typer");
        check(remote.typing_ids(30.0) ==
                  std::vector<std::string>{"a1"},
              "typing: Alice id listed");
        check(remote.typing_line(30.0) == "Alice is typing…",
              "typing: one remote line");
        // A refresh updates the name and the report time and
        // emits nothing.
        check(remote.set_remote_typing("a1", "Alice R.", 35.0),
              "typing: Alice refresh runs");
        check(remote.events().empty(), "typing: refresh emits nothing");
        check(remote.typing_line(35.0) == "Alice R. is typing…",
              "typing: refreshed name in line");
        // Two typers, in first-reported order; local + remote
        // combine in the line.
        check(remote.set_remote_typing("b2", "Bob", 36.0),
              "typing: Bob set runs");
        check(remote.typing_ids(36.0) ==
                  (std::vector<std::string>{"a1", "b2"}),
              "typing: ids in first-reported order");
        check(remote.typing_line(36.0) ==
                  "Alice R. and Bob are typing…",
              "typing: two remote line");
        TypingIndicator both;
        VrKeyboard both_kb;
        check(both_kb.press_key(1, 0), "typing: both keyboard q runs");
        check(both.note_local_keystroke(both_kb, 40.0),
              "typing: both local note runs");
        check(both.set_remote_typing("a1", "Alice", 40.0),
              "typing: both Alice set runs");
        check(both.typing_line(40.0) == "You and Alice are typing…",
              "typing: local + one remote line");
        check(both.set_remote_typing("b2", "Bob", 41.0),
              "typing: both Bob set runs");
        check(both.set_remote_typing("c3", "Carol", 42.0),
              "typing: both Carol set runs");
        check(both.typing_line(42.0) ==
                  "You, Alice and 2 others are typing…",
              "typing: local + three remote line");
        TypingIndicator many;
        check(many.set_remote_typing("a1", "Alice", 50.0),
              "typing: many Alice set runs");
        check(many.set_remote_typing("b2", "Bob", 51.0),
              "typing: many Bob set runs");
        check(many.set_remote_typing("c3", "Carol", 52.0),
              "typing: many Carol set runs");
        check(many.typing_line(52.0) ==
                  "Alice, Bob and 1 other are typing…",
              "typing: three remote line");
        // The cap refuses a new id past it, and the refusal
        // leaves the records alone.
        TypingConfig cap_cfg;
        cap_cfg.max_typers = 1;
        TypingIndicator capped(cap_cfg);
        check(capped.set_remote_typing("a1", "Alice", 60.0),
              "typing: capped first set runs");
        check(!capped.set_remote_typing("b2", "Bob", 61.0),
              "typing: capped second set refused");
        check(capped.last_error() == "typing cap reached",
              "typing: capped error");
        check(capped.remote_count(61.0) == 1,
              "typing: capped refusal leaves records");
        check(capped.set_remote_typing("a1", "Alice", 62.0),
              "typing: capped refresh still runs");
        // Clearing: a stopped event, then a no-op false.
        check(remote.clear_remote_typing("b2", 37.0),
              "typing: Bob clear runs");
        check(remote.events().size() == 1 &&
                  remote.events()[0].kind ==
                      TypingEventKind::kTypingStopped &&
                  remote.events()[0].agent_id == "b2",
              "typing: Bob stopped event");
        check(!remote.is_typing("b2", 37.0),
              "typing: Bob no longer typing");
        check(!remote.clear_remote_typing("b2", 38.0),
              "typing: second clear is a no-op false");
        check(remote.events().empty(),
              "typing: no-op clear emits nothing");
        check(!remote.clear_remote_typing("nobody", 39.0),
              "typing: unknown clear is a no-op false");
        // Backwards / NaN remote calls are refused.
        check(!remote.set_remote_typing("c3", "Carol", 38.5),
              "typing: backwards remote set refused");
        check(remote.last_error() == "clock moved backwards",
              "typing: backwards remote error");
        check(!remote.is_typing("c3", 39.0),
              "typing: refused set adds nobody");
        check(!remote.clear_remote_typing("a1", kNaNLocal),
              "typing: NaN clear refused");
        check(remote.is_typing("a1", 39.0),
              "typing: NaN clear leaves record");
        // Expiry: exactly at the timeout still typing (the
        // boundary is exclusive), past it the record is dead
        // for queries even before prune runs, and prune drops
        // it with an expired event at the exact expiry time.
        check(remote.is_typing("a1", 45.0),
              "typing: exactly at timeout still typing");
        check(remote.prune(45.0) == 0,
              "typing: prune at timeout drops nothing");
        check(!remote.is_typing("a1", 45.000001),
              "typing: past timeout not typing (no prune)");
        check(remote.remote_count(45.000001) == 0,
              "typing: past timeout count 0 (no prune)");
        check(remote.typing_line(45.000001).empty(),
              "typing: past timeout line empty (no prune)");
        check(remote.prune(46.0) == 1, "typing: prune drops expired");
        check(remote.events().size() == 1 &&
                  remote.events()[0].kind ==
                      TypingEventKind::kTypingExpired &&
                  remote.events()[0].agent_id == "a1" &&
                  near(remote.events()[0].at_s, 45.0),
              "typing: expired event at exact expiry");
        check(remote.prune(46.0) == 0,
              "typing: second prune drops nothing");
        check(remote.events().empty(),
              "typing: empty prune emits nothing");
        // A prune with a backwards clock is refused.
        check(remote.set_remote_typing("d4", "Dave", 50.0),
              "typing: Dave set runs");
        check(remote.prune(49.0) == 0, "typing: backwards prune refused");
        check(remote.last_error() == "clock moved backwards",
              "typing: backwards prune error");
        check(remote.is_typing("d4", 50.0),
              "typing: refused prune leaves record");
        // clear() resets local and remote state, silently.
        TypingIndicator reset;
        VrKeyboard reset_kb;
        check(reset_kb.press_key(1, 0), "typing: reset keyboard q runs");
        check(reset.note_local_keystroke(reset_kb, 70.0),
              "typing: reset local note runs");
        check(reset.set_remote_typing("a1", "Alice", 70.0),
              "typing: reset Alice set runs");
        check(reset.local_typing(70.0) && reset.is_typing("a1", 70.0),
              "typing: reset state set");
        reset.clear();
        check(!reset.local_typing(70.0), "typing: clear resets local");
        check(!reset.is_typing("a1", 70.0), "typing: clear resets remote");
        check(reset.typing_line(70.0).empty(),
              "typing: clear resets line");
        check(reset.events().empty(), "typing: clear is silent");
    }

    // --- M9.6 chat scope selector -------------------------------------
    {
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };
        // Centre v of row r in a panel of n rows.
        auto centre_v = [](int row, int rows) {
            return 1.0 - (static_cast<double>(row) + 0.5) /
                             static_cast<double>(rows);
        };

        // Scope helpers + config validation.
        check(near(scope_range_m(ChatScope::kNearby), 20.0),
              "scope: nearby 20 m");
        check(near(scope_range_m(ChatScope::kWhisper), 10.0),
              "scope: whisper 10 m");
        check(near(scope_range_m(ChatScope::kShout), 100.0),
              "scope: shout 100 m");
        check(near(scope_range_m(static_cast<ChatScope>(9)), 0.0),
              "scope: bad scope range 0");
        check(std::string(scope_name(ChatScope::kNearby)) == "nearby",
              "scope: nearby name");
        check(std::string(scope_name(ChatScope::kWhisper)) == "whisper",
              "scope: whisper name");
        check(std::string(scope_name(ChatScope::kShout)) == "shout",
              "scope: shout name");
        check(std::string(scope_name(static_cast<ChatScope>(9))).empty(),
              "scope: bad scope name empty");
        check(valid_chat_scope_config(ChatScopeConfig()),
              "scope: default config valid");
        {
            ChatScopeConfig bad;
            bad.max_targets = 0;
            check(!valid_chat_scope_config(bad), "scope: cap 0 refused");
        }
        {
            ChatScopeConfig bad;
            bad.max_targets = 513;
            check(!valid_chat_scope_config(bad), "scope: cap 513 refused");
        }
        {
            ChatScopeConfig ok;
            ok.max_targets = 512;
            check(valid_chat_scope_config(ok), "scope: cap 512 valid");
        }
        check(std::string(ChatScopeSelector::event_name(
                  ChatScopeEventKind::kScopeChanged)) == "scope_changed",
              "scope: scope_changed name");
        check(std::string(ChatScopeSelector::event_name(
                  ChatScopeEventKind::kTargetChanged)) == "target_changed",
              "scope: target_changed name");
        check(std::string(ChatScopeSelector::event_name(
                  ChatScopeEventKind::kClosed)) == "closed",
              "scope: closed name");
        check(std::string(ChatScopeSelector::row_kind_name(
                  ChatScopeRowKind::kScope)) == "scope",
              "scope: scope row name");
        check(std::string(ChatScopeSelector::row_kind_name(
                  ChatScopeRowKind::kTarget)) == "target",
              "scope: target row name");
        check(ChatScopeSelector::scope_for_row(0) == ChatScope::kNearby,
              "scope: row 0 is nearby");
        check(ChatScopeSelector::scope_for_row(1) == ChatScope::kWhisper,
              "scope: row 1 is whisper");
        check(ChatScopeSelector::scope_for_row(2) == ChatScope::kShout,
              "scope: row 2 is shout");
        check(ChatScopeSelector::scope_for_row(7) == ChatScope::kNearby,
              "scope: other row defaults nearby");

        // Invalid panels refuse everything.
        {
            SocialRoster roster;
            AvatarRig rig;
            ChatScopeSelector null_roster(nullptr, &rig);
            check(!null_roster.is_valid(), "scope: null roster invalid");
            check(null_roster.row_count() == 0, "scope: null roster no rows");
            check(null_roster.row_label(0).empty(),
                  "scope: null roster no label");
            check(!null_roster.handle_click(0.5, 0.5),
                  "scope: null roster click refused");
            check(!null_roster.set_scope(ChatScope::kShout),
                  "scope: null roster set refused");
            check(!null_roster.ready_to_send(),
                  "scope: null roster not ready");
            check(null_roster.summary_line() == "scope panel: invalid",
                  "scope: null roster summary");
            ChatScopeSelector null_rig(&roster, nullptr);
            check(!null_rig.is_valid(), "scope: null rig invalid");
            ChatScopeConfig bad;
            bad.max_targets = 0;
            ChatScopeSelector bad_cfg(&roster, &rig, bad);
            check(!bad_cfg.is_valid(), "scope: bad config invalid");
            UiPanel bad_panel = default_chat_scope_panel();
            bad_panel.width_m = 0.0;
            ChatScopeSelector bad_ui(&roster, &rig, bad_panel);
            check(!bad_ui.is_valid(), "scope: bad panel invalid");
        }

        // Default panel: nearby, four rows, labels, row_at.
        {
            SocialRoster roster;
            AvatarRig rig;
            ChatScopeSelector panel(&roster, &rig,
                                    default_chat_scope_panel(9));
            check(panel.is_valid(), "scope: default valid");
            check(panel.scope() == ChatScope::kNearby, "scope: default nearby");
            check(panel.whisper_target_id().empty(),
                  "scope: default no target");
            check(panel.whisper_target_name().empty(),
                  "scope: default no target name");
            check(panel.row_count() == 4, "scope: default four rows");
            check(panel.row_kind(0) == ChatScopeRowKind::kScope,
                  "scope: row 0 scope");
            check(panel.row_kind(2) == ChatScopeRowKind::kScope,
                  "scope: row 2 scope");
            check(panel.row_kind(3) == ChatScopeRowKind::kClose,
                  "scope: row 3 close");
            check(panel.row_kind(4) == ChatScopeRowKind::kInvalid,
                  "scope: row 4 invalid");
            check(panel.row_kind(-1) == ChatScopeRowKind::kInvalid,
                  "scope: row -1 invalid");
            check(panel.row_label(0) == "Nearby (20 m) [current]",
                  "scope: nearby label");
            check(panel.row_label(1) == "Whisper (10 m)",
                  "scope: whisper label");
            check(panel.row_label(2) == "Shout (100 m)",
                  "scope: shout label");
            check(panel.row_label(3) == "Close", "scope: close label");
            check(panel.row_label(4).empty(),
                  "scope: out of range label empty");
            check(panel.row_at(1.0) == 0, "scope: v 1 row 0");
            check(panel.row_at(0.75) == 1, "scope: v .75 row 1");
            check(panel.row_at(0.5) == 2, "scope: v .5 row 2");
            check(panel.row_at(0.25) == 3, "scope: v .25 row 3");
            check(panel.row_at(0.0) == 3, "scope: v 0 row 3");
            check(panel.row_at(-0.1) == -1, "scope: v negative refused");
            check(panel.row_at(1.1) == -1, "scope: v over refused");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "scope: v NaN refused");
            check(panel.ready_to_send(), "scope: nearby ready");
            check(!panel.whisper_target_left(),
                  "scope: no target not left");
            check(panel.summary_line() == "chat scope: nearby (20 m)",
                  "scope: nearby summary");
            check(near(panel.panel().height_m, 0.4),
                  "scope: default height 0.4");
            // Refused clicks leave the scope alone.
            check(!panel.handle_click(0.5, 1.5),
                  "scope: v outside refused");
            check(panel.scope() == ChatScope::kNearby,
                  "scope: refused click scope unchanged");
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.5),
                  "scope: NaN u refused");
            check(!panel.handle_click(
                      0.5, std::numeric_limits<double>::quiet_NaN()),
                  "scope: NaN v refused");
        }

        // Whisper with an empty roster: scope sets, no target.
        {
            SocialRoster roster;
            AvatarRig rig;
            ChatScopeSelector panel(&roster, &rig);
            check(panel.handle_click(0.5, centre_v(1, 4)),
                  "scope: empty whisper click runs");
            check(panel.scope() == ChatScope::kWhisper,
                  "scope: empty whisper scope set");
            check(panel.whisper_target_id().empty(),
                  "scope: empty whisper no target");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kScopeChanged &&
                      panel.events()[0].scope == ChatScope::kWhisper &&
                      panel.events()[0].agent_id.empty(),
                  "scope: empty whisper event");
            check(panel.row_count() == 4, "scope: empty whisper four rows");
            check(!panel.ready_to_send(), "scope: empty whisper not ready");
            check(panel.summary_line() == "chat scope: whisper (no target)",
                  "scope: empty whisper summary");
            // Clicking Whisper again with nothing to pick is a
            // no-op success with no event.
            check(panel.handle_click(0.5, centre_v(1, 4)),
                  "scope: empty whisper re-click runs");
            check(panel.events().empty(),
                  "scope: empty whisper re-click no event");
            // An avatar arrives; the same click now picks them.
            check(roster.update_presence(
                      make_presence("cy", "Cy", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: empty Cy arrives");
            check(panel.handle_click(0.5, centre_v(1, 4)),
                  "scope: arrived whisper click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kScopeChanged &&
                      panel.events()[0].agent_id == "cy" &&
                      panel.events()[0].name == "Cy",
                  "scope: arrived whisper picks Cy");
            check(panel.whisper_target_id() == "cy",
                  "scope: arrived whisper target Cy");
            check(panel.ready_to_send(), "scope: arrived whisper ready");
            check(panel.summary_line() ==
                      "chat scope: whisper to Cy (10 m)",
                  "scope: arrived whisper summary");
        }

        // Whisper targets in ground-plane nearest order (El on
        // a platform 50 m up but 2 m away horizontally is
        // second, ahead of Ada at 3 m on the ground).
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: Ada arrives");
            check(roster.update_presence(
                      make_presence("bo", "Bo", 10.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: Bo arrives");
            check(roster.update_presence(
                      make_presence("cy", "Cy", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: Cy arrives");
            check(roster.update_presence(
                      make_presence("el", "El", 2.0, 0.0, 50.0, 0.0), 0.0),
                  "scope: El arrives");
            ChatScopeSelector panel(&roster, &rig);
            check(panel.handle_click(0.5, centre_v(1, 4)),
                  "scope: whisper click runs");
            check(panel.scope() == ChatScope::kWhisper,
                  "scope: whisper scope set");
            check(panel.whisper_target_id() == "cy",
                  "scope: whisper auto-picks nearest Cy");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kScopeChanged &&
                      panel.events()[0].agent_id == "cy",
                  "scope: whisper event picks Cy");
            check(panel.row_count() == 8, "scope: whisper eight rows");
            check(panel.row_kind(3) == ChatScopeRowKind::kTarget,
                  "scope: row 3 target");
            check(panel.row_kind(6) == ChatScopeRowKind::kTarget,
                  "scope: row 6 target");
            check(panel.row_kind(7) == ChatScopeRowKind::kClose,
                  "scope: row 7 close");
            check(panel.row_label(3) == "Cy — 1.0 m [target]",
                  "scope: Cy target label");
            check(panel.row_label(4) == "El — 2.0 m",
                  "scope: El target label");
            check(panel.row_label(5) == "Ada — 3.0 m",
                  "scope: Ada target label");
            check(panel.row_label(6) == "Bo — 10.0 m",
                  "scope: Bo target label");
            check(panel.row_label(7) == "Close",
                  "scope: whisper close label");
            check(near(panel.panel().height_m, 0.8),
                  "scope: whisper height 0.8");
            check(panel.ready_to_send(), "scope: whisper ready");
            check(panel.summary_line() ==
                      "chat scope: whisper to Cy (10 m)",
                  "scope: whisper summary");
            // Pick Ada as the target from the rows.
            check(panel.handle_click(0.5, centre_v(5, 8)),
                  "scope: Ada target click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kTargetChanged &&
                      panel.events()[0].scope == ChatScope::kWhisper &&
                      panel.events()[0].agent_id == "ada" &&
                      panel.events()[0].name == "Ada",
                  "scope: Ada target event");
            check(panel.whisper_target_id() == "ada",
                  "scope: target is Ada");
            check(panel.whisper_target_name() == "Ada",
                  "scope: target name Ada");
            check(panel.scope() == ChatScope::kWhisper,
                  "scope: target click keeps Whisper");
            check(panel.row_label(3) == "Cy — 1.0 m",
                  "scope: Cy loses target marker");
            check(panel.row_label(5) == "Ada — 3.0 m [target]",
                  "scope: Ada gains target marker");
            check(panel.summary_line() ==
                      "chat scope: whisper to Ada (10 m)",
                  "scope: Ada summary");
            // Clicking Whisper again with a target is a no-op.
            check(panel.handle_click(0.5, centre_v(1, 8)),
                  "scope: current whisper re-click runs");
            check(panel.events().empty(),
                  "scope: current whisper re-click no event");
            check(panel.whisper_target_id() == "ada",
                  "scope: re-click keeps Ada");
            // Back to Nearby clears the target.
            check(panel.handle_click(0.5, centre_v(0, 8)),
                  "scope: nearby click runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kScopeChanged &&
                      panel.events()[0].scope == ChatScope::kNearby &&
                      panel.events()[0].agent_id.empty(),
                  "scope: nearby event clears target");
            check(panel.scope() == ChatScope::kNearby,
                  "scope: nearby scope set");
            check(panel.whisper_target_id().empty(),
                  "scope: nearby clears target");
            check(panel.row_count() == 4, "scope: nearby four rows");
            // Shout, then Shout again is a no-op.
            check(panel.handle_click(0.5, centre_v(2, 4)),
                  "scope: shout click runs");
            check(panel.scope() == ChatScope::kShout,
                  "scope: shout scope set");
            check(panel.summary_line() == "chat scope: shout (100 m)",
                  "scope: shout summary");
            check(panel.handle_click(0.5, centre_v(2, 4)),
                  "scope: current shout re-click runs");
            check(panel.events().empty(),
                  "scope: current shout re-click no event");
            // Programmatic scope + target setters.
            check(panel.set_scope(ChatScope::kWhisper),
                  "scope: set Whisper runs");
            check(panel.whisper_target_id() == "cy",
                  "scope: set Whisper re-picks Cy");
            check(panel.set_whisper_target("bo"),
                  "scope: set target Bo runs");
            check(panel.whisper_target_id() == "bo" &&
                      panel.whisper_target_name() == "Bo",
                  "scope: set target Bo stored");
            check(!panel.set_whisper_target("ghost"),
                  "scope: set unknown target refused");
            check(panel.whisper_target_id() == "bo",
                  "scope: refused set keeps Bo");
            check(!panel.set_whisper_target(""),
                  "scope: set empty target refused");
            check(!panel.set_scope(static_cast<ChatScope>(7)),
                  "scope: set bad scope refused");
            check(panel.scope() == ChatScope::kWhisper &&
                      panel.whisper_target_id() == "bo",
                  "scope: refused set keeps Whisper Bo");
            // The target leaves: not ready, summary marks it.
            check(roster.remove_presence("bo"), "scope: Bo leaves");
            check(!panel.ready_to_send(), "scope: left target not ready");
            check(panel.whisper_target_left(),
                  "scope: left target flagged");
            check(panel.summary_line() ==
                      "chat scope: whisper to Bo (10 m) (left)",
                  "scope: left target summary");
            check(panel.row_count() == 7,
                  "scope: left target seven rows");
            // Picking another target from the rows repairs it.
            check(panel.handle_click(0.5, centre_v(4, 7)),
                  "scope: El target click runs");
            check(panel.whisper_target_id() == "el",
                  "scope: El repairs target");
            check(panel.ready_to_send(), "scope: El ready again");
            // A stored target for a left avatar cannot be
            // set back programmatically.
            check(panel.set_scope(ChatScope::kNearby),
                  "scope: set Nearby runs");
            check(!panel.set_whisper_target("bo"),
                  "scope: set left target refused");
            // Whisper re-picks the nearest live avatar.
            check(panel.set_scope(ChatScope::kWhisper),
                  "scope: set Whisper again runs");
            check(panel.whisper_target_id() == "cy",
                  "scope: set Whisper re-picks Cy again");
        }

        // The +1e-9 row boundary: with five rows a click
        // exactly at v 0.8 lands on row 1 (Whisper), not
        // row 0 — 1.0 - 0.8 is 0.19999999999999996 in binary.
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence("cy", "Cy", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: boundary Cy arrives");
            ChatScopeConfig one;
            one.max_targets = 1;
            ChatScopeSelector panel(&roster, &rig, one);
            check(panel.set_scope(ChatScope::kWhisper),
                  "scope: boundary Whisper runs");
            check(panel.row_count() == 5, "scope: boundary five rows");
            check(panel.row_at(0.8) == 1, "scope: boundary v .8 row 1");
            check(panel.row_at(0.6) == 2, "scope: boundary v .6 row 2");
            check(panel.row_at(0.4) == 3, "scope: boundary v .4 row 3");
            check(panel.row_at(0.2) == 4, "scope: boundary v .2 row 4");
        }

        // The target display cap keeps the nearest targets.
        {
            SocialRoster roster;
            AvatarRig rig;
            check(roster.update_presence(
                      make_presence("cy", "Cy", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: cap Cy arrives");
            check(roster.update_presence(
                      make_presence("el", "El", 2.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: cap El arrives");
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.0), 0.0),
                  "scope: cap Ada arrives");
            ChatScopeConfig two;
            two.max_targets = 2;
            ChatScopeSelector panel(&roster, &rig, two);
            check(panel.set_scope(ChatScope::kWhisper),
                  "scope: cap Whisper runs");
            check(panel.row_count() == 6, "scope: cap six rows");
            check(panel.row_label(3) == "Cy — 1.0 m [target]",
                  "scope: cap Cy listed");
            check(panel.row_label(4) == "El — 2.0 m",
                  "scope: cap El listed");
            check(panel.row_label(5) == "Close",
                  "scope: cap Ada past cap");
            // The cap is display-only: set_whisper_target
            // still reaches Ada.
            check(panel.set_whisper_target("ada"),
                  "scope: cap set Ada runs");
            check(panel.whisper_target_id() == "ada",
                  "scope: cap Ada target set");
        }

        // handle_ui_event wiring + hidden panel refusal.
        {
            SocialRoster roster;
            AvatarRig rig;
            ChatScopeSelector panel(&roster, &rig,
                                    default_chat_scope_panel(9));
            UiEvent press;
            press.kind = UiEventKind::kPress;
            press.panel_id = 9;
            press.u = 0.5;
            press.v = centre_v(2, 4);
            check(!panel.handle_ui_event(press),
                  "scope: ui press ignored");
            check(panel.scope() == ChatScope::kNearby,
                  "scope: ui press scope unchanged");
            UiEvent other;
            other.kind = UiEventKind::kClick;
            other.panel_id = 8;
            other.u = 0.5;
            other.v = centre_v(2, 4);
            check(!panel.handle_ui_event(other),
                  "scope: ui other panel ignored");
            check(panel.scope() == ChatScope::kNearby,
                  "scope: ui other scope unchanged");
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 9;
            click.u = 0.5;
            click.v = centre_v(2, 4);
            check(panel.handle_ui_event(click), "scope: ui click runs");
            check(panel.scope() == ChatScope::kShout,
                  "scope: ui click sets Shout");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kScopeChanged,
                  "scope: ui click one event");
            UiEvent bad_v = click;
            bad_v.v = 1.5;
            check(!panel.handle_ui_event(bad_v),
                  "scope: ui v outside refused");
            UiEvent nan_u = click;
            nan_u.u = std::numeric_limits<double>::quiet_NaN();
            check(!panel.handle_ui_event(nan_u),
                  "scope: ui NaN u refused");
            // Close through the UI event hides the panel, and
            // a hidden panel refuses clicks.
            UiEvent close;
            close.kind = UiEventKind::kClick;
            close.panel_id = 9;
            close.u = 0.5;
            close.v = centre_v(3, 4);
            check(panel.handle_ui_event(close), "scope: ui Close runs");
            check(!panel.visible(), "scope: ui Close hides");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          ChatScopeEventKind::kClosed &&
                      panel.events()[0].scope == ChatScope::kShout,
                  "scope: ui Close event carries scope");
            check(!panel.handle_click(0.5, centre_v(0, 4)),
                  "scope: hidden click refused");
            check(panel.last_error() == "panel is hidden",
                  "scope: hidden click error");
            check(panel.scope() == ChatScope::kShout,
                  "scope: hidden click scope unchanged");
            panel.set_visible(true);
            check(panel.handle_click(0.5, centre_v(0, 4)),
                  "scope: re-shown click runs");
            check(panel.scope() == ChatScope::kNearby,
                  "scope: re-shown click sets Nearby");
        }
    }

    // --- M9.7 voice level meter -----------------------------------------
    {
        auto make_presence = [](const char* id, const char* name, double x,
                                double y, double z, double level) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = level;
            return p;
        };

        // Config validation.
        check(valid_voice_level_config(VoiceLevelConfig()),
              "levels: default config valid");
        {
            VoiceLevelConfig bad;
            bad.quiet_below = 0.6;
            check(!valid_voice_level_config(bad),
                  "levels: quiet at loud refused");
        }
        {
            VoiceLevelConfig bad;
            bad.quiet_below = 0.7;
            check(!valid_voice_level_config(bad),
                  "levels: quiet above loud refused");
        }
        {
            VoiceLevelConfig bad;
            bad.loud_at = 1.5;
            check(!valid_voice_level_config(bad),
                  "levels: loud over 1 refused");
        }
        {
            VoiceLevelConfig bad;
            bad.quiet_below = -0.1;
            check(!valid_voice_level_config(bad),
                  "levels: quiet below 0 refused");
        }
        {
            VoiceLevelConfig bad;
            bad.max_display = 0;
            check(!valid_voice_level_config(bad),
                  "levels: display cap 0 refused");
        }
        {
            VoiceLevelConfig bad;
            bad.max_display = 513;
            check(!valid_voice_level_config(bad),
                  "levels: display cap 513 refused");
        }
        {
            VoiceLevelConfig bad;
            bad.bar_width = 0;
            check(!valid_voice_level_config(bad),
                  "levels: bar width 0 refused");
        }
        {
            VoiceLevelConfig bad;
            bad.bar_width = 41;
            check(!valid_voice_level_config(bad),
                  "levels: bar width 41 refused");
        }
        {
            VoiceLevelConfig bad;
            bad.local_timeout_s = 0.0;
            check(!valid_voice_level_config(bad),
                  "levels: local timeout 0 refused");
        }

        // An invalid meter reads as nothing live, and refuses
        // local reports.
        {
            VoiceLevelMeter null_meter(nullptr);
            check(!null_meter.is_valid(), "levels: null roster invalid");
            check(!null_meter.set_local_level(0.5, 0.0),
                  "levels: null roster set refused");
            check(null_meter.last_error() == "invalid voice level meter",
                  "levels: null roster set error");
            check(near(null_meter.local_level(0.0), -1.0),
                  "levels: null roster local -1");
            check(!null_meter.local_live(0.0),
                  "levels: null roster local not live");
            check(!null_meter.local_loud(0.0),
                  "levels: null roster local not loud");
            check(!null_meter.local_quiet(0.0),
                  "levels: null roster local not quiet");
            check(near(null_meter.level_of("ada", 0.0), -1.0),
                  "levels: null roster level -1");
            check(!null_meter.has_level("ada", 0.0),
                  "levels: null roster no level");
            check(!null_meter.is_loud("ada", 0.0),
                  "levels: null roster not loud");
            check(!null_meter.is_quiet("ada", 0.0),
                  "levels: null roster not quiet");
            check(null_meter.count(0.0) == 0,
                  "levels: null roster count 0");
            check(null_meter.level_lines(0.0).empty(),
                  "levels: null roster no lines");
            check(null_meter.loudest_line(0.0).empty(),
                  "levels: null roster no loudest line");
            check(null_meter.loudest_name(0.0).empty(),
                  "levels: null roster no loudest name");
            check(near(null_meter.loudest_level(0.0), -1.0),
                  "levels: null roster loudest -1");
            check(null_meter.last_error() ==
                      "invalid voice level meter",
                  "levels: null roster queries leave the set error");
            VoiceLevelConfig bad;
            bad.max_display = 0;
            SocialRoster roster;
            VoiceLevelMeter bad_cfg(&roster, bad);
            check(!bad_cfg.is_valid(), "levels: bad config invalid");
            check(!bad_cfg.set_local_level(0.5, 0.0),
                  "levels: bad config set refused");
            check(near(bad_cfg.local_level(0.0), -1.0),
                  "levels: bad config local -1");
            check(bad_cfg.count(0.0) == 0,
                  "levels: bad config count 0");
        }

        // Empty roster, no local level: nothing live.
        {
            SocialRoster roster;
            VoiceLevelMeter meter(&roster);
            check(meter.is_valid(), "levels: empty valid");
            check(meter.count(0.0) == 0, "levels: empty count 0");
            check(meter.level_lines(0.0).empty(),
                  "levels: empty no lines");
            check(meter.loudest_line(0.0).empty(),
                  "levels: empty no loudest line");
            check(meter.loudest_name(0.0).empty(),
                  "levels: empty no loudest name");
            check(near(meter.loudest_level(0.0), -1.0),
                  "levels: empty loudest -1");
            check(near(meter.level_of("ada", 0.0), -1.0),
                  "levels: empty level -1");
            check(meter.last_error().empty(),
                  "levels: empty queries set no error");
        }

        // The wearer's mic level: thresholds, inclusive
        // timeout boundary, refusals.
        {
            SocialRoster roster;
            VoiceLevelMeter meter(&roster);
            check(meter.set_local_level(0.8, 0.0),
                  "levels: local set runs");
            check(near(meter.local_level(0.0), 0.8),
                  "levels: local reads 0.8");
            check(meter.local_live(0.0), "levels: local live at set");
            check(meter.local_loud(0.0), "levels: local 0.8 loud");
            check(!meter.local_quiet(0.0), "levels: local 0.8 not quiet");
            check(meter.count(0.0) == 1, "levels: local count 1");
            check(meter.level_lines(0.0).size() == 1 &&
                      meter.level_lines(0.0)[0] == "You [########--] 0.80",
                  "levels: local line");
            check(meter.loudest_line(0.0) == "Loudest: You (0.80)",
                  "levels: local loudest line");
            check(meter.loudest_name(0.0) == "You",
                  "levels: local loudest name");
            check(near(meter.loudest_level(0.0), 0.8),
                  "levels: local loudest level");
            // Exactly at the 2 s timeout the level still lives.
            check(meter.local_live(2.0), "levels: local live at timeout");
            check(near(meter.local_level(2.0), 0.8),
                  "levels: local reads at timeout");
            check(!meter.local_live(2.0001),
                  "levels: local stale past timeout");
            check(near(meter.local_level(2.0001), -1.0),
                  "levels: local -1 past timeout");
            check(meter.count(2.0001) == 0,
                  "levels: local count 0 past timeout");
            // A now before the last report reads as not live.
            check(near(meter.local_level(-1.0), -1.0),
                  "levels: local -1 before report");
            // Refusals leave the level alone.
            check(!meter.set_local_level(1.5, 3.0),
                  "levels: local over 1 refused");
            check(meter.last_error() == "level must be in [0, 1]",
                  "levels: local over 1 error");
            check(!meter.set_local_level(-0.1, 3.0),
                  "levels: local below 0 refused");
            check(!meter.set_local_level(
                      std::numeric_limits<double>::quiet_NaN(), 3.0),
                  "levels: local NaN refused");
            check(!meter.set_local_level(
                      0.5, std::numeric_limits<double>::quiet_NaN()),
                  "levels: local NaN time refused");
            check(near(meter.local_level(1.0), 0.8),
                  "levels: refused sets leave level alone");
            // A later successful set, then an earlier time is
            // backwards.
            check(meter.set_local_level(0.7, 3.0),
                  "levels: local later set runs");
            check(!meter.set_local_level(0.5, 1.0),
                  "levels: local backwards refused");
            check(meter.last_error() == "clock moved backwards",
                  "levels: local backwards error");
            check(near(meter.local_level(3.0), 0.7),
                  "levels: backwards set leaves level alone");
            // The thresholds themselves: exactly at loud_at is
            // loud, exactly at quiet_below is not quiet.
            check(meter.set_local_level(0.6, 4.0),
                  "levels: local at loud set runs");
            check(meter.local_loud(4.0), "levels: local at loud is loud");
            check(meter.set_local_level(0.15, 5.0),
                  "levels: local at quiet set runs");
            check(!meter.local_quiet(5.0),
                  "levels: local at quiet not quiet");
            check(!meter.local_loud(5.0),
                  "levels: local at quiet not loud");
            check(meter.set_local_level(0.0, 6.0),
                  "levels: local zero set runs");
            check(meter.local_quiet(6.0), "levels: local zero quiet");
            check(meter.level_lines(6.0).size() == 1 &&
                      meter.level_lines(6.0)[0] == "You [----------] 0.00",
                  "levels: local zero line");
        }

        // Remote levels from the roster: ordering, bars,
        // loud / quiet, the loudest headline.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.9), 0.0),
                  "levels: Ada arrives");
            check(roster.update_presence(
                      make_presence("bo", "Bo", 10.0, 0.0, 0.0, 0.2), 0.0),
                  "levels: Bo arrives");
            check(roster.update_presence(
                      make_presence("cy", "Cy", 1.0, 0.0, 0.0, 0.0), 0.0),
                  "levels: Cy arrives");
            VoiceLevelMeter meter(&roster);
            check(meter.count(0.0) == 3, "levels: remote count 3");
            check(near(meter.level_of("ada", 0.0), 0.9),
                  "levels: Ada level 0.9");
            check(near(meter.level_of("bo", 0.0), 0.2),
                  "levels: Bo level 0.2");
            check(near(meter.level_of("cy", 0.0), 0.0),
                  "levels: Cy level 0");
            check(near(meter.level_of("nobody", 0.0), -1.0),
                  "levels: unknown level -1");
            check(meter.has_level("ada", 0.0), "levels: Ada has level");
            check(!meter.has_level("nobody", 0.0),
                  "levels: unknown has no level");
            check(meter.is_loud("ada", 0.0), "levels: Ada loud");
            check(!meter.is_loud("bo", 0.0), "levels: Bo not loud");
            check(!meter.is_quiet("ada", 0.0), "levels: Ada not quiet");
            check(!meter.is_quiet("bo", 0.0), "levels: Bo not quiet");
            check(meter.is_quiet("cy", 0.0), "levels: Cy quiet");
            check(!meter.is_loud("nobody", 0.0),
                  "levels: unknown not loud");
            check(!meter.is_quiet("nobody", 0.0),
                  "levels: unknown not quiet");
            const std::vector<std::string> lines = meter.level_lines(0.0);
            check(lines.size() == 3, "levels: three lines");
            check(lines[0] == "Ada [#########-] 0.90",
                  "levels: Ada line first");
            check(lines[1] == "Bo [##--------] 0.20",
                  "levels: Bo line second");
            check(lines[2] == "Cy [----------] 0.00",
                  "levels: Cy line third");
            check(meter.loudest_line(0.0) == "Loudest: Ada (0.90)",
                  "levels: loudest line");
            check(meter.loudest_name(0.0) == "Ada",
                  "levels: loudest name");
            check(near(meter.loudest_level(0.0), 0.9),
                  "levels: loudest level");
            // A refresh moves the level and the order.
            check(roster.update_presence(
                      make_presence("bo", "Bo", 10.0, 0.0, 0.0, 1.0), 1.0),
                  "levels: Bo refreshes to 1.0");
            check(meter.loudest_line(1.0) == "Loudest: Bo (1.00)",
                  "levels: refresh moves loudest");
            check(meter.level_lines(1.0)[0] == "Bo [##########] 1.00",
                  "levels: full bar at 1.0");
            // Ties break by display name ascending.
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 1.0), 2.0),
                  "levels: Ada refreshes to 1.0");
            const std::vector<std::string> tied = meter.level_lines(2.0);
            check(tied.size() == 3, "levels: tied three lines");
            check(tied[0] == "Ada [##########] 1.00",
                  "levels: tie Ada first");
            check(tied[1] == "Bo [##########] 1.00",
                  "levels: tie Bo second");
        }

        // The wearer sorts with the roster by level.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.9), 0.0),
                  "levels: mixed Ada arrives");
            VoiceLevelMeter meter(&roster);
            check(meter.set_local_level(0.95, 0.0),
                  "levels: mixed local set runs");
            check(meter.count(0.0) == 2, "levels: mixed count 2");
            const std::vector<std::string> lines = meter.level_lines(0.0);
            check(lines.size() == 2, "levels: mixed two lines");
            check(lines[0] == "You [#########-] 0.95",
                  "levels: mixed You first");
            check(lines[1] == "Ada [#########-] 0.90",
                  "levels: mixed Ada second");
            check(meter.loudest_line(0.0) == "Loudest: You (0.95)",
                  "levels: mixed loudest You");
            check(meter.loudest_name(0.0) == "You",
                  "levels: mixed loudest name You");
            // The local level going stale drops the wearer out
            // of the readout while Ada stays.
            check(meter.count(2.0001) == 1,
                  "levels: mixed count 1 past local timeout");
            check(meter.level_lines(2.0001).size() == 1 &&
                      meter.level_lines(2.0001)[0] ==
                          "Ada [#########-] 0.90",
                  "levels: mixed Ada alone past local timeout");
        }

        // Remote staleness follows the roster's own prune
        // boundary: live at exactly stale_after_s, gone past
        // it — and gone entirely once the roster prunes.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.9), 0.0),
                  "levels: stale Ada arrives");
            VoiceLevelMeter meter(&roster);
            check(meter.has_level("ada", 10.0),
                  "levels: live at stale boundary");
            check(!meter.has_level("ada", 10.0001),
                  "levels: stale past boundary");
            check(near(meter.level_of("ada", 10.0001), -1.0),
                  "levels: stale level -1");
            check(meter.count(10.0001) == 0,
                  "levels: stale count 0");
            check(meter.loudest_line(10.0001).empty(),
                  "levels: stale no loudest line");
            check(roster.prune_stale(10.0001) == 1,
                  "levels: roster prunes Ada");
            check(!meter.has_level("ada", 10.0001),
                  "levels: pruned still no level");
            // A now before the record's last_seen reads as
            // not live, not as an error.
            SocialRoster roster2;
            check(roster2.update_presence(
                      make_presence("bo", "Bo", 1.0, 0.0, 0.0, 0.5), 5.0),
                  "levels: early Bo arrives");
            VoiceLevelMeter meter2(&roster2);
            check(!meter2.has_level("bo", 4.0),
                  "levels: before last_seen not live");
            check(meter2.last_error().empty(),
                  "levels: before last_seen sets no error");
        }

        // A muted avatar shows no level; unmuting restores
        // the readout without a fresh report.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.9), 0.0),
                  "levels: muted Ada arrives");
            check(roster.update_presence(
                      make_presence("bo", "Bo", 10.0, 0.0, 0.0, 0.2), 0.0),
                  "levels: muted Bo arrives");
            VoiceLevelMeter meter(&roster);
            check(roster.mute("ada"), "levels: Ada muted");
            check(!meter.has_level("ada", 0.0),
                  "levels: muted Ada no level");
            check(near(meter.level_of("ada", 0.0), -1.0),
                  "levels: muted Ada level -1");
            check(meter.count(0.0) == 1, "levels: muted count 1");
            check(meter.level_lines(0.0).size() == 1 &&
                      meter.level_lines(0.0)[0] == "Bo [##--------] 0.20",
                  "levels: muted only Bo listed");
            check(meter.loudest_line(0.0) == "Loudest: Bo (0.20)",
                  "levels: muted loudest Bo");
            check(roster.unmute("ada"), "levels: Ada unmuted");
            check(meter.has_level("ada", 0.0),
                  "levels: unmuted Ada level back");
            check(near(meter.level_of("ada", 0.0), 0.9),
                  "levels: unmuted Ada level 0.9");
        }

        // The display cap and a narrow bar.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("ada", "Ada", 3.0, 0.0, 0.0, 0.9), 0.0),
                  "levels: cap Ada arrives");
            check(roster.update_presence(
                      make_presence("bo", "Bo", 10.0, 0.0, 0.0, 0.5), 0.0),
                  "levels: cap Bo arrives");
            check(roster.update_presence(
                      make_presence("cy", "Cy", 1.0, 0.0, 0.0, 0.1), 0.0),
                  "levels: cap Cy arrives");
            VoiceLevelConfig cap_cfg;
            cap_cfg.max_display = 2;
            VoiceLevelMeter capped(&roster, cap_cfg);
            const std::vector<std::string> lines = capped.level_lines(0.0);
            check(lines.size() == 2, "levels: cap two lines");
            check(lines[0] == "Ada [#########-] 0.90",
                  "levels: cap Ada first");
            check(lines[1] == "Bo [#####-----] 0.50",
                  "levels: cap Bo second");
            check(capped.count(0.0) == 3,
                  "levels: cap count still 3");
            check(capped.loudest_line(0.0) == "Loudest: Ada (0.90)",
                  "levels: cap loudest unaffected");
            VoiceLevelConfig narrow_cfg;
            narrow_cfg.bar_width = 4;
            VoiceLevelMeter narrow(&roster, narrow_cfg);
            const std::vector<std::string> narrow_lines =
                narrow.level_lines(0.0);
            check(narrow_lines.size() == 3, "levels: narrow three lines");
            check(narrow_lines[0] == "Ada [###-] 0.90",
                  "levels: narrow Ada bar");
            check(narrow_lines[1] == "Bo [##--] 0.50",
                  "levels: narrow Bo bar");
            check(narrow_lines[2] == "Cy [----] 0.10",
                  "levels: narrow Cy bar");
        }
    }

    // --- M10.1 gesture picker panel ------------------------------------
    {
        // Names.
        check(std::string(GesturePickerPanel::event_name(
                  GesturePickerEventKind::kGestureStarted)) ==
                  "gesture-started",
              "picker: started name");
        check(std::string(GesturePickerPanel::event_name(
                  GesturePickerEventKind::kGestureStopped)) ==
                  "gesture-stopped",
              "picker: stopped name");
        check(std::string(GesturePickerPanel::event_name(
                  GesturePickerEventKind::kGestureFinished)) ==
                  "gesture-finished",
              "picker: finished name");
        check(std::string(GesturePickerPanel::event_name(
                  GesturePickerEventKind::kClosed)) == "closed",
              "picker: closed name");
        check(std::string(GesturePickerPanel::event_name(
                  static_cast<GesturePickerEventKind>(99))) == "unknown",
              "picker: unknown event name");
        check(std::string(GesturePickerPanel::row_kind_name(
                  GesturePickerRowKind::kGesture)) == "gesture",
              "picker: gesture row kind name");
        check(std::string(GesturePickerPanel::row_kind_name(
                  GesturePickerRowKind::kStop)) == "stop",
              "picker: stop row kind name");
        check(std::string(GesturePickerPanel::row_kind_name(
                  GesturePickerRowKind::kClose)) == "close",
              "picker: close row kind name");
        check(std::string(GesturePickerPanel::row_kind_name(
                  GesturePickerRowKind::kInvalid)) == "invalid",
              "picker: invalid row kind name");

        // Default panel geometry: the same reach and height as
        // the settings, teleport, and friends panels.
        {
            UiPanel def = default_gesture_picker_panel(7);
            check(def.id == 7, "picker: default id");
            check(near3(def.center, 1.5, 0.0, 1.6),
                  "picker: default centre");
            check(near(def.width_m, 0.9), "picker: default width");
            check(near(def.height_m, 1.0), "picker: default height");
            check(valid_ui_panel(def), "picker: default panel valid");
        }

        // An invalid panel refuses everything and reads as
        // nothing.
        {
            GesturePickerPanel null_player(nullptr);
            check(!null_player.is_valid(), "picker: null player invalid");
            check(null_player.row_count() == 0,
                  "picker: null player row count 0");
            check(null_player.row_kind(0) ==
                      GesturePickerRowKind::kInvalid,
                  "picker: null player row kind invalid");
            check(null_player.row_at(0.5) == -1,
                  "picker: null player row_at -1");
            check(null_player.row_label(0).empty(),
                  "picker: null player row label empty");
            check(!null_player.handle_click(0.5, 0.95, 0.0),
                  "picker: null player click refused");
            check(null_player.last_error() ==
                      "invalid gesture picker panel",
                  "picker: null player click error");
            check(!null_player.tick(0.0),
                  "picker: null player tick refused");
            check(null_player.current_kind() == GestureKind::kInvalid,
                  "picker: null player current invalid");
            check(!null_player.is_playing(),
                  "picker: null player not playing");
            check(null_player.summary_line(0.0) ==
                      "gesture panel: invalid",
                  "picker: null player summary");
            GesturePlayer player;
            UiPanel bad;
            bad.id = 0;
            bad.height_m = 0.0;
            GesturePickerPanel bad_panel(&player, bad);
            check(!bad_panel.is_valid(), "picker: bad panel invalid");
            check(!bad_panel.handle_click(0.5, 0.95, 0.0),
                  "picker: bad panel click refused");
        }

        // Rows: eight gestures, then Stop, then Close.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            check(panel.is_valid(), "picker: valid");
            check(panel.row_count() == 10, "picker: row count 10");
            for (int row = 0; row < 8; ++row) {
                check(panel.row_kind(row) ==
                          GesturePickerRowKind::kGesture,
                      "picker: gesture row kind");
            }
            check(panel.row_kind(8) == GesturePickerRowKind::kStop,
                  "picker: stop row kind");
            check(panel.row_kind(9) == GesturePickerRowKind::kClose,
                  "picker: close row kind");
            check(panel.row_kind(10) == GesturePickerRowKind::kInvalid,
                  "picker: row 10 invalid");
            check(panel.row_kind(-1) == GesturePickerRowKind::kInvalid,
                  "picker: row -1 invalid");
            check(GesturePickerPanel::gesture_for_row(0) ==
                      GestureKind::kWave,
                  "picker: row 0 is wave");
            check(GesturePickerPanel::gesture_for_row(2) ==
                      GestureKind::kPoint,
                  "picker: row 2 is point");
            check(GesturePickerPanel::gesture_for_row(7) ==
                      GestureKind::kDance,
                  "picker: row 7 is dance");
            check(GesturePickerPanel::gesture_for_row(8) ==
                      GestureKind::kInvalid,
                  "picker: row 8 no gesture");
            check(GesturePickerPanel::gesture_for_row(-1) ==
                      GestureKind::kInvalid,
                  "picker: row -1 no gesture");
        }

        // row_at: boundaries belong to the row below, with the
        // +1e-9 epsilon on exact decimal boundaries.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            check(panel.row_at(0.95) == 0, "picker: v 0.95 row 0");
            check(panel.row_at(0.85) == 1, "picker: v 0.85 row 1");
            check(panel.row_at(0.8) == 2, "picker: v 0.8 row 2");
            check(panel.row_at(0.15) == 8, "picker: v 0.15 row 8");
            check(panel.row_at(0.05) == 9, "picker: v 0.05 row 9");
            check(panel.row_at(1.0) == 0, "picker: v 1.0 row 0");
            check(panel.row_at(0.0) == 9, "picker: v 0.0 row 9");
            check(panel.row_at(-0.1) == -1, "picker: v -0.1 refused");
            check(panel.row_at(1.1) == -1, "picker: v 1.1 refused");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "picker: v NaN refused");
        }

        // Row labels: capitalised names with the looping flag
        // or default duration, " [playing]" on the current
        // gesture, Stop and Close.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            check(panel.row_label(0) == "Wave (looping)",
                  "picker: wave label");
            check(panel.row_label(1) == "Nod (1.5 s)",
                  "picker: nod label");
            check(panel.row_label(2) == "Point (looping)",
                  "picker: point label");
            check(panel.row_label(3) == "Shrug (1.2 s)",
                  "picker: shrug label");
            check(panel.row_label(4) == "Bow (2.0 s)",
                  "picker: bow label");
            check(panel.row_label(5) == "Clap (looping)",
                  "picker: clap label");
            check(panel.row_label(6) == "Laugh (2.5 s)",
                  "picker: laugh label");
            check(panel.row_label(7) == "Dance (looping)",
                  "picker: dance label");
            check(panel.row_label(8) == "Stop gesture",
                  "picker: stop label");
            check(panel.row_label(9) == "Close",
                  "picker: close label");
            check(panel.row_label(10).empty(),
                  "picker: row 10 label empty");
            check(panel.row_label(-1).empty(),
                  "picker: row -1 label empty");
            check(panel.handle_click(0.5, 0.95, 0.0),
                  "picker: wave click runs");
            check(panel.row_label(0) == "Wave (looping) [playing]",
                  "picker: playing wave label");
            check(panel.row_label(1) == "Nod (1.5 s)",
                  "picker: idle nod label unchanged");
        }

        // Clicks: start, replace, stop, the idle-Stop no-op,
        // close, and the hidden-panel refusal.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            check(panel.handle_click(0.5, 0.95, 0.0),
                  "picker: start wave runs");
            check(player.is_playing() &&
                      player.current_kind() == GestureKind::kWave,
                  "picker: wave playing");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          GesturePickerEventKind::kGestureStarted &&
                      panel.events()[0].gesture == GestureKind::kWave &&
                      near(panel.events()[0].at_s, 0.0),
                  "picker: wave start event");
            check(panel.summary_line(0.0) ==
                      "Gesture: wave (looping, 0.0 s)",
                  "picker: wave summary");
            // Starting a second gesture stops the first one
            // first, inside the player.
            check(panel.handle_click(0.5, 0.85, 1.0),
                  "picker: start nod runs");
            check(player.current_kind() == GestureKind::kNod,
                  "picker: nod replaces wave");
            check(player.events().size() == 2 &&
                      player.events()[0].kind ==
                          GestureEventKind::kStopped &&
                      player.events()[0].gesture == GestureKind::kWave &&
                      player.events()[1].kind ==
                          GestureEventKind::kStarted &&
                      player.events()[1].gesture == GestureKind::kNod,
                  "picker: replace stops wave first");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          GesturePickerEventKind::kGestureStarted &&
                      panel.events()[0].gesture == GestureKind::kNod,
                  "picker: nod start event only");
            // Stop stops the playing gesture.
            check(panel.handle_click(0.5, 0.15, 2.0),
                  "picker: stop click runs");
            check(!player.is_playing(), "picker: stopped idle");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          GesturePickerEventKind::kGestureStopped &&
                      panel.events()[0].gesture == GestureKind::kNod &&
                      near(panel.events()[0].at_s, 2.0),
                  "picker: stop event");
            // Stop while idle is a no-op success with no event.
            check(panel.handle_click(0.5, 0.15, 2.5),
                  "picker: idle stop runs");
            check(panel.events().empty(),
                  "picker: idle stop no event");
            check(!player.is_playing(), "picker: idle stop stays idle");
            check(panel.summary_line(2.5) == "Gesture: none",
                  "picker: idle summary");
            // Close carries the gesture that was playing.
            check(panel.handle_click(0.5, 0.25, 3.0),
                  "picker: start dance runs");
            check(panel.handle_click(0.5, 0.05, 4.0),
                  "picker: close click runs");
            check(!panel.visible(), "picker: closed hidden");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          GesturePickerEventKind::kClosed &&
                      panel.events()[0].gesture == GestureKind::kDance &&
                      near(panel.events()[0].at_s, 4.0),
                  "picker: close event carries dance");
            check(player.is_playing(),
                  "picker: close does not stop the gesture");
            // A hidden panel refuses clicks.
            check(!panel.handle_click(0.5, 0.95, 5.0),
                  "picker: hidden click refused");
            check(panel.last_error() ==
                      "gesture picker panel is hidden",
                  "picker: hidden click error");
            check(player.current_kind() == GestureKind::kDance,
                  "picker: hidden click leaves gesture alone");
            panel.set_visible(true);
            check(panel.handle_click(0.5, 0.95, 5.0),
                  "picker: re-shown click runs");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: re-shown click starts wave");
        }

        // Refusals: a backwards clock and non-finite inputs
        // leave the gesture untouched.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            check(panel.handle_click(0.5, 0.95, 5.0),
                  "picker: refusal wave starts");
            check(!panel.handle_click(0.5, 0.85, 4.0),
                  "picker: backwards click refused");
            check(panel.last_error() == "clock moved backwards",
                  "picker: backwards click error");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: backwards click leaves wave playing");
            check(!panel.handle_click(
                      0.5, 0.95,
                      std::numeric_limits<double>::quiet_NaN()),
                  "picker: NaN time refused");
            check(panel.last_error() == "time must be finite",
                  "picker: NaN time error");
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.95,
                      6.0),
                  "picker: NaN u refused");
            check(panel.last_error() ==
                      "click coordinates must be finite",
                  "picker: NaN u error");
            check(!panel.handle_click(0.5,
                                      std::numeric_limits<double>::quiet_NaN(),
                                      6.0),
                  "picker: NaN v refused");
            check(!panel.handle_click(0.5, 1.5, 6.0),
                  "picker: v outside refused");
            check(panel.last_error() == "click is outside the panel",
                  "picker: v outside error");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: refused clicks leave wave playing");
        }

        // handle_ui_event: clicks on this panel's id run, other
        // ids and other kinds are ignored.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 0;
            click.u = 0.5;
            click.v = 0.95;
            check(panel.handle_ui_event(click, 0.0),
                  "picker: ui click runs");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: ui click starts wave");
            UiEvent wrong;
            wrong.kind = UiEventKind::kClick;
            wrong.panel_id = 99;
            wrong.u = 0.5;
            wrong.v = 0.85;
            check(!panel.handle_ui_event(wrong, 1.0),
                  "picker: wrong panel id ignored");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: wrong id leaves wave playing");
            UiEvent hover_only;
            hover_only.kind = UiEventKind::kHoverEnter;
            hover_only.panel_id = 0;
            hover_only.u = 0.5;
            hover_only.v = 0.85;
            check(!panel.handle_ui_event(hover_only, 1.0),
                  "picker: hover event ignored");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: hover leaves wave playing");
        }

        // tick: a one-shot gesture finishes at its exact end
        // time while the panel is open; a looping gesture
        // never finishes on a tick.
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player);
            check(panel.handle_click(0.5, 0.85, 0.0),
                  "picker: tick nod starts");
            check(panel.tick(1.4), "picker: tick before end runs");
            check(panel.events().empty(),
                  "picker: tick before end no event");
            check(player.is_playing(),
                  "picker: nod still playing before end");
            check(panel.tick(1.5), "picker: tick at end runs");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          GesturePickerEventKind::kGestureFinished &&
                      panel.events()[0].gesture == GestureKind::kNod &&
                      near(panel.events()[0].at_s, 1.5),
                  "picker: finish event at exact end");
            check(!player.is_playing(),
                  "picker: nod idle after finish");
            check(panel.handle_click(0.5, 0.95, 2.0),
                  "picker: tick wave starts");
            check(panel.tick(100.0), "picker: tick looping runs");
            check(panel.events().empty(),
                  "picker: looping tick no event");
            check(player.is_playing(),
                  "picker: wave still playing after tick");
            check(!panel.tick(50.0),
                  "picker: backwards tick refused");
            check(panel.last_error() == "clock moved backwards",
                  "picker: backwards tick error");
            check(!panel.tick(
                      std::numeric_limits<double>::quiet_NaN()),
                  "picker: NaN tick refused");
            check(panel.last_error() == "time must be finite",
                  "picker: NaN tick error");
            check(player.is_playing(),
                  "picker: refused ticks leave wave playing");
        }

        // End to end through the laser pointer: the panel
        // centre is (1.5, 0, 1.6), 1.0 m high, so the middle
        // of the wave row (row 0 of 10, v 0.95) sits at
        // (1.5, 0, 2.05) — and the ray from (0, 0, 2.05)
        // through it is (1.5, 0, 0).
        {
            GesturePlayer player;
            GesturePickerPanel panel(&player,
                                     default_gesture_picker_panel(21));
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "picker: pointer add panel runs");
            const double ray_origin[3] = {0.0, 0.0, 2.05};
            const double ray_dir[3] = {1.5, 0.0, 0.0};
            check(pointer.update(ray_origin, ray_dir, false),
                  "picker: pointer aim runs");
            check(pointer.hover().panel_id == 21,
                  "picker: pointer hovers the panel");
            check(near(pointer.hover().v, 0.95),
                  "picker: pointer hover v is the wave row");
            check(pointer.update(ray_origin, ray_dir, true),
                  "picker: pointer press runs");
            check(pointer.update(ray_origin, ray_dir, false),
                  "picker: pointer release runs");
            bool saw_click = false;
            UiEvent click_event;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) {
                    saw_click = true;
                    click_event = event;
                }
            }
            check(saw_click, "picker: pointer emits click");
            check(click_event.panel_id == 21,
                  "picker: click is on the panel");
            check(panel.handle_ui_event(click_event, 0.0),
                  "picker: pointer click runs");
            check(player.current_kind() == GestureKind::kWave,
                  "picker: pointer click starts wave");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          GesturePickerEventKind::kGestureStarted &&
                      panel.events()[0].gesture == GestureKind::kWave,
                  "picker: pointer click event");
        }
    }

    // --- M10.2 push-to-talk / mic mute -----------------------------------
    {
        check(std::string(mic_mode_name(MicMode::kOpen)) == "open mic",
              "mic: open mode name");
        check(std::string(mic_mode_name(MicMode::kPushToTalk)) ==
                  "push-to-talk",
              "mic: push-to-talk mode name");
        check(std::string(mic_mode_name(
                  static_cast<MicMode>(99))) == "",
              "mic: invalid mode name empty");
        check(std::string(MicState::event_name(MicEventKind::kMuted)) ==
                  "muted",
              "mic: muted event name");
        check(std::string(MicState::event_name(MicEventKind::kUnmuted)) ==
                  "unmuted",
              "mic: unmuted event name");
        check(std::string(
                  MicState::event_name(MicEventKind::kTalkStarted)) ==
                  "talk started",
              "mic: talk started event name");
        check(std::string(
                  MicState::event_name(MicEventKind::kTalkStopped)) ==
                  "talk stopped",
              "mic: talk stopped event name");
        check(std::string(
                  MicState::event_name(MicEventKind::kModeChanged)) ==
                  "mode changed",
              "mic: mode changed event name");
        check(std::string(MicState::event_name(
                  static_cast<MicEventKind>(99))) == "",
              "mic: invalid event name empty");

        // Defaults: open mic, unmuted, not held, live.
        {
            MicState mic;
            check(mic.mode() == MicMode::kOpen, "mic: default open mode");
            check(!mic.is_muted(), "mic: default unmuted");
            check(!mic.is_talk_held(), "mic: default not held");
            check(mic.is_live(), "mic: default live");
            check(mic.events().empty(), "mic: default no events");
            check(mic.last_error().empty(), "mic: default no error");
            check(mic.summary_line() == "Mic: live (open mic)",
                  "mic: default summary line");
        }

        // Mute / unmute in open mode, with the live flip and
        // the event order (action first, then the live change).
        {
            MicState mic;
            check(mic.set_muted(true), "mic: mute runs");
            check(mic.is_muted(), "mic: muted after set");
            check(!mic.is_live(), "mic: not live while muted");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kMuted &&
                      mic.events()[1].kind == MicEventKind::kTalkStopped,
                  "mic: mute events");
            check(mic.summary_line() == "Mic: muted",
                  "mic: muted summary line");
            check(mic.set_muted(true), "mic: re-mute runs");
            check(mic.events().empty(), "mic: re-mute is a no-op");
            check(mic.is_muted(), "mic: re-mute stays muted");
            check(mic.set_muted(false), "mic: unmute runs");
            check(!mic.is_muted(), "mic: unmuted after clear");
            check(mic.is_live(), "mic: live again after unmute");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kUnmuted &&
                      mic.events()[1].kind == MicEventKind::kTalkStarted,
                  "mic: unmute events");
            check(mic.toggle_muted(), "mic: toggle mutes");
            check(mic.is_muted(), "mic: toggle muted");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kMuted &&
                      mic.events()[1].kind == MicEventKind::kTalkStopped,
                  "mic: toggle mute events");
            check(mic.toggle_muted(), "mic: toggle unmutes");
            check(!mic.is_muted(), "mic: toggle unmuted");
        }

        // Push-to-talk: press / release, with the live flip.
        {
            MicState mic;
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: switch to push-to-talk runs");
            check(mic.mode() == MicMode::kPushToTalk,
                  "mic: push-to-talk mode set");
            check(!mic.is_live(), "mic: not live in ptt unheld");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kModeChanged &&
                      mic.events()[1].kind == MicEventKind::kTalkStopped,
                  "mic: open to ptt events");
            check(mic.summary_line() ==
                      "Mic: push-to-talk (not talking)",
                  "mic: ptt unheld summary line");
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: re-set ptt runs");
            check(mic.events().empty(), "mic: re-set mode is a no-op");
            check(mic.press_talk(), "mic: press talk runs");
            check(mic.is_talk_held(), "mic: held after press");
            check(mic.is_live(), "mic: live while held");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kTalkStarted,
                  "mic: press events");
            check(mic.summary_line() == "Mic: live (push-to-talk)",
                  "mic: ptt held summary line");
            check(mic.press_talk(), "mic: re-press runs");
            check(mic.events().empty(), "mic: re-press is a no-op");
            check(mic.release_talk(), "mic: release runs");
            check(!mic.is_talk_held(), "mic: not held after release");
            check(!mic.is_live(), "mic: not live after release");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kTalkStopped,
                  "mic: release events");
            check(mic.release_talk(), "mic: re-release runs");
            check(mic.events().empty(), "mic: re-release is a no-op");
        }

        // set_talk_held() feeds the raw button state: repeated
        // calls with the same value are no-ops.
        {
            MicState mic;
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: held test ptt runs");
            check(mic.set_talk_held(true), "mic: set held runs");
            check(mic.is_live(), "mic: set held live");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kTalkStarted,
                  "mic: set held events");
            check(mic.set_talk_held(true), "mic: set held again runs");
            check(mic.events().empty(), "mic: set held again is a no-op");
            check(mic.set_talk_held(false), "mic: set released runs");
            check(!mic.is_live(), "mic: set released not live");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kTalkStopped,
                  "mic: set released events");
            check(mic.set_talk_held(false),
                  "mic: set released again runs");
            check(mic.events().empty(),
                  "mic: set released again is a no-op");
        }

        // Mute wins over hold, and the hold is remembered:
        // unmuting while still holding starts transmitting
        // again with no fresh press.
        {
            MicState mic;
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: mute-hold ptt runs");
            check(mic.press_talk(), "mic: mute-hold press runs");
            check(mic.is_live(), "mic: mute-hold live before mute");
            check(mic.set_muted(true), "mic: mute-hold mute runs");
            check(!mic.is_live(), "mic: mute-hold not live while muted");
            check(mic.is_talk_held(), "mic: mute keeps the hold");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kMuted &&
                      mic.events()[1].kind == MicEventKind::kTalkStopped,
                  "mic: mute-hold mute events");
            check(mic.set_muted(false), "mic: mute-hold unmute runs");
            check(mic.is_live(), "mic: hold remembered across mute");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kUnmuted &&
                      mic.events()[1].kind == MicEventKind::kTalkStarted,
                  "mic: mute-hold unmute events");
            check(mic.release_talk(), "mic: mute-hold release runs");
            check(!mic.is_live(), "mic: mute-hold silent after release");
        }

        // Pressing talk while muted in push-to-talk records
        // the hold without going live; the unmute then
        // starts transmitting on the remembered hold.
        {
            MicState mic;
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: muted press ptt runs");
            check(mic.set_muted(true), "mic: muted press mute runs");
            check(mic.press_talk(), "mic: press while muted runs");
            check(mic.is_talk_held(), "mic: muted press records hold");
            check(!mic.is_live(), "mic: muted press stays silent");
            check(mic.events().empty(), "mic: muted press no events");
            check(mic.set_muted(false), "mic: muted press unmute runs");
            check(mic.is_live(), "mic: muted press hold goes live");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kUnmuted &&
                      mic.events()[1].kind == MicEventKind::kTalkStarted,
                  "mic: muted press unmute events");
        }

        // Press / release in open mode are no-ops: the mic is
        // already live, holding means nothing there and is
        // not recorded.
        {
            MicState mic;
            check(mic.press_talk(), "mic: open press runs");
            check(!mic.is_talk_held(), "mic: open press records nothing");
            check(mic.is_live(), "mic: open press stays live");
            check(mic.events().empty(), "mic: open press no events");
            check(mic.release_talk(), "mic: open release runs");
            check(mic.events().empty(), "mic: open release no events");
        }

        // A mode switch clears the hold and flips live only
        // when the live state actually changes.
        {
            MicState mic;
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: switch clears hold ptt runs");
            check(mic.press_talk(), "mic: switch clears hold press runs");
            check(mic.is_live(), "mic: switch clears hold live");
            check(mic.set_mode(MicMode::kOpen),
                  "mic: switch back to open runs");
            check(!mic.is_talk_held(), "mic: switch clears the hold");
            check(mic.is_live(), "mic: open stays live after switch");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kModeChanged,
                  "mic: switch to open events");
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: switch to ptt again runs");
            check(!mic.is_talk_held(),
                  "mic: no stale hold after switching back");
            check(!mic.is_live(), "mic: ptt silent without a hold");
            check(mic.events().size() == 2 &&
                      mic.events()[0].kind == MicEventKind::kModeChanged &&
                      mic.events()[1].kind == MicEventKind::kTalkStopped,
                  "mic: switch to ptt again events");
        }

        // A mode switch while muted changes no live state:
        // only kModeChanged, nothing else.
        {
            MicState mic;
            check(mic.set_muted(true), "mic: muted switch mute runs");
            check(mic.set_mode(MicMode::kPushToTalk),
                  "mic: muted switch to ptt runs");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kModeChanged,
                  "mic: muted switch events");
            check(!mic.is_live(), "mic: muted switch stays silent");
            check(mic.set_mode(MicMode::kOpen),
                  "mic: muted switch back runs");
            check(mic.events().size() == 1 &&
                      mic.events()[0].kind == MicEventKind::kModeChanged,
                  "mic: muted switch back events");
            check(!mic.is_live(), "mic: muted switch back stays silent");
        }

        // An invalid mode is refused: the state is untouched
        // and last_error names it.
        {
            MicState mic;
            check(!mic.set_mode(static_cast<MicMode>(99)),
                  "mic: invalid mode refused");
            check(mic.last_error() == "invalid mic mode",
                  "mic: invalid mode error");
            check(mic.mode() == MicMode::kOpen,
                  "mic: invalid mode leaves mode alone");
            check(mic.is_live(), "mic: invalid mode leaves live alone");
            check(mic.events().empty(), "mic: invalid mode no events");
            check(!mic.set_mode(static_cast<MicMode>(-1)),
                  "mic: negative mode refused");
            check(mic.mode() == MicMode::kOpen,
                  "mic: negative mode leaves mode alone");
        }
    }

    // --- M10.3 canned chat phrases ---------------------------------------
    {
        check(std::string(CannedPhrasesPanel::event_name(
                  CannedPhraseEventKind::kPhraseInserted)) ==
                  "phrase-inserted",
              "phrases: inserted event name");
        check(std::string(CannedPhrasesPanel::event_name(
                  CannedPhraseEventKind::kPhraseSent)) == "phrase-sent",
              "phrases: sent event name");
        check(std::string(CannedPhrasesPanel::event_name(
                  CannedPhraseEventKind::kClosed)) == "closed",
              "phrases: closed event name");
        check(std::string(CannedPhrasesPanel::event_name(
                  static_cast<CannedPhraseEventKind>(99))) == "unknown",
              "phrases: invalid event name unknown");
        check(std::string(CannedPhrasesPanel::row_kind_name(
                  CannedPhraseRowKind::kPhrase)) == "phrase",
              "phrases: phrase row kind name");
        check(std::string(CannedPhrasesPanel::row_kind_name(
                  CannedPhraseRowKind::kClose)) == "close",
              "phrases: close row kind name");
        check(std::string(CannedPhrasesPanel::row_kind_name(
                  CannedPhraseRowKind::kInvalid)) == "invalid",
              "phrases: invalid row kind name");
        check(std::string(phrase_target_name(PhraseTarget::kDraft)) ==
                  "to draft",
              "phrases: draft target name");
        check(std::string(phrase_target_name(
                  PhraseTarget::kSendDirect)) == "direct send",
              "phrases: direct target name");
        check(std::string(phrase_target_name(
                  static_cast<PhraseTarget>(99))) == "",
              "phrases: invalid target name empty");

        // The phrase table: eight fixed replies, in order.
        check(canned_phrase_count() == 8, "phrases: table has 8");
        check(std::string(canned_phrase_text(0)) == "Hello!",
              "phrases: row 0 is Hello!");
        check(std::string(canned_phrase_text(1)) == "Follow me",
              "phrases: row 1 is Follow me");
        check(std::string(canned_phrase_text(2)) == "Thank you",
              "phrases: row 2 is Thank you");
        check(std::string(canned_phrase_text(3)) == "BRB",
              "phrases: row 3 is BRB");
        check(std::string(canned_phrase_text(4)) == "LOL",
              "phrases: row 4 is LOL");
        check(std::string(canned_phrase_text(5)) == "Yes",
              "phrases: row 5 is Yes");
        check(std::string(canned_phrase_text(6)) == "No",
              "phrases: row 6 is No");
        check(std::string(canned_phrase_text(7)) == "Goodbye!",
              "phrases: row 7 is Goodbye!");
        check(canned_phrase_text(-1) == nullptr,
              "phrases: -1 has no phrase");
        check(canned_phrase_text(8) == nullptr,
              "phrases: 8 has no phrase");
        check(CannedPhrasesPanel::phrase_for_row(0) == "Hello!",
              "phrases: phrase_for_row 0");
        check(CannedPhrasesPanel::phrase_for_row(7) == "Goodbye!",
              "phrases: phrase_for_row 7");
        check(CannedPhrasesPanel::phrase_for_row(8).empty(),
              "phrases: phrase_for_row Close empty");
        check(CannedPhrasesPanel::phrase_for_row(-1).empty(),
              "phrases: phrase_for_row -1 empty");

        // The default panel: 0.9 m wide, nine 0.1 m rows.
        {
            UiPanel def = default_canned_phrases_panel(3);
            check(def.id == 3, "phrases: default panel id");
            check(def.center[0] == 1.5 && def.center[1] == 0.0 &&
                      def.center[2] == 1.6,
                  "phrases: default panel centre");
            check(def.width_m == 0.9, "phrases: default panel width");
            check(def.height_m == 0.9, "phrases: default panel height");
            check(def.orientation[3] == 1.0,
                  "phrases: default panel faces +X");
        }

        // Rows, labels, and the row_at boundary convention.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel panel(&keyboard);
            check(panel.is_valid(), "phrases: draft-only panel valid");
            check(panel.row_count() == 9, "phrases: row count 9");
            check(panel.target() == PhraseTarget::kDraft,
                  "phrases: default target is draft");
            check(panel.visible(), "phrases: default visible");
            for (int row = 0; row < 8; ++row) {
                check(panel.row_kind(row) ==
                          CannedPhraseRowKind::kPhrase,
                      "phrases: phrase row kind");
            }
            check(panel.row_kind(8) == CannedPhraseRowKind::kClose,
                  "phrases: Close row kind");
            check(panel.row_kind(9) == CannedPhraseRowKind::kInvalid,
                  "phrases: row 9 invalid");
            check(panel.row_kind(-1) == CannedPhraseRowKind::kInvalid,
                  "phrases: row -1 invalid");
            check(panel.row_label(0) == "Hello!",
                  "phrases: row 0 label");
            check(panel.row_label(7) == "Goodbye!",
                  "phrases: row 7 label");
            check(panel.row_label(8) == "Close",
                  "phrases: Close row label");
            check(panel.row_label(9).empty(),
                  "phrases: row 9 label empty");
            check(panel.row_label(-1).empty(),
                  "phrases: row -1 label empty");
            check(panel.row_at(1.0) == 0, "phrases: v 1.0 is row 0");
            check(panel.row_at(0.0) == 8, "phrases: v 0.0 is row 8");
            check(panel.row_at(0.5) == 4, "phrases: v 0.5 is row 4");
            check(panel.row_at(0.9444) == 0,
                  "phrases: row 0 centre");
            check(panel.row_at(0.8333) == 1,
                  "phrases: row 1 centre");
            check(panel.row_at(0.1667) == 7,
                  "phrases: row 7 centre");
            check(panel.row_at(0.0556) == 8,
                  "phrases: Close row centre");
            // An exact decimal boundary belongs to the row
            // below it (the +1e-9 epsilon): v = 1 - 2/9 is
            // the row 1 / row 2 boundary, and lands in row 2.
            check(panel.row_at(1.0 - 2.0 / 9.0) == 2,
                  "phrases: boundary belongs to the row below");
            check(panel.row_at(1.0 - 8.0 / 9.0) == 8,
                  "phrases: last boundary is Close");
            check(panel.row_at(-0.1) == -1,
                  "phrases: v below 0 has no row");
            check(panel.row_at(1.1) == -1,
                  "phrases: v above 1 has no row");
            check(panel.row_at(std::numeric_limits<double>::quiet_NaN()) ==
                      -1,
                  "phrases: NaN v has no row");
            check(panel.summary_line() ==
                      "Canned phrases: 8 phrases (to draft)",
                  "phrases: draft summary line");
        }

        // Draft inserts: the phrase lands in the keyboard
        // draft, a space separating it from existing text.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel panel(&keyboard);
            check(panel.handle_click(0.5, 0.9444, 10.0),
                  "phrases: click Hello! runs");
            check(keyboard.text() == "Hello!",
                  "phrases: Hello! in the draft");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          CannedPhraseEventKind::kPhraseInserted &&
                      panel.events()[0].text == "Hello!" &&
                      panel.events()[0].at_s == 10.0,
                  "phrases: insert event");
            check(panel.handle_click(0.5, 0.8333, 11.0),
                  "phrases: click Follow me runs");
            check(keyboard.text() == "Hello! Follow me",
                  "phrases: space separates phrases");
            check(panel.events().size() == 1 &&
                      panel.events()[0].text == "Follow me",
                  "phrases: second insert event");
            check(panel.handle_click(0.5, 0.1667, 12.0),
                  "phrases: click Goodbye! runs");
            check(keyboard.text() == "Hello! Follow me Goodbye!",
                  "phrases: third phrase appended");
            // A trailing space the wearer typed is not
            // doubled: press space, then insert again.
            check(keyboard.press_key(4, 0),
                  "phrases: space key runs");
            check(keyboard.text() == "Hello! Follow me Goodbye! ",
                  "phrases: trailing space typed");
            check(panel.handle_click(0.5, 0.7222, 13.0),
                  "phrases: click Thank you runs");
            check(keyboard.text() ==
                      "Hello! Follow me Goodbye! Thank you",
                  "phrases: no double space");
        }

        // Close hides the panel; a hidden panel refuses
        // clicks, and showing it again lets clicks run.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel panel(&keyboard);
            check(panel.handle_click(0.5, 0.0556, 10.0),
                  "phrases: click Close runs");
            check(!panel.visible(), "phrases: Close hides the panel");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          CannedPhraseEventKind::kClosed &&
                      panel.events()[0].text.empty(),
                  "phrases: closed event");
            check(!panel.handle_click(0.5, 0.9444, 11.0),
                  "phrases: hidden click refused");
            check(panel.last_error() == "canned phrases panel is hidden",
                  "phrases: hidden click error");
            check(keyboard.text().empty(),
                  "phrases: hidden click leaves draft alone");
            check(panel.events().empty(),
                  "phrases: hidden click no events");
            panel.set_visible(true);
            check(panel.handle_click(0.5, 0.9444, 12.0),
                  "phrases: shown click runs again");
            check(keyboard.text() == "Hello!",
                  "phrases: shown click inserts");
        }

        // Refusals: v outside [0, 1], non-finite coordinates
        // or time — the draft is untouched, no events.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel panel(&keyboard);
            check(!panel.handle_click(0.5, 1.5, 10.0),
                  "phrases: v above 1 refused");
            check(panel.last_error() == "click is outside the panel",
                  "phrases: v above 1 error");
            check(!panel.handle_click(0.5, -0.5, 10.0),
                  "phrases: v below 0 refused");
            check(!panel.handle_click(
                      std::numeric_limits<double>::quiet_NaN(), 0.9444,
                      10.0),
                  "phrases: NaN u refused");
            check(panel.last_error() == "click coordinates must be finite",
                  "phrases: NaN u error");
            check(!panel.handle_click(0.5, 0.9444,
                      std::numeric_limits<double>::infinity()),
                  "phrases: infinite time refused");
            check(panel.last_error() == "time must be finite",
                  "phrases: infinite time error");
            check(keyboard.text().empty(),
                  "phrases: refusals leave draft alone");
            check(panel.events().empty(),
                  "phrases: refusals no events");
        }

        // handle_ui_event: only a click on this panel's id.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel panel(&keyboard);
            UiEvent hover;
            hover.kind = UiEventKind::kHoverEnter;
            hover.panel_id = 0;
            hover.u = 0.5;
            hover.v = 0.9444;
            check(!panel.handle_ui_event(hover, 10.0),
                  "phrases: hover ignored");
            check(keyboard.text().empty(),
                  "phrases: hover inserts nothing");
            UiEvent other;
            other.kind = UiEventKind::kClick;
            other.panel_id = 99;
            other.u = 0.5;
            other.v = 0.9444;
            check(!panel.handle_ui_event(other, 10.0),
                  "phrases: other panel click ignored");
            check(keyboard.text().empty(),
                  "phrases: other panel inserts nothing");
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 0;
            click.u = 0.5;
            click.v = 0.9444;
            check(panel.handle_ui_event(click, 10.0),
                  "phrases: own click runs");
            check(keyboard.text() == "Hello!",
                  "phrases: own click inserts");
        }

        // insert_text() on the keyboard itself: verbatim
        // paste, shift untouched, per-byte events, cap.
        {
            VrKeyboard keyboard;
            check(!keyboard.insert_text(""),
                  "keyboard: empty insert refused");
            check(keyboard.last_error() == "nothing to insert",
                  "keyboard: empty insert error");
            check(keyboard.insert_text("Hi"), "keyboard: insert runs");
            check(keyboard.text() == "Hi", "keyboard: insert lands");
            check(keyboard.events().size() == 2 &&
                      keyboard.events()[0].kind ==
                          KeyboardEventKind::kCharTyped &&
                      keyboard.events()[0].text == "H" &&
                      keyboard.events()[1].text == "i",
                  "keyboard: insert events per byte");
            // Shift stays armed through a paste: the phrase
            // keeps the case it was written in.
            check(keyboard.press_key(3, 0), "keyboard: shift press runs");
            check(keyboard.shift_armed(), "keyboard: shift armed");
            check(keyboard.insert_text("Ab"),
                  "keyboard: insert with shift runs");
            check(keyboard.text() == "HiAb",
                  "keyboard: insert is verbatim");
            check(keyboard.shift_armed(),
                  "keyboard: insert leaves shift armed");
            check(keyboard.events().size() == 2 &&
                      keyboard.events()[0].text == "A" &&
                      keyboard.events()[1].text == "b",
                  "keyboard: insert with shift events");
            // The cap refuses: the draft is untouched.
            KeyboardConfig small;
            small.max_chars = 5;
            VrKeyboard capped(small);
            check(capped.insert_text("Hi"), "keyboard: capped insert runs");
            check(!capped.insert_text("Hello!"),
                  "keyboard: insert past cap refused");
            check(capped.last_error() == "draft past the character cap",
                  "keyboard: insert past cap error");
            check(capped.text() == "Hi",
                  "keyboard: capped refusal leaves draft alone");
            check(capped.events().empty(),
                  "keyboard: capped refusal no events");
        }

        // A phrase that would overflow the draft cap is
        // refused by the panel, with the keyboard's error.
        {
            KeyboardConfig small;
            small.max_chars = 5;
            VrKeyboard keyboard(small);
            CannedPhrasesPanel panel(&keyboard);
            check(keyboard.insert_text("Hi!"),
                  "phrases: cap setup insert runs");
            check(!panel.handle_click(0.5, 0.9444, 10.0),
                  "phrases: cap overflow refused");
            check(panel.last_error() == "draft past the character cap",
                  "phrases: cap overflow error");
            check(keyboard.text() == "Hi!",
                  "phrases: cap overflow leaves draft alone");
            check(panel.events().empty(),
                  "phrases: cap overflow no events");
        }

        // Direct send: the phrase posts to the log as a
        // local echo, in order, with the wearer's identity.
        {
            VrKeyboard keyboard;
            ChatLog log;
            CannedPhrasesPanel panel(&keyboard, &log, "agent-1", "Tinker");
            check(panel.is_valid(), "phrases: both destinations valid");
            check(panel.set_target(PhraseTarget::kSendDirect),
                  "phrases: switch to direct runs");
            check(panel.target() == PhraseTarget::kSendDirect,
                  "phrases: direct target set");
            check(panel.summary_line() ==
                      "Canned phrases: 8 phrases (direct send)",
                  "phrases: direct summary line");
            check(panel.handle_click(0.5, 0.7222, 10.0),
                  "phrases: direct click runs");
            check(log.count() == 1, "phrases: one message logged");
            check(log.messages()[0].text == "Thank you",
                  "phrases: logged phrase text");
            check(log.messages()[0].from_self,
                  "phrases: logged phrase is local echo");
            check(log.messages()[0].agent_id == "agent-1",
                  "phrases: logged agent id");
            check(log.messages()[0].display_name == "Tinker",
                  "phrases: logged display name");
            check(log.messages()[0].posted_s == 10.0,
                  "phrases: logged phrase stamp");
            check(log.unread_count() == 1,
                  "phrases: direct send marks unread");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          CannedPhraseEventKind::kPhraseSent &&
                      panel.events()[0].text == "Thank you" &&
                      panel.events()[0].at_s == 10.0,
                  "phrases: sent event");
            check(keyboard.text().empty(),
                  "phrases: direct send leaves draft alone");
            // A backwards clock is refused by the log, and
            // the panel refuses with the log's error.
            check(!panel.handle_click(0.5, 0.9444, 5.0),
                  "phrases: backwards direct refused");
            check(panel.last_error() == "now_s went backwards",
                  "phrases: backwards direct error");
            check(log.count() == 1,
                  "phrases: backwards direct leaves log alone");
            check(panel.events().empty(),
                  "phrases: backwards direct no events");
            // Switching back to draft inserts instead.
            check(panel.set_target(PhraseTarget::kDraft),
                  "phrases: switch back to draft runs");
            check(panel.handle_click(0.5, 0.9444, 11.0),
                  "phrases: draft click after switch runs");
            check(keyboard.text() == "Hello!",
                  "phrases: draft click after switch inserts");
            check(log.count() == 1,
                  "phrases: draft click leaves log alone");
        }

        // A draft-only panel refuses direct sends (no log),
        // and a log-only panel refuses draft inserts (no
        // keyboard) — the target switch itself always runs.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel draft_only(&keyboard);
            check(draft_only.set_target(PhraseTarget::kSendDirect),
                  "phrases: draft-only switch runs");
            check(!draft_only.handle_click(0.5, 0.9444, 10.0),
                  "phrases: draft-only direct refused");
            check(draft_only.last_error() ==
                      "no chat log for direct send",
                  "phrases: draft-only direct error");
            check(draft_only.events().empty(),
                  "phrases: draft-only direct no events");

            ChatLog log;
            CannedPhrasesPanel log_only(nullptr, &log, "agent-1",
                                        "Tinker");
            check(log_only.is_valid(), "phrases: log-only panel valid");
            check(!log_only.handle_click(0.5, 0.9444, 10.0),
                  "phrases: log-only draft refused");
            check(log_only.last_error() ==
                      "no keyboard for draft insert",
                  "phrases: log-only draft error");
            check(log.count() == 0,
                  "phrases: log-only draft posts nothing");
            check(log_only.set_target(PhraseTarget::kSendDirect),
                  "phrases: log-only switch runs");
            check(log_only.handle_click(0.5, 0.9444, 10.0),
                  "phrases: log-only direct runs");
            check(log.count() == 1,
                  "phrases: log-only direct posts");
        }

        // A bad identity is no destination: a log with an
        // empty agent id and no keyboard is an invalid panel.
        // With a keyboard present the panel is valid, but a
        // direct send still refuses on the identity.
        {
            ChatLog log;
            CannedPhrasesPanel no_dest(nullptr, &log, "", "Tinker");
            check(!no_dest.is_valid(),
                  "phrases: bad identity no destination invalid");
            check(no_dest.row_count() == 0,
                  "phrases: invalid panel row count 0");
            check(no_dest.row_kind(0) == CannedPhraseRowKind::kInvalid,
                  "phrases: invalid panel row kind");
            check(no_dest.row_at(0.5) == -1,
                  "phrases: invalid panel row_at -1");
            check(no_dest.row_label(0).empty(),
                  "phrases: invalid panel label empty");
            check(!no_dest.handle_click(0.5, 0.9444, 10.0),
                  "phrases: invalid panel click refused");
            check(no_dest.last_error() == "invalid canned phrases panel",
                  "phrases: invalid panel error");
            check(no_dest.summary_line() ==
                      "canned phrases panel: invalid",
                  "phrases: invalid panel summary line");

            VrKeyboard keyboard;
            CannedPhrasesPanel keyboard_and_bad_log(
                &keyboard, &log, "agent-1", "");
            check(keyboard_and_bad_log.is_valid(),
                  "phrases: keyboard saves bad identity panel");
            check(keyboard_and_bad_log.set_target(
                      PhraseTarget::kSendDirect),
                  "phrases: bad identity switch runs");
            check(!keyboard_and_bad_log.handle_click(0.5, 0.9444, 10.0),
                  "phrases: bad identity direct refused");
            check(keyboard_and_bad_log.last_error() ==
                      "invalid sender identity",
                  "phrases: bad identity direct error");
            check(log.count() == 0,
                  "phrases: bad identity posts nothing");
        }

        // No destination at all (neither keyboard nor log)
        // is an invalid panel.
        {
            CannedPhrasesPanel empty(nullptr, nullptr, "", "");
            check(!empty.is_valid(), "phrases: empty panel invalid");
            check(empty.row_count() == 0,
                  "phrases: empty panel row count 0");
            check(!empty.handle_click(0.5, 0.9444, 10.0),
                  "phrases: empty panel click refused");
        }

        // An invalid target is refused and leaves the
        // target untouched.
        {
            VrKeyboard keyboard;
            CannedPhrasesPanel panel(&keyboard);
            check(!panel.set_target(static_cast<PhraseTarget>(99)),
                  "phrases: invalid target refused");
            check(panel.last_error() == "invalid phrase target",
                  "phrases: invalid target error");
            check(panel.target() == PhraseTarget::kDraft,
                  "phrases: invalid target leaves target alone");
            check(!panel.set_target(static_cast<PhraseTarget>(-1)),
                  "phrases: negative target refused");
            check(panel.target() == PhraseTarget::kDraft,
                  "phrases: negative target leaves target alone");
        }
    }

    // --- M10.4 in-VR help / controls reference panel ---------------------
    {
        check(std::string(HelpPanel::event_name(
                  HelpPanelEventKind::kClosed)) == "closed",
              "help: closed event name");
        check(std::string(HelpPanel::event_name(
                  static_cast<HelpPanelEventKind>(99))) == "unknown",
              "help: invalid event name unknown");
        check(std::string(HelpPanel::row_kind_name(
                  HelpPanelRowKind::kBinding)) == "binding",
              "help: binding row kind name");
        check(std::string(HelpPanel::row_kind_name(
                  HelpPanelRowKind::kClose)) == "close",
              "help: close row kind name");
        check(std::string(HelpPanel::row_kind_name(
                  HelpPanelRowKind::kInvalid)) == "invalid",
              "help: invalid row kind name");

        // The binding table: five fixed bindings, in order.
        check(help_binding_count() == 5, "help: table has 5");
        check(std::string(help_binding_label(0)) ==
                  "Left stick — Move (forward / strafe)",
              "help: row 0 is left stick move");
        check(std::string(help_binding_label(1)) ==
                  "Right stick — Snap turn (45°)",
              "help: row 1 is snap turn 45");
        check(std::string(help_binding_label(2)) ==
                  "Squeeze + trigger (aim at ground) — Teleport",
              "help: row 2 is teleport");
        check(std::string(help_binding_label(3)) ==
                  "Trigger — Click / select",
              "help: row 3 is trigger click");
        check(std::string(help_binding_label(4)) ==
                  "Squeeze + trigger (aim at object) — Object menu",
              "help: row 4 is object menu");
        check(help_binding_label(-1) == nullptr,
              "help: -1 has no binding");
        check(help_binding_label(5) == nullptr,
              "help: 5 has no binding");

        // The default panel: 0.9 m wide, six 0.1 m rows.
        {
            UiPanel def = default_help_panel(4);
            check(def.id == 4, "help: default panel id");
            check(def.center[0] == 1.5 && def.center[1] == 0.0 &&
                      def.center[2] == 1.6,
                  "help: default panel centre");
            check(def.width_m == 0.9, "help: default panel width");
            // Six rows at 0.1 m: compare against the product,
            // not the decimal 0.6 — 6 * 0.1 does not round to
            // the double for 0.6 (0.1 is not exact in binary),
            // while 9 * 0.1 did land on 0.9's double.
            check(def.height_m ==
                      kHelpPanelRowCount * kHelpPanelRowHeightM,
                  "help: default panel height");
            check(def.orientation[3] == 1.0,
                  "help: default panel faces +X");
        }

        // Rows, labels, and the row_at boundary convention —
        // no comfort settings, so the turn row shows the
        // default.
        {
            HelpPanel panel;
            check(panel.is_valid(), "help: default panel valid");
            check(panel.row_count() == 6, "help: row count 6");
            check(panel.visible(), "help: default visible");
            check(panel.comfort() == nullptr,
                  "help: default panel has no comfort");
            for (int row = 0; row < 5; ++row) {
                check(panel.row_kind(row) ==
                          HelpPanelRowKind::kBinding,
                      "help: binding row kind");
            }
            check(panel.row_kind(5) == HelpPanelRowKind::kClose,
                  "help: Close row kind");
            check(panel.row_kind(6) == HelpPanelRowKind::kInvalid,
                  "help: row 6 invalid");
            check(panel.row_kind(-1) == HelpPanelRowKind::kInvalid,
                  "help: row -1 invalid");
            check(panel.row_label(0) ==
                      "Left stick — Move (forward / strafe)",
                  "help: row 0 label");
            check(panel.row_label(1) ==
                      "Right stick — Snap turn (45°)",
                  "help: row 1 label default");
            check(panel.row_label(2) ==
                      "Squeeze + trigger (aim at ground) — Teleport",
                  "help: row 2 label");
            check(panel.row_label(3) == "Trigger — Click / select",
                  "help: row 3 label");
            check(panel.row_label(4) ==
                      "Squeeze + trigger (aim at object) — Object menu",
                  "help: row 4 label");
            check(panel.row_label(5) == "Close",
                  "help: Close row label");
            check(panel.row_label(6).empty(),
                  "help: row 6 label empty");
            check(panel.row_label(-1).empty(),
                  "help: row -1 label empty");
            check(panel.row_at(1.0) == 0, "help: v 1.0 is row 0");
            check(panel.row_at(0.0) == 5, "help: v 0.0 is row 5");
            check(panel.row_at(0.5) == 3, "help: v 0.5 is row 3");
            check(panel.row_at(0.9167) == 0, "help: row 0 centre");
            check(panel.row_at(0.75) == 1, "help: row 1 centre");
            check(panel.row_at(0.5833) == 2, "help: row 2 centre");
            check(panel.row_at(0.4167) == 3, "help: row 3 centre");
            check(panel.row_at(0.25) == 4, "help: row 4 centre");
            check(panel.row_at(0.0833) == 5, "help: Close row centre");
            // An exact decimal boundary belongs to the row
            // below it (the +1e-9 epsilon): v = 1 - 1/6 is
            // the row 0 / row 1 boundary, and lands in row 1.
            check(panel.row_at(1.0 - 1.0 / 6.0) == 1,
                  "help: boundary belongs to row below");
            check(panel.row_at(-0.1) == -1, "help: v -0.1 no row");
            check(panel.row_at(1.1) == -1, "help: v 1.1 no row");
            check(panel.row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "help: NaN v no row");
            check(panel.summary_line() ==
                      "Help: 5 controls (snap turn 45°)",
                  "help: default summary line");
        }

        // The turn row follows the live comfort settings:
        // the configured snap angle, or "Smooth turn".
        {
            ComfortSettings comfort;
            HelpPanel panel(&comfort);
            check(panel.is_valid(), "help: comfort panel valid");
            check(panel.comfort() == &comfort,
                  "help: comfort panel holds settings");
            check(panel.row_label(1) ==
                      "Right stick — Snap turn (45°)",
                  "help: turn row default 45");
            check(comfort.set_snap_turn_angle_deg(30.0),
                  "help: set snap angle 30 runs");
            check(panel.row_label(1) ==
                      "Right stick — Snap turn (30°)",
                  "help: turn row follows 30");
            check(panel.summary_line() ==
                      "Help: 5 controls (snap turn 30°)",
                  "help: summary follows 30");
            check(comfort.set_snap_turn_angle_deg(90.0),
                  "help: set snap angle 90 runs");
            check(panel.row_label(1) ==
                      "Right stick — Snap turn (90°)",
                  "help: turn row follows 90");
            check(comfort.set_turn_mode(TurnMode::kSmooth),
                  "help: set smooth turn runs");
            check(panel.row_label(1) == "Right stick — Smooth turn",
                  "help: turn row smooth");
            check(panel.summary_line() ==
                      "Help: 5 controls (smooth turn)",
                  "help: summary smooth");
            check(comfort.set_turn_mode(TurnMode::kSnap),
                  "help: set snap turn runs");
            check(panel.row_label(1) ==
                      "Right stick — Snap turn (90°)",
                  "help: turn row back to snap keeps 90");
            // The other rows never move with the settings.
            check(panel.row_label(0) ==
                      "Left stick — Move (forward / strafe)",
                  "help: move row untouched by settings");
            check(panel.row_label(4) ==
                      "Squeeze + trigger (aim at object) — Object menu",
                  "help: menu row untouched by settings");
        }

        // Clicks: a binding row is a read-only no-op success
        // with no event; Close hides the panel with kClosed.
        {
            HelpPanel panel;
            check(panel.handle_click(0.5, 0.9167, 10.0),
                  "help: binding click runs");
            check(panel.events().empty(),
                  "help: binding click no events");
            check(panel.visible(),
                  "help: binding click leaves panel open");
            check(panel.handle_click(0.5, 0.0833, 11.0),
                  "help: Close click runs");
            check(panel.events().size() == 1,
                  "help: Close click one event");
            check(panel.events()[0].kind ==
                      HelpPanelEventKind::kClosed,
                  "help: Close click closed event");
            check(panel.events()[0].at_s == 11.0,
                  "help: Close event carries click time");
            check(!panel.visible(), "help: Close hides panel");
            check(!panel.handle_click(0.5, 0.9167, 12.0),
                  "help: hidden panel click refused");
            check(panel.last_error() == "help panel is hidden",
                  "help: hidden panel error");
            check(panel.events().empty(),
                  "help: hidden click no events");
            panel.set_visible(true);
            check(panel.visible(), "help: set_visible reopens");
            check(panel.handle_click(0.5, 0.9167, 13.0),
                  "help: reopened click runs");
        }

        // Refusals: non-finite coordinates / time, v outside
        // [0, 1] — the panel stays open and untouched.
        {
            HelpPanel panel;
            const double nan = std::numeric_limits<double>::quiet_NaN();
            check(!panel.handle_click(nan, 0.5, 10.0),
                  "help: NaN u refused");
            check(panel.last_error() ==
                      "click coordinates must be finite",
                  "help: NaN u error");
            check(!panel.handle_click(0.5, nan, 10.0),
                  "help: NaN v refused");
            check(!panel.handle_click(0.5, 0.5, nan),
                  "help: NaN time refused");
            check(panel.last_error() == "time must be finite",
                  "help: NaN time error");
            check(!panel.handle_click(0.5, -0.1, 10.0),
                  "help: v below panel refused");
            check(panel.last_error() == "click is outside the panel",
                  "help: v below error");
            check(!panel.handle_click(0.5, 1.1, 10.0),
                  "help: v above panel refused");
            check(panel.visible(), "help: refusals leave panel open");
            check(panel.events().empty(),
                  "help: refusals no events");
        }

        // handle_ui_event: only a click on this panel's id
        // runs; anything else is ignored, never an error.
        {
            UiPanel custom = default_help_panel(7);
            HelpPanel panel(nullptr, custom);
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 7;
            click.u = 0.5;
            click.v = 0.0833;
            check(panel.handle_ui_event(click, 20.0),
                  "help: ui click on Close runs");
            check(!panel.visible(), "help: ui click hides panel");
            check(panel.events().size() == 1,
                  "help: ui click one event");
            UiEvent wrong_id = click;
            wrong_id.panel_id = 8;
            check(!panel.handle_ui_event(wrong_id, 21.0),
                  "help: ui click wrong id ignored");
            UiEvent hover;
            hover.kind = UiEventKind::kHoverEnter;
            hover.panel_id = 7;
            hover.u = 0.5;
            hover.v = 0.5;
            check(!panel.handle_ui_event(hover, 22.0),
                  "help: ui hover ignored");
            UiEvent binding_click;
            binding_click.kind = UiEventKind::kClick;
            binding_click.panel_id = 7;
            binding_click.u = 0.5;
            binding_click.v = 0.9167;
            panel.set_visible(true);
            check(panel.handle_ui_event(binding_click, 23.0),
                  "help: ui binding click runs");
            check(panel.events().empty(),
                  "help: ui binding click no events");
            check(panel.visible(),
                  "help: ui binding click leaves panel open");
        }

        // An invalid panel (bad geometry) refuses every
        // click and reports itself.
        {
            UiPanel bad;
            HelpPanel panel(nullptr, bad);
            check(!panel.is_valid(), "help: bad panel invalid");
            check(panel.row_count() == 0,
                  "help: invalid panel row count 0");
            check(panel.row_kind(0) == HelpPanelRowKind::kInvalid,
                  "help: invalid panel row kind");
            check(panel.row_at(0.5) == -1,
                  "help: invalid panel row_at -1");
            check(panel.row_label(0).empty(),
                  "help: invalid panel label empty");
            check(!panel.handle_click(0.5, 0.9167, 10.0),
                  "help: invalid panel click refused");
            check(panel.last_error() == "invalid help panel",
                  "help: invalid panel error");
            check(panel.summary_line() == "help panel: invalid",
                  "help: invalid panel summary line");
        }
    }

    // --- M10.5 chat log search / filter ----------------------------------
    {
        auto make_message = [](const char* id, const char* name,
                               const char* text, bool self = false) {
            ChatMessage m;
            m.agent_id = id;
            m.display_name = name;
            m.text = text;
            m.from_self = self;
            return m;
        };

        // Config validation.
        ChatFilterConfig bad_cfg;
        bad_cfg.max_query_chars = 0;
        check(!valid_chat_filter_config(bad_cfg),
              "filter: max query 0 refused");
        bad_cfg = ChatFilterConfig();
        bad_cfg.max_query_chars = 513;
        check(!valid_chat_filter_config(bad_cfg),
              "filter: max query 513 refused");
        check(valid_chat_filter_config(ChatFilterConfig()),
              "filter: default config valid");

        // An invalid filter (null log, bad config) refuses
        // every call and reports itself.
        {
            ChatLogFilter null_filter(nullptr);
            check(!null_filter.is_valid(),
                  "filter: null log invalid");
            check(!null_filter.set_query("bob"),
                  "filter: null log set refused");
            check(null_filter.query().empty(),
                  "filter: null log query empty");
            check(!null_filter.is_filtering(),
                  "filter: null log not filtering");
            check(null_filter.filtered().empty(),
                  "filter: null log filtered empty");
            check(null_filter.match_count() == 0,
                  "filter: null log match count 0");
            check(null_filter.total_count() == 0,
                  "filter: null log total count 0");
            check(null_filter.summary_line() == "chat filter: invalid",
                  "filter: null log summary invalid");
            check(!null_filter.clear(),
                  "filter: null log clear refused");

            ChatLog log;
            ChatFilterConfig bad;
            bad.max_query_chars = 0;
            ChatLogFilter bad_filter(&log, bad);
            check(!bad_filter.is_valid(),
                  "filter: bad config invalid");
            check(!bad_filter.set_query("bob"),
                  "filter: bad config set refused");
            check(bad_filter.summary_line() == "chat filter: invalid",
                  "filter: bad config summary invalid");
        }

        // An empty log: no filter, no matches, honest counts.
        {
            ChatLog log;
            ChatLogFilter filter(&log);
            check(filter.is_valid(), "filter: empty log valid");
            check(!filter.is_filtering(),
                  "filter: empty log not filtering");
            check(filter.query().empty(),
                  "filter: empty log query empty");
            check(filter.filtered().empty(),
                  "filter: empty log filtered empty");
            check(filter.match_count() == 0,
                  "filter: empty log match count 0");
            check(filter.total_count() == 0,
                  "filter: empty log total count 0");
            check(filter.summary_line() ==
                      "chat filter: no filter (0 messages)",
                  "filter: empty log summary");
            check(filter.set_query("bob"),
                  "filter: query on empty log runs");
            check(filter.is_filtering(),
                  "filter: query on empty log filtering");
            check(filter.filtered().empty(),
                  "filter: query on empty log no matches");
            check(filter.match_count() == 0,
                  "filter: query on empty log match count 0");
            check(filter.summary_line() ==
                      "chat filter: 0 of 0 matching 'bob'",
                  "filter: query on empty log summary");
            check(filter.clear(), "filter: clear runs");
            check(!filter.is_filtering(),
                  "filter: clear stops filtering");
        }

        // No filter: filtered() is the whole log, newest first.
        {
            ChatLog log;
            check(log.post(make_message("a", "Alice",
                                        "hello world"), 10.0),
                  "filter: post Alice runs");
            check(log.post(make_message("b", "Bob",
                                        "follow me"), 11.0),
                  "filter: post Bob runs");
            check(log.post(make_message("c", "Carol",
                                        "hello again"), 12.0),
                  "filter: post Carol runs");
            ChatLogFilter filter(&log);
            check(filter.total_count() == 3,
                  "filter: total count 3");
            check(filter.match_count() == 3,
                  "filter: unfiltered match count 3");
            std::vector<ChatMessage> all = filter.filtered();
            check(all.size() == 3, "filter: unfiltered size 3");
            check(all[0].display_name == "Carol",
                  "filter: newest first Carol");
            check(all[1].display_name == "Bob",
                  "filter: newest first Bob second");
            check(all[2].display_name == "Alice",
                  "filter: newest first Alice last");
            check(filter.summary_line() ==
                      "chat filter: no filter (3 messages)",
                  "filter: unfiltered summary");
        }

        // Matching: name-only, text-only, case-insensitive,
        // spanning the "Name: text" join, and no match.
        {
            ChatLog log;
            check(log.post(make_message("a", "Alice",
                                        "hello world"), 10.0),
                  "filter: match post Alice runs");
            check(log.post(make_message("b", "Bob",
                                        "follow me"), 11.0),
                  "filter: match post Bob runs");
            check(log.post(make_message("c", "Carol",
                                        "HELLO again"), 12.0),
                  "filter: match post Carol runs");
            ChatLogFilter filter(&log);

            // Name-only, case-insensitive.
            check(filter.set_query("BOB"),
                  "filter: set BOB runs");
            check(filter.match_count() == 1,
                  "filter: BOB matches 1");
            check(filter.filtered()[0].display_name == "Bob",
                  "filter: BOB match is Bob");
            check(filter.summary_line() ==
                      "chat filter: 1 of 3 matching 'BOB'",
                  "filter: BOB summary");

            // Text-only, case-insensitive: "hello" hits
            // Alice's lower-case text and Carol's upper-case.
            check(filter.set_query("hello"),
                  "filter: set hello runs");
            check(filter.match_count() == 2,
                  "filter: hello matches 2");
            check(filter.filtered()[0].display_name == "Carol",
                  "filter: hello newest first Carol");
            check(filter.filtered()[1].display_name == "Alice",
                  "filter: hello second Alice");
            check(filter.summary_line() ==
                      "chat filter: 2 of 3 matching 'hello'",
                  "filter: hello summary");

            // Spanning the join: "carol hello" is in the
            // folded "Carol HELLO again", in neither the name
            // nor the text alone.
            check(filter.set_query("carol hello"),
                  "filter: set spanning query runs");
            check(filter.match_count() == 1,
                  "filter: spanning query matches 1");
            check(filter.filtered()[0].display_name == "Carol",
                  "filter: spanning match is Carol");

            // No match at all.
            check(filter.set_query("zzz"),
                  "filter: set zzz runs");
            check(filter.match_count() == 0,
                  "filter: zzz matches 0");
            check(filter.filtered().empty(),
                  "filter: zzz filtered empty");
            check(filter.summary_line() ==
                      "chat filter: 0 of 3 matching 'zzz'",
                  "filter: zzz summary");

            // An empty query clears the filter.
            check(filter.set_query(""),
                  "filter: empty query runs");
            check(!filter.is_filtering(),
                  "filter: empty query stops filtering");
            check(filter.match_count() == 3,
                  "filter: cleared match count 3");
            check(filter.total_count() == 3,
                  "filter: total stays 3 after clear");
        }

        // A local echo matches on its stored display name,
        // not on the "You:" label the panel paints for it.
        {
            ChatLog log;
            check(log.post(make_message("me", "Joe",
                                        "on my way", true), 10.0),
                  "filter: post self runs");
            check(log.post(make_message("a", "Alice", "hello"), 11.0),
                  "filter: self post Alice runs");
            ChatLogFilter filter(&log);
            check(filter.set_query("you"),
                  "filter: set you runs");
            check(filter.match_count() == 0,
                  "filter: you matches no stored name");
            check(filter.set_query("joe"),
                  "filter: set joe runs");
            check(filter.match_count() == 1,
                  "filter: joe matches the echo");
            check(filter.filtered()[0].from_self,
                  "filter: joe match is the echo");
        }

        // An over-long query is refused and the previous
        // query survives it.
        {
            ChatLog log;
            check(log.post(make_message("a", "Alice", "hello"), 10.0),
                  "filter: long post runs");
            ChatLogFilter filter(&log);
            check(filter.set_query("alice"),
                  "filter: set alice runs");
            const std::string too_long(129, 'x');
            check(!filter.set_query(too_long),
                  "filter: 129-char query refused");
            check(filter.last_error() == "query too long",
                  "filter: long query error");
            check(filter.query() == "alice",
                  "filter: refused query keeps alice");
            check(filter.match_count() == 1,
                  "filter: refused query still matches 1");
            const std::string at_limit(128, 'x');
            check(filter.set_query(at_limit),
                  "filter: 128-char query runs");
            check(filter.match_count() == 0,
                  "filter: 128-char query no match");
        }

        // Live, not snapshotted: a message posted after the
        // query was set shows up; one that prunes away drops
        // out — without re-running the search.
        {
            ChatConfig cfg;
            cfg.retention_s = 30.0;
            ChatLog log(cfg);
            check(log.post(make_message("a", "Alice",
                                        "hello"), 10.0),
                  "filter: live post Alice runs");
            ChatLogFilter filter(&log);
            check(filter.set_query("hello"),
                  "filter: live set hello runs");
            check(filter.match_count() == 1,
                  "filter: live one match");
            check(log.post(make_message("b", "Bob",
                                        "hello there"), 11.0),
                  "filter: live post Bob runs");
            check(filter.match_count() == 2,
                  "filter: live post adds a match");
            check(filter.filtered()[0].display_name == "Bob",
                  "filter: live newest first Bob");
            check(log.post(make_message("c", "Carol",
                                        "goodbye"), 12.0),
                  "filter: live post Carol runs");
            check(filter.match_count() == 2,
                  "filter: live non-match adds nothing");
            check(log.prune(41.0) == 1,
                  "filter: live prune drops 1");
            check(filter.match_count() == 1,
                  "filter: live prune drops one match");
            check(filter.filtered()[0].display_name == "Bob",
                  "filter: live prune leaves Bob");
            check(filter.total_count() == 2,
                  "filter: live total 2 after prune");
        }

        // The unread badge is untouched by filtering: the
        // filter never marks read, and a message arriving
        // under a filter still increments the unread count.
        {
            ChatLog log;
            check(log.post(make_message("a", "Alice", "hello"), 10.0),
                  "filter: unread post Alice runs");
            check(log.post(make_message("b", "Bob", "hi"), 11.0),
                  "filter: unread post Bob runs");
            ChatLogFilter filter(&log);
            check(log.unread_count() == 2,
                  "filter: unread 2 before filter");
            check(filter.set_query("alice"),
                  "filter: unread set alice runs");
            check(log.unread_count() == 2,
                  "filter: filtering does not clear unread");
            check(filter.match_count() == 1,
                  "filter: unread filter still matches 1");
            check(log.post(make_message("c", "Carol",
                                        "alice in wonderland"), 12.0),
                  "filter: unread post Carol runs");
            check(log.unread_count() == 3,
                  "filter: post under filter still unread");
            check(filter.match_count() == 2,
                  "filter: post under filter matches too");
            log.mark_read();
            check(log.unread_count() == 0,
                  "filter: mark_read clears unread");
            check(filter.match_count() == 2,
                  "filter: mark_read leaves matches alone");
            check(filter.set_query(""),
                  "filter: unread clear runs");
            check(log.unread_count() == 0,
                  "filter: clearing leaves unread alone");
        }

        // The singular summary line.
        {
            ChatLog log;
            check(log.post(make_message("a", "Alice", "hello"), 10.0),
                  "filter: singular post runs");
            ChatLogFilter filter(&log);
            check(filter.summary_line() ==
                      "chat filter: no filter (1 message)",
                  "filter: singular summary");
            check(filter.set_query("alice"),
                  "filter: singular set runs");
            check(filter.summary_line() ==
                      "chat filter: 1 of 1 matching 'alice'",
                  "filter: singular filtered summary");
        }
    }

    // --- M10.6 session summary -------------------------------------------
    {
        auto make_message = [](const char* id, const char* name,
                               const char* text, bool self = false) {
            ChatMessage m;
            m.agent_id = id;
            m.display_name = name;
            m.text = text;
            m.from_self = self;
            return m;
        };

        // An invalid summary (null clock) refuses every call
        // and reports itself.
        {
            SessionSummary null_summary(nullptr);
            check(!null_summary.is_valid(),
                  "summary: null clock invalid");
            check(!null_summary.note_message(true),
                  "summary: null clock note sent refused");
            check(!null_summary.note_message(false),
                  "summary: null clock note received refused");
            check(!null_summary.note_gesture(GestureKind::kWave),
                  "summary: null clock note gesture refused");
            check(!null_summary.note_teleport(),
                  "summary: null clock note teleport refused");
            check(null_summary.messages_sent() == 0,
                  "summary: null clock sent 0");
            check(null_summary.messages_received() == 0,
                  "summary: null clock received 0");
            check(null_summary.gestures_played() == 0,
                  "summary: null clock gestures 0");
            check(null_summary.teleports() == 0,
                  "summary: null clock teleports 0");
            check(!null_summary.reset(),
                  "summary: null clock reset refused");
            check(null_summary.block(10.0) ==
                      "session summary: invalid",
                  "summary: null clock block invalid");
            check(null_summary.time_line(10.0).empty(),
                  "summary: null clock time line empty");
            check(null_summary.messages_line().empty(),
                  "summary: null clock messages line empty");
            check(null_summary.gestures_line().empty(),
                  "summary: null clock gestures line empty");
            check(null_summary.teleports_line().empty(),
                  "summary: null clock teleports line empty");
            check(!null_summary.last_error().empty(),
                  "summary: null clock sets last_error");
        }

        // Zero state: a fresh summary over a fresh clock reads
        // all zeros, in the exact five-line shape.
        {
            SessionClock clock;
            SessionSummary summary(&clock);
            check(summary.is_valid(), "summary: live clock valid");
            check(summary.block(0.0) ==
                      "Session summary\n"
                      "In-world: 0:00:00 (total 0:00:00)\n"
                      "Messages: 0 sent, 0 received\n"
                      "Gestures played: 0\n"
                      "Teleports: 0",
                  "summary: zero block exact");
            check(summary.time_line(0.0) ==
                      "In-world: 0:00:00 (total 0:00:00)",
                  "summary: zero time line");
            check(summary.messages_line() ==
                      "Messages: 0 sent, 0 received",
                  "summary: zero messages line");
            check(summary.gestures_line() == "Gestures played: 0",
                  "summary: zero gestures line");
            check(summary.teleports_line() == "Teleports: 0",
                  "summary: zero teleports line");
        }

        // Time from a finished session: the elapsed plus the
        // persisted total, both formatted H:MM:SS.
        {
            SessionClock clock;
            check(clock.set_total_play_s(3600.0),
                  "summary: time set total runs");
            check(clock.start(10.0), "summary: time start runs");
            check(clock.stop(3725.0), "summary: time stop runs");
            check(clock.last_session_s() == 3715.0,
                  "summary: time last session 3715 s");
            SessionSummary summary(&clock);
            check(summary.time_line(3725.0) ==
                      "In-world: 1:01:55 (total 2:01:55)",
                  "summary: time finished session line");
        }

        // Live time while a session is running: the elapsed
        // grows with now_s, the total adds on top of it.
        {
            SessionClock clock;
            check(clock.set_total_play_s(3600.0),
                  "summary: live set total runs");
            check(clock.start(10.0), "summary: live start runs");
            SessionSummary summary(&clock);
            check(summary.time_line(100.0) ==
                      "In-world: 0:01:30 (total 1:01:30)",
                  "summary: live running time line");
        }

        // Messages: sent vs received by from_self.
        {
            SessionClock clock;
            SessionSummary summary(&clock);
            check(summary.note_message(true),
                  "summary: note sent runs");
            check(summary.note_message(true),
                  "summary: note sent again runs");
            check(summary.note_message(false),
                  "summary: note received runs");
            check(summary.note_message(false),
                  "summary: note received again runs");
            check(summary.note_message(false),
                  "summary: note received third runs");
            check(summary.messages_sent() == 2,
                  "summary: sent count 2");
            check(summary.messages_received() == 3,
                  "summary: received count 3");
            check(summary.messages_line() ==
                      "Messages: 2 sent, 3 received",
                  "summary: messages line exact");
        }

        // Gestures: every kind counts once; kInvalid is
        // refused and counts nothing.
        {
            SessionClock clock;
            SessionSummary summary(&clock);
            for (GestureKind kind : all_gestures()) {
                check(summary.note_gesture(kind),
                      "summary: note gesture runs");
            }
            check(summary.gestures_played() == 8,
                  "summary: all eight gestures counted");
            check(!summary.note_gesture(GestureKind::kInvalid),
                  "summary: invalid gesture refused");
            check(summary.gestures_played() == 8,
                  "summary: refused gesture counts nothing");
            check(summary.gestures_line() == "Gestures played: 8",
                  "summary: gestures line exact");
        }

        // Teleports: one count per genuine new teleport.
        {
            SessionClock clock;
            SessionSummary summary(&clock);
            check(summary.note_teleport(),
                  "summary: note teleport runs");
            check(summary.note_teleport(),
                  "summary: note teleport again runs");
            check(summary.note_teleport(),
                  "summary: note teleport third runs");
            check(summary.note_teleport(),
                  "summary: note teleport fourth runs");
            check(summary.teleports() == 4,
                  "summary: teleports count 4");
            check(summary.teleports_line() == "Teleports: 4",
                  "summary: teleports line exact");
        }

        // The full block, all four parts together.
        {
            SessionClock clock;
            check(clock.set_total_play_s(3600.0),
                  "summary: full set total runs");
            check(clock.start(10.0), "summary: full start runs");
            check(clock.stop(3725.0), "summary: full stop runs");
            SessionSummary summary(&clock);
            check(summary.note_message(true),
                  "summary: full note sent runs");
            check(summary.note_message(true),
                  "summary: full note sent again runs");
            check(summary.note_message(false),
                  "summary: full note received runs");
            check(summary.note_message(false),
                  "summary: full note received again runs");
            check(summary.note_message(false),
                  "summary: full note received third runs");
            check(summary.note_gesture(GestureKind::kWave),
                  "summary: full note wave runs");
            check(summary.note_gesture(GestureKind::kNod),
                  "summary: full note nod runs");
            check(summary.note_teleport(),
                  "summary: full note teleport runs");
            check(summary.block(3725.0) ==
                      "Session summary\n"
                      "In-world: 1:01:55 (total 2:01:55)\n"
                      "Messages: 2 sent, 3 received\n"
                      "Gestures played: 2\n"
                      "Teleports: 1",
                  "summary: full block exact");
        }

        // reset(): the counters zero; the clock is untouched,
        // so the time line still reads the live session.
        {
            SessionClock clock;
            check(clock.set_total_play_s(3600.0),
                  "summary: reset set total runs");
            check(clock.start(10.0), "summary: reset start runs");
            SessionSummary summary(&clock);
            check(summary.note_message(true),
                  "summary: reset note sent runs");
            check(summary.note_gesture(GestureKind::kWave),
                  "summary: reset note wave runs");
            check(summary.note_teleport(),
                  "summary: reset note teleport runs");
            check(summary.reset(), "summary: reset runs");
            check(summary.messages_sent() == 0,
                  "summary: reset sent 0");
            check(summary.messages_received() == 0,
                  "summary: reset received 0");
            check(summary.gestures_played() == 0,
                  "summary: reset gestures 0");
            check(summary.teleports() == 0,
                  "summary: reset teleports 0");
            check(summary.messages_line() ==
                      "Messages: 0 sent, 0 received",
                  "summary: reset messages line zero");
            check(summary.time_line(100.0) ==
                      "In-world: 0:01:30 (total 1:01:30)",
                  "summary: reset leaves clock alone");
        }

        // A bad clock on block() / time_line(): refused, the
        // counters survive it.
        {
            SessionClock clock;
            SessionSummary summary(&clock);
            check(summary.note_message(true),
                  "summary: bad clock note sent runs");
            check(summary.note_message(false),
                  "summary: bad clock note received runs");
            const double nan = std::numeric_limits<double>::quiet_NaN();
            check(summary.block(nan).empty(),
                  "summary: NaN block refused");
            check(!summary.last_error().empty(),
                  "summary: NaN block sets last_error");
            check(summary.block(-1.0).empty(),
                  "summary: negative block refused");
            check(summary.time_line(nan).empty(),
                  "summary: NaN time line refused");
            check(summary.time_line(-1.0).empty(),
                  "summary: negative time line refused");
            check(summary.messages_sent() == 1,
                  "summary: refused block keeps sent");
            check(summary.messages_received() == 1,
                  "summary: refused block keeps received");
        }

        // The app forwarding, end to end: every ChatLog post,
        // every GesturePlayer start, and every genuine new
        // teleport is forwarded to the summary — and history
        // navigation is not a teleport.
        {
            SessionClock clock;
            check(clock.start(10.0), "summary: e2e start runs");
            SessionSummary summary(&clock);
            ChatLog log;
            check(log.post(make_message("a", "Alice", "hello"),
                           10.0),
                  "summary: e2e post Alice runs");
            check(summary.note_message(false),
                  "summary: e2e forward Alice runs");
            check(log.post(make_message("b", "Bob", "hi"), 11.0),
                  "summary: e2e post Bob runs");
            check(summary.note_message(false),
                  "summary: e2e forward Bob runs");
            check(log.post(make_message("me", "Me", "hey", true),
                           12.0),
                  "summary: e2e post self runs");
            check(summary.note_message(true),
                  "summary: e2e forward self runs");
            check(log.post(make_message("c", "Carol", "yo"), 13.0),
                  "summary: e2e post Carol runs");
            check(summary.note_message(false),
                  "summary: e2e forward Carol runs");
            check(log.post(make_message("me", "Me", "bye", true),
                           14.0),
                  "summary: e2e post self again runs");
            check(summary.note_message(true),
                  "summary: e2e forward self again runs");
            GesturePlayer player;
            check(player.start(GestureKind::kWave, 10.0),
                  "summary: e2e wave runs");
            check(summary.note_gesture(GestureKind::kWave),
                  "summary: e2e forward wave runs");
            check(player.start(GestureKind::kNod, 12.0),
                  "summary: e2e nod runs");
            check(summary.note_gesture(GestureKind::kNod),
                  "summary: e2e forward nod runs");
            AvatarRig rig;
            TeleportHistory history(&rig);
            auto teleport = [&history](AvatarRig* r,
                                       const double feet[3],
                                       double yaw) {
                const double from[3] = {r->feet()[0], r->feet()[1],
                                        r->feet()[2]};
                return history.record(from, r->yaw_degrees()) &&
                       r->reset(feet, yaw);
            };
            const double kFar[3] = {10.0, 0.0, 0.0};
            check(teleport(&rig, kFar, 90.0),
                  "summary: e2e teleport 1 runs");
            check(summary.note_teleport(),
                  "summary: e2e forward teleport 1 runs");
            const double kFarther[3] = {20.0, 5.0, 0.0};
            check(teleport(&rig, kFarther, 180.0),
                  "summary: e2e teleport 2 runs");
            check(summary.note_teleport(),
                  "summary: e2e forward teleport 2 runs");
            check(history.back(), "summary: e2e back runs");
            check(summary.teleports() == 2,
                  "summary: back is not a teleport");
            check(clock.stop(70.0), "summary: e2e stop runs");
            check(summary.block(70.0) ==
                      "Session summary\n"
                      "In-world: 0:01:00 (total 0:01:00)\n"
                      "Messages: 2 sent, 3 received\n"
                      "Gestures played: 2\n"
                      "Teleports: 2",
                  "summary: e2e block exact");
        }

        // The count survives the log dropping the message:
        // a message pruned out of the M4 history is still a
        // message the session received.
        {
            ChatConfig cfg;
            cfg.retention_s = 30.0;
            ChatLog log(cfg);
            SessionClock clock;
            SessionSummary summary(&clock);
            check(log.post(make_message("a", "Alice", "hello"),
                           10.0),
                  "summary: prune post runs");
            check(summary.note_message(false),
                  "summary: prune forward runs");
            check(log.prune(41.0) == 1,
                  "summary: prune drops the message");
            check(log.count() == 0,
                  "summary: prune log empty");
            check(summary.messages_received() == 1,
                  "summary: prune count survives");
            check(summary.messages_line() ==
                      "Messages: 0 sent, 1 received",
                  "summary: prune line exact");
        }
    }

    // --- M10.7 name-tag display options -------------------------------
    {
        auto make_presence = [](const char* id, const char* name,
                                double x, double y, double z,
                                double voice = 0.0) {
            AvatarPresence p;
            p.agent_id = id;
            p.display_name = name;
            p.position[0] = x;
            p.position[1] = y;
            p.position[2] = z;
            p.voice_level = voice;
            return p;
        };
        // Head at the origin, 1.6 m up, facing +X (identity
        // orientation): avatars ahead on +X are in view.
        const double kHead[3] = {0.0, 0.0, 1.6};
        const double kForward[4] = {0.0, 0.0, 0.0, 1.0};

        // Defaults: tags shown, 32 m cutoff, highlight on.
        {
            NameTagOptions options;
            check(options.values().show_tags,
                  "nametag: default show tags");
            check(options.values().max_distance_m == 32.0,
                  "nametag: default distance 32 m");
            check(options.values().speaking_highlight,
                  "nametag: default highlight on");
            check(options.is_default(), "nametag: default is default");
            check(std::string(NameTagOptions::event_name(
                      NameTagEventKind::kSettingChanged)) ==
                      "setting_changed",
                  "nametag: setting_changed name");
            check(std::string(NameTagOptions::event_name(
                      NameTagEventKind::kReset)) == "reset",
                  "nametag: reset name");
            check(valid_nametag_values(default_nametag_values()),
                  "nametag: default values valid");
        }

        // Value validation: the cutoff is (0, 1000], finite.
        {
            NameTagOptionsValues v;
            v.max_distance_m = 0.0;
            check(!valid_nametag_values(v), "nametag: 0 m invalid");
            v.max_distance_m = -1.0;
            check(!valid_nametag_values(v), "nametag: -1 m invalid");
            v.max_distance_m = 1001.0;
            check(!valid_nametag_values(v), "nametag: 1001 m invalid");
            v.max_distance_m =
                std::numeric_limits<double>::quiet_NaN();
            check(!valid_nametag_values(v), "nametag: NaN invalid");
            v.max_distance_m =
                std::numeric_limits<double>::infinity();
            check(!valid_nametag_values(v), "nametag: inf invalid");
            v.max_distance_m = 0.5;
            check(valid_nametag_values(v), "nametag: 0.5 m valid");
            v.max_distance_m = 1000.0;
            check(valid_nametag_values(v), "nametag: 1000 m valid");
        }

        // Setters: one event each, refusals leave the options
        // alone, reset restores the defaults.
        {
            NameTagOptions options;
            check(options.set_show_tags(false),
                  "nametag: hide tags runs");
            check(!options.values().show_tags,
                  "nametag: tags hidden");
            check(!options.is_default(),
                  "nametag: hidden is not default");
            check(options.events().size() == 1 &&
                      options.events()[0].kind ==
                          NameTagEventKind::kSettingChanged &&
                      options.events()[0].setting == "show_tags" &&
                      options.events()[0].value == 0.0,
                  "nametag: hide event exact");
            check(options.set_show_tags(true),
                  "nametag: show tags runs");
            check(options.values().show_tags,
                  "nametag: tags shown again");
            check(options.set_max_distance_m(16.0),
                  "nametag: distance 16 runs");
            check(options.values().max_distance_m == 16.0,
                  "nametag: distance 16 set");
            check(options.events().size() == 1 &&
                      options.events()[0].setting == "max_distance_m" &&
                      options.events()[0].value == 16.0,
                  "nametag: distance event exact");
            const double bad[] = {
                0.0, -5.0, 1001.0,
                std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::infinity()};
            for (double d : bad) {
                check(!options.set_max_distance_m(d),
                      "nametag: bad distance refused");
                check(options.values().max_distance_m == 16.0,
                      "nametag: refused distance keeps 16");
                check(!options.last_error().empty(),
                      "nametag: refused distance sets last_error");
            }
            check(options.set_speaking_highlight(false),
                  "nametag: highlight off runs");
            check(!options.values().speaking_highlight,
                  "nametag: highlight off");
            check(options.events().size() == 1 &&
                      options.events()[0].setting ==
                          "speaking_highlight" &&
                      options.events()[0].value == 0.0,
                  "nametag: highlight event exact");
            options.reset();
            check(options.is_default(),
                  "nametag: reset is default");
            check(options.events().size() == 1 &&
                      options.events()[0].kind ==
                          NameTagEventKind::kReset,
                  "nametag: reset event exact");
        }

        // The roster's distance override: nametag_visible_at
        // takes the cutoff as an argument, and the plain
        // nametag_visible still reads the config's 32 m.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("far", "Far", 40.0, 0.0, 0.0),
                      10.0),
                  "nametag: far avatar arrives");
            bool visible = true;
            check(roster.nametag_visible("far", kHead, kForward,
                                         &visible) &&
                      !visible,
                  "nametag: 40 m hidden at config 32 m");
            check(roster.nametag_visible_at("far", kHead, kForward,
                                            64.0, &visible) &&
                      visible,
                  "nametag: 40 m visible at 64 m override");
            check(roster.nametag_visible_at("far", kHead, kForward,
                                            32.0, &visible) &&
                      !visible,
                  "nametag: 40 m hidden at 32 m override");
            check(!roster.nametag_visible_at("far", kHead, kForward,
                                             0.0, &visible),
                  "nametag: 0 m override refused");
            check(!roster.nametag_visible_at("far", kHead, kForward,
                                             1001.0, &visible),
                  "nametag: 1001 m override refused");
            check(!roster.nametag_visible_at(
                      "far", kHead, kForward,
                      std::numeric_limits<double>::quiet_NaN(),
                      &visible),
                  "nametag: NaN override refused");
            check(!roster.nametag_visible_at("ghost", kHead, kForward,
                                             64.0, &visible),
                  "nametag: unknown id override refused");
            check(!roster.nametag_visible_at("far", kHead, kForward,
                                             64.0, nullptr),
                  "nametag: null out override refused");
        }

        // tag_state_for: quiet avatar in view — visible, not
        // highlighted.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("a", "Alice", 5.0, 0.0, 0.0),
                      10.0),
                  "nametag: Alice arrives");
            NameTagOptions options;
            NameTagState state;
            check(options.tag_state_for(roster, "a", kHead, kForward,
                                        &state),
                  "nametag: quiet state runs");
            check(state.visible, "nametag: quiet avatar visible");
            check(!state.highlighted,
                  "nametag: quiet avatar not highlighted");
        }

        // tag_state_for: speaking avatar — visible AND
        // highlighted while the highlight is on.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("a", "Alice", 5.0, 0.0, 0.0, 0.5),
                      10.0),
                  "nametag: speaking Alice arrives");
            AvatarPresence got;
            check(roster.get("a", &got) && got.speaking,
                  "nametag: Alice speaking per roster");
            NameTagOptions options;
            NameTagState state;
            check(options.tag_state_for(roster, "a", kHead, kForward,
                                        &state),
                  "nametag: speaking state runs");
            check(state.visible, "nametag: speaking visible");
            check(state.highlighted,
                  "nametag: speaking highlighted");
            check(options.set_speaking_highlight(false),
                  "nametag: highlight off runs");
            check(options.tag_state_for(roster, "a", kHead, kForward,
                                        &state),
                  "nametag: highlight-off state runs");
            check(state.visible,
                  "nametag: highlight off still visible");
            check(!state.highlighted,
                  "nametag: highlight off not highlighted");
        }

        // tag_state_for: hidden tags hide everything, even a
        // speaking avatar in range — and it is not an error.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("a", "Alice", 5.0, 0.0, 0.0, 0.5),
                      10.0),
                  "nametag: hidden Alice arrives");
            NameTagOptions options;
            check(options.set_show_tags(false),
                  "nametag: hidden hide runs");
            NameTagState state{true, true};
            check(options.tag_state_for(roster, "a", kHead, kForward,
                                        &state),
                  "nametag: hidden state runs");
            check(!state.visible, "nametag: hidden not visible");
            check(!state.highlighted,
                  "nametag: hidden not highlighted");
        }

        // tag_state_for: the options' cutoff replaces the
        // roster config's — 40 m is past the default 32 but
        // inside a 64 m preference, and a 16 m preference
        // hides a 20 m avatar the roster would show.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("far", "Far", 40.0, 0.0, 0.0),
                      10.0),
                  "nametag: cutoff far arrives");
            check(roster.update_presence(
                      make_presence("mid", "Mid", 20.0, 0.0, 0.0),
                      10.0),
                  "nametag: cutoff mid arrives");
            NameTagOptions options;
            NameTagState state;
            check(options.tag_state_for(roster, "far", kHead, kForward,
                                        &state) &&
                      !state.visible,
                  "nametag: 40 m hidden at default 32");
            check(options.set_max_distance_m(64.0),
                  "nametag: cutoff 64 runs");
            check(options.tag_state_for(roster, "far", kHead, kForward,
                                        &state) &&
                      state.visible,
                  "nametag: 40 m visible at 64");
            check(options.tag_state_for(roster, "mid", kHead, kForward,
                                        &state) &&
                      state.visible,
                  "nametag: 20 m visible at 64");
            check(options.set_max_distance_m(16.0),
                  "nametag: cutoff 16 runs");
            check(options.tag_state_for(roster, "mid", kHead, kForward,
                                        &state) &&
                      !state.visible,
                  "nametag: 20 m hidden at 16");
        }

        // tag_state_for: behind the head is not visible, and a
        // muted avatar is never highlighted.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("b", "Bob", -5.0, 0.0, 0.0, 0.5),
                      10.0),
                  "nametag: behind Bob arrives");
            check(roster.update_presence(
                      make_presence("c", "Carol", 5.0, 0.0, 0.0, 0.5),
                      10.0),
                  "nametag: Carol arrives");
            NameTagOptions options;
            NameTagState state;
            check(options.tag_state_for(roster, "b", kHead, kForward,
                                        &state) &&
                      !state.visible,
                  "nametag: behind head not visible");
            check(roster.mute("c"), "nametag: mute Carol runs");
            check(options.tag_state_for(roster, "c", kHead, kForward,
                                        &state) &&
                      state.visible,
                  "nametag: muted still visible");
            check(!state.highlighted,
                  "nametag: muted never highlighted");
        }

        // tag_state_for refusals: unknown id, null out, bad
        // head args — *out untouched, last_error set.
        {
            SocialRoster roster;
            check(roster.update_presence(
                      make_presence("a", "Alice", 5.0, 0.0, 0.0),
                      10.0),
                  "nametag: refusal Alice arrives");
            NameTagOptions options;
            NameTagState state{true, true};
            check(!options.tag_state_for(roster, "ghost", kHead,
                                         kForward, &state),
                  "nametag: unknown id refused");
            check(state.visible && state.highlighted,
                  "nametag: refused state untouched");
            check(!options.last_error().empty(),
                  "nametag: unknown id sets last_error");
            check(!options.tag_state_for(roster, "a", kHead, kForward,
                                         nullptr),
                  "nametag: null out refused");
            const double nan_head[3] = {
                std::numeric_limits<double>::quiet_NaN(), 0.0, 1.6};
            check(!options.tag_state_for(roster, "a", nan_head,
                                         kForward, &state),
                  "nametag: NaN head refused");
            check(state.visible && state.highlighted,
                  "nametag: NaN head leaves state alone");
            const double nan_quat[4] = {
                0.0, 0.0, 0.0,
                std::numeric_limits<double>::quiet_NaN()};
            check(!options.tag_state_for(roster, "a", kHead, nan_quat,
                                         &state),
                  "nametag: NaN orientation refused");
        }

        // The panel: geometry, row map, labels, event names.
        {
            NameTagOptions options;
            NameTagPanel panel(&options);
            check(panel.is_valid(), "nametag panel: default valid");
            check(panel.panel().width_m == 0.9 &&
                      panel.panel().height_m == 0.4,
                  "nametag panel: 0.9 x 0.4 m");
            check(NameTagPanel::row_at(1.0) == 0,
                  "nametag panel: row_at top 0");
            check(NameTagPanel::row_at(0.9) == 0,
                  "nametag panel: row_at 0.9 is 0");
            check(NameTagPanel::row_at(0.75) == 1,
                  "nametag panel: boundary 0.75 is row 1");
            check(NameTagPanel::row_at(0.5) == 2,
                  "nametag panel: boundary 0.5 is row 2");
            check(NameTagPanel::row_at(0.25) == 3,
                  "nametag panel: boundary 0.25 is row 3");
            check(NameTagPanel::row_at(0.0) == 3,
                  "nametag panel: row_at bottom 3");
            check(NameTagPanel::row_at(-0.1) == -1,
                  "nametag panel: row_at below refused");
            check(NameTagPanel::row_at(1.1) == -1,
                  "nametag panel: row_at above refused");
            check(NameTagPanel::row_at(
                      std::numeric_limits<double>::quiet_NaN()) == -1,
                  "nametag panel: row_at NaN refused");
            check(panel.row_label(0) == "Name tags: shown",
                  "nametag panel: show label");
            check(panel.row_label(1) == "Tag distance: 32 m",
                  "nametag panel: distance label");
            check(panel.row_label(2) == "Speaking highlight: on",
                  "nametag panel: highlight label");
            check(panel.row_label(3) == "Reset to defaults",
                  "nametag panel: reset label");
            check(panel.row_label(-1).empty(),
                  "nametag panel: label -1 empty");
            check(panel.row_label(4).empty(),
                  "nametag panel: label 4 empty");
            check(std::string(NameTagPanel::row_name(
                      NameTagPanelRow::kShowTags)) == "show_tags",
                  "nametag panel: show row name");
            check(std::string(NameTagPanel::row_name(
                      NameTagPanelRow::kDistance)) == "distance",
                  "nametag panel: distance row name");
            check(std::string(NameTagPanel::event_name(
                      NameTagPanelEventKind::kSettingChanged)) ==
                      "setting_changed",
                  "nametag panel: setting_changed name");
            check(std::string(NameTagPanel::event_name(
                      NameTagPanelEventKind::kReset)) == "reset",
                  "nametag panel: reset name");
            NameTagPanel null_panel(nullptr);
            check(!null_panel.is_valid(),
                  "nametag panel: null options invalid");
            UiPanel bad = default_nametag_panel();
            bad.width_m = 0.0;
            NameTagPanel bad_panel(&options, bad);
            check(!bad_panel.is_valid(),
                  "nametag panel: bad geometry invalid");
        }

        // Panel clicks: each row does its action, the events
        // forward, the labels read live.
        {
            NameTagOptions options;
            NameTagPanel panel(&options);
            check(panel.handle_click(0.5, 0.9),
                  "nametag panel: click show runs");
            check(!options.values().show_tags,
                  "nametag panel: click hides tags");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          NameTagPanelEventKind::kSettingChanged &&
                      panel.events()[0].setting == "show_tags" &&
                      panel.events()[0].value == 0.0,
                  "nametag panel: hide event forwarded");
            check(panel.row_label(0) == "Name tags: hidden",
                  "nametag panel: hidden label live");
            check(panel.handle_click(0.0, 0.9),
                  "nametag panel: u ignored, click runs");
            check(options.values().show_tags,
                  "nametag panel: u ignored, tags shown again");
            const double want[] = {64.0, 8.0, 16.0, 32.0};
            for (double d : want) {
                check(panel.handle_click(0.5, 0.6),
                      "nametag panel: click distance runs");
                check(options.values().max_distance_m == d,
                      "nametag panel: distance cycles");
            }
            char buf[64];
            std::snprintf(buf, sizeof(buf), "Tag distance: %.0f m",
                          32.0);
            check(panel.row_label(1) == buf,
                  "nametag panel: distance label after cycle");
            check(panel.handle_click(0.5, 0.4),
                  "nametag panel: click highlight runs");
            check(!options.values().speaking_highlight,
                  "nametag panel: click highlight off");
            check(panel.row_label(2) == "Speaking highlight: off",
                  "nametag panel: highlight label live");
            check(panel.handle_click(0.5, 0.1),
                  "nametag panel: click reset runs");
            check(options.is_default(),
                  "nametag panel: reset restores defaults");
            check(panel.events().size() == 1 &&
                      panel.events()[0].kind ==
                          NameTagPanelEventKind::kReset,
                  "nametag panel: reset event forwarded");
        }

        // Panel refusals: hidden, invalid, non-finite, outside
        // — the options stay alone.
        {
            NameTagOptions options;
            NameTagPanel panel(&options);
            panel.set_visible(false);
            check(!panel.handle_click(0.5, 0.9),
                  "nametag panel: hidden click refused");
            check(options.values().show_tags,
                  "nametag panel: hidden click changes nothing");
            check(!panel.last_error().empty(),
                  "nametag panel: hidden sets last_error");
            panel.set_visible(true);
            check(panel.handle_click(0.5, 0.9),
                  "nametag panel: shown again click runs");
            check(!options.values().show_tags,
                  "nametag panel: shown again hides tags");
            const double nan = std::numeric_limits<double>::quiet_NaN();
            check(!panel.handle_click(nan, 0.9),
                  "nametag panel: NaN u refused");
            check(!panel.handle_click(0.5, nan),
                  "nametag panel: NaN v refused");
            check(!panel.handle_click(0.5, 1.5),
                  "nametag panel: v above refused");
            check(!options.values().show_tags,
                  "nametag panel: refused clicks change nothing");
            NameTagPanel null_panel(nullptr);
            check(!null_panel.handle_click(0.5, 0.9),
                  "nametag panel: invalid click refused");
        }

        // handle_ui_event: only a click on this panel's id
        // applies.
        {
            NameTagOptions options;
            NameTagPanel panel(&options, default_nametag_panel(7));
            UiEvent click;
            click.kind = UiEventKind::kClick;
            click.panel_id = 7;
            click.u = 0.5;
            click.v = 0.9;
            check(panel.handle_ui_event(click),
                  "nametag panel: ui click runs");
            check(!options.values().show_tags,
                  "nametag panel: ui click hides tags");
            click.panel_id = 8;
            check(!panel.handle_ui_event(click),
                  "nametag panel: wrong panel ignored");
            check(!options.values().show_tags,
                  "nametag panel: wrong panel changes nothing");
            click.panel_id = 7;
            click.kind = UiEventKind::kPress;
            check(!panel.handle_ui_event(click),
                  "nametag panel: press ignored");
            check(!options.values().show_tags,
                  "nametag panel: press changes nothing");
        }
    }

    // --- M11.1 squeeze+trigger input routing -------------------------
    {
        // Names.
        check(std::string(router_target_name(RouterTarget::kEmpty)) ==
                  "empty",
              "router: empty target name");
        check(std::string(router_target_name(RouterTarget::kObject)) ==
                  "object",
              "router: object target name");
        check(std::string(router_target_name(RouterTarget::kUiPanel)) ==
                  "ui_panel",
              "router: ui panel target name");
        check(std::string(router_target_name(
                  static_cast<RouterTarget>(99))) == "",
              "router: bad target name empty");
        check(std::string(route_decision_name(RouteDecision::kNone)) ==
                  "none",
              "router: none decision name");
        check(std::string(route_decision_name(RouteDecision::kTeleport)) ==
                  "teleport",
              "router: teleport decision name");
        check(std::string(route_decision_name(RouteDecision::kObjectMenu)) ==
                  "object_menu",
              "router: object menu decision name");
        check(std::string(route_decision_name(RouteDecision::kUiClick)) ==
                  "ui_click",
              "router: ui click decision name");
        check(std::string(route_decision_name(
                  static_cast<RouteDecision>(99))) == "",
              "router: bad decision name empty");

        // First update silent; a squeeze already held on the
        // first frame arms with that frame's target (the input
        // seam's teleport_armed is true while the squeeze is
        // past its threshold, first frame included).
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: first update silent");
            check(!router.armed(), "router: first update unarmed");
            check(router.last_error().empty(),
                  "router: no error on a good update");
            SqueezeTriggerRouter armed_first;
            check(armed_first.update(true, true,
                                     RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: first frame squeeze+trigger silent");
            check(armed_first.armed(),
                  "router: first frame squeeze arms");
            check(armed_first.latched_target() == RouterTarget::kObject,
                  "router: first frame latches object");
            check(armed_first.update(true, false,
                                     RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: first frame trigger release silent");
            check(armed_first.update(true, true,
                                     RouterTarget::kObject) ==
                      RouteDecision::kObjectMenu,
                  "router: first frame arm fires menu on next press");
        }

        // Object -> menu, panel -> click, empty -> teleport.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: object setup silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: object squeeze silent");
            check(router.armed() &&
                      router.latched_target() == RouterTarget::kObject,
                  "router: object squeeze latches object");
            check(router.update(true, true, RouterTarget::kObject) ==
                      RouteDecision::kObjectMenu,
                  "router: object squeeze+trigger is the menu");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: object trigger release silent");
            check(router.update(false, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: object squeeze release silent");
            check(!router.armed(),
                  "router: object squeeze release disarms");
        }
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: panel setup silent");
            check(router.update(true, false, RouterTarget::kUiPanel) ==
                      RouteDecision::kNone,
                  "router: panel squeeze silent");
            check(router.update(true, true, RouterTarget::kUiPanel) ==
                      RouteDecision::kUiClick,
                  "router: panel squeeze+trigger is the click");
        }
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: empty setup silent");
            check(router.update(true, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: empty squeeze silent");
            check(router.update(true, true, RouterTarget::kEmpty) ==
                      RouteDecision::kTeleport,
                  "router: empty squeeze+trigger is teleport");
        }

        // The latched target wins: swinging the aim off the
        // object between squeeze and trigger does not change
        // what the gesture means.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: latch setup silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: latch squeeze silent");
            check(router.update(true, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: latch aim swing silent");
            check(router.latched_target() == RouterTarget::kObject,
                  "router: latch keeps the object");
            check(router.update(true, true, RouterTarget::kEmpty) ==
                      RouteDecision::kObjectMenu,
                  "router: latch fires the menu, not teleport");
        }

        // Squeeze released before the trigger: disarmed, the
        // trigger decides nothing.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: release setup silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: release squeeze silent");
            check(router.update(false, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: release squeeze release silent");
            check(!router.armed(), "router: release disarmed");
            check(router.update(false, true, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: release trigger alone is nothing");
        }

        // Trigger with no squeeze held: kNone — the plain
        // trigger click belongs to UiPointer, not the router.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: bare trigger setup silent");
            check(router.update(false, true, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: bare trigger press is nothing");
            check(router.update(false, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: bare trigger release silent");
        }

        // A second trigger press while the squeeze is still
        // held fires again with the same latched target.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: repeat setup silent");
            check(router.update(true, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: repeat squeeze silent");
            check(router.update(true, true, RouterTarget::kEmpty) ==
                      RouteDecision::kTeleport,
                  "router: repeat first press teleports");
            check(router.update(true, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: repeat release silent");
            check(router.update(true, true, RouterTarget::kEmpty) ==
                      RouteDecision::kTeleport,
                  "router: repeat second press teleports again");
        }

        // Same-frame squeeze release wins over the trigger
        // press: the gesture released as it fires fires
        // nothing.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: same-frame setup silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: same-frame squeeze silent");
            check(router.update(false, true, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: same-frame release beats the press");
            check(!router.armed(),
                  "router: same-frame release disarms");
        }

        // An invalid target is refused and the state is
        // untouched: still armed, still latched, and the next
        // good frame fires the latched decision.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: invalid setup silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: invalid squeeze silent");
            check(router.update(true, false,
                                static_cast<RouterTarget>(7)) ==
                      RouteDecision::kNone,
                  "router: invalid target refused");
            check(!router.last_error().empty(),
                  "router: invalid target sets an error");
            check(router.armed() &&
                      router.latched_target() == RouterTarget::kObject,
                  "router: invalid target leaves the latch alone");
            check(router.update(true, true, RouterTarget::kObject) ==
                      RouteDecision::kObjectMenu,
                  "router: good frame after refusal still fires");
        }

        // No ray: the latch clears, nothing is decided, and a
        // squeeze held through the untracked period does not
        // re-arm — the wearer re-squeezes for a fresh gesture.
        {
            SqueezeTriggerRouter router;
            check(router.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: no-ray setup silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: no-ray squeeze silent");
            check(router.armed(), "router: no-ray armed before loss");
            check(router.update_no_ray(true, false) ==
                      RouteDecision::kNone,
                  "router: no-ray decides nothing");
            check(!router.armed(), "router: no-ray disarms");
            check(router.latched_target() == RouterTarget::kEmpty,
                  "router: no-ray clears the latch");
            check(router.update(true, true, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: no-ray held squeeze never re-arms");
            check(router.update(false, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: no-ray squeeze release silent");
            check(router.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: no-ray fresh squeeze silent");
            check(router.update(true, true, RouterTarget::kObject) ==
                      RouteDecision::kObjectMenu,
                  "router: no-ray fresh gesture fires the menu");
        }

        // Two routers are independent: one hand's gesture
        // never fires the other's.
        {
            SqueezeTriggerRouter left, right;
            check(left.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone &&
                  right.update(false, false, RouterTarget::kEmpty) ==
                      RouteDecision::kNone,
                  "router: two hands setup silent");
            check(left.update(true, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: two hands left squeeze silent");
            check(right.update(false, true, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: two hands right bare trigger is nothing");
            check(left.update(true, true, RouterTarget::kObject) ==
                      RouteDecision::kObjectMenu,
                  "router: two hands left fires the menu");
            check(right.update(false, false, RouterTarget::kObject) ==
                      RouteDecision::kNone,
                  "router: two hands right release silent");
        }
    }

    // --- M11.2 name-tag options persistence ------------------------
    // Save / load the name-tag options (M6.2 store pattern):
    // missing file means defaults, malformed lines are ignored,
    // setters are the gate for every value in the file, and a
    // successful setter writes through immediately.
    {
        const std::filesystem::path nametag_tmp =
            unique_harness_dir("lpoculus_nametag_harness");
        std::filesystem::remove_all(nametag_tmp);
        std::filesystem::create_directories(nametag_tmp);
        const std::string nametag_file =
            (nametag_tmp / "nametag_options.txt").string();

        // Default path.
        check(!NameTagOptionsStore::default_nametag_options_path()
                   .empty(),
              "nametag-store: default path set");
        check(NameTagOptionsStore::default_nametag_options_path()
                      .find("nametag_options.txt") != std::string::npos,
              "nametag-store: default path named");

        // Missing file starts on the defaults; saving writes the
        // three lines in the fixed order.
        {
            NameTagOptionsStore store(nametag_file);
            check(store.options().is_default(),
                  "nametag-store: missing file starts on defaults");
            check(store.file_path() == nametag_file,
                  "nametag-store: file path kept");
            check(store.save(), "nametag-store: save of defaults succeeds");
            check(std::filesystem::exists(nametag_file),
                  "nametag-store: save creates the file");
            std::ifstream in(nametag_file);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(in, line)) lines.push_back(line);
            check(lines.size() == 3, "nametag-store: file holds three lines");
            if (lines.size() == 3) {
                check(lines[0] == "show_tags=1",
                      "nametag-store: line 1 is show tags");
                check(lines[1] == "max_distance_m=32",
                      "nametag-store: line 2 is the distance");
                check(lines[2] == "speaking_highlight=1",
                      "nametag-store: line 3 is the highlight");
            }
        }

        // Round-trip: every option changed, reloaded store reads
        // back exactly what was set — the double bit for bit.
        {
            NameTagOptionsStore store(nametag_file);
            check(store.set_show_tags(false),
                  "nametag-store: hide tags set through the store");
            check(store.set_max_distance_m(16.5),
                  "nametag-store: 16.5 m set through the store");
            check(store.set_speaking_highlight(false),
                  "nametag-store: highlight off set through the store");
            check(!store.options().is_default(),
                  "nametag-store: changed options are not default");
        }
        {
            NameTagOptionsStore reloaded(nametag_file);
            const NameTagOptionsValues& v = reloaded.options().values();
            check(!v.show_tags, "nametag-store: hidden tags survive reload");
            check(v.max_distance_m == 16.5,
                  "nametag-store: distance survives reload");
            check(!v.speaking_highlight,
                  "nametag-store: highlight off survives reload");
        }

        // Write-through: the file already holds the new value
        // after each setter, before any explicit save().
        {
            NameTagOptionsStore store(nametag_file);
            store.set_max_distance_m(24.25);
            std::ifstream in(nametag_file);
            std::string content((std::istreambuf_iterator<char>(in)),
                                std::istreambuf_iterator<char>());
            check(content.find("max_distance_m=24.25") !=
                      std::string::npos,
                  "nametag-store: setter writes through to the file");
        }

        // A refused setter leaves the options untouched and
        // does not rewrite the file.
        {
            std::ifstream before_in(nametag_file);
            std::string before((std::istreambuf_iterator<char>(before_in)),
                               std::istreambuf_iterator<char>());
            NameTagOptionsStore store(nametag_file);
            check(!store.set_max_distance_m(0.0),
                  "nametag-store: 0 m refused by the store");
            check(!store.set_max_distance_m(1001.0),
                  "nametag-store: 1001 m refused by the store");
            check(store.options().values().max_distance_m == 24.25,
                  "nametag-store: refusals leave the options alone");
            std::ifstream after_in(nametag_file);
            std::string after((std::istreambuf_iterator<char>(after_in)),
                              std::istreambuf_iterator<char>());
            check(before == after,
                  "nametag-store: refusals leave the file alone");
        }

        // Malformed lines are ignored, valid lines still apply,
        // and a later invalid duplicate never clobbers the
        // earlier valid one.
        {
            std::ofstream junk(nametag_file, std::ios::trunc);
            junk << "garbage-line-without-equals\n";
            junk << "show_tags=yes\n";
            junk << "show_tags=0\n";
            junk << "max_distance_m=0\n";      // out of range
            junk << "max_distance_m=20\n";     // valid, wins
            junk << "max_distance_m=1001\n";   // refused, keeps 20
            junk << "speaking_highlight=maybe\n";
            junk << "speaking_highlight=0\n";
            junk << "max_distance_m=abc\n";
            junk << "max_distance_m=12.5junk\n";
            junk << "max_distance_m=nan\n";
            junk << "unknown_key=1\n";
            junk << "=x\n";
            junk << "show_tags=\n";
            junk.close();
            NameTagOptionsStore reloaded(nametag_file);
            const NameTagOptionsValues& v = reloaded.options().values();
            check(!v.show_tags,
                  "nametag-store: junk file keeps the valid show tags");
            check(v.max_distance_m == 20.0,
                  "nametag-store: junk file keeps the valid distance");
            check(!v.speaking_highlight,
                  "nametag-store: junk file keeps the valid highlight");
        }

        // Reset restores the defaults and persists them.
        {
            NameTagOptionsStore store(nametag_file);
            check(!store.options().is_default(),
                  "nametag-store: non-default before reset");
            store.reset();
            check(store.options().is_default(),
                  "nametag-store: reset restores the defaults");
            NameTagOptionsStore reloaded(nametag_file);
            check(reloaded.options().is_default(),
                  "nametag-store: reset persists the defaults");
        }

        // In-memory only: setters still work, nothing is written.
        {
            NameTagOptionsStore store;
            check(store.file_path().empty(),
                  "nametag-store: in-memory store has no path");
            check(store.set_show_tags(false),
                  "nametag-store: in-memory setter works");
            check(store.set_max_distance_m(10.0),
                  "nametag-store: in-memory distance works");
            check(!store.save(),
                  "nametag-store: in-memory save reports nothing written");
            check(store.options().values().max_distance_m == 10.0,
                  "nametag-store: in-memory values still mutate");
        }
        std::filesystem::remove_all(nametag_tmp);
    }

    // --- M11.3 play-time session wiring --------------------------------
    // The M8.6 store + clock joined: construction seeds the
    // clock from the store, stop writes the finished session
    // back, and the clock's total and the store's total agree
    // after every stop. A null store is an invalid session.
    {
        const std::filesystem::path play_tmp =
            unique_harness_dir("lpoculus_playtime_harness");
        std::filesystem::remove_all(play_tmp);
        std::filesystem::create_directories(play_tmp);
        const std::string play_file =
            (play_tmp / "play_time.txt").string();

        // An invalid session (null store) refuses everything
        // and reads what is known for sure.
        {
            PlayTimeSession invalid(nullptr);
            check(!invalid.is_valid(), "playtime: null store invalid");
            check(!invalid.start_session(100.0),
                  "playtime: invalid start refused");
            check(!invalid.stop_session(200.0),
                  "playtime: invalid stop refused");
            check(!invalid.reset_for_new_wearer(300.0),
                  "playtime: invalid reset refused");
            check(!invalid.last_error().empty(),
                  "playtime: invalid calls set an error");
            check(!invalid.is_running(), "playtime: invalid not running");
            check(invalid.session_count() == 0,
                  "playtime: invalid session count 0");
            check(invalid.elapsed_s(100.0) == 0.0,
                  "playtime: invalid elapsed 0");
            check(invalid.total_play_s(100.0) == 0.0,
                  "playtime: invalid total 0");
            check(invalid.persisted_total_s() == 0.0,
                  "playtime: invalid persisted 0");
            check(invalid.status_line(100.0) ==
                      "in-world 0:00:00, total 0:00:00",
                  "playtime: invalid status line");
            check(invalid.store() == nullptr,
                  "playtime: invalid store is null");
            check(invalid.clock() != nullptr,
                  "playtime: invalid session still has a clock");
        }

        // Construction seeds the clock from the persisted
        // total: a live session adds on top of it.
        {
            PlayTimeStore store(play_file);
            check(store.set_total_s(3600.0),
                  "playtime: seed store total runs");
            PlayTimeSession session(&store);
            check(session.is_valid(), "playtime: session valid");
            check(near(session.total_play_s(0.0), 3600.0),
                  "playtime: construction seeds the total");
            check(near(session.persisted_total_s(), 3600.0),
                  "playtime: persisted total reads back");
            check(session.total_line(0.0) == "Total play-time: 1:00:00",
                  "playtime: seeded total line");
            check(session.store() == &store,
                  "playtime: store accessor kept");
        }

        // One session: the stop banks the elapsed in the
        // clock and writes it back to the store, and a
        // fresh store reloaded from the file agrees.
        {
            PlayTimeStore store(play_file);
            PlayTimeSession session(&store);
            check(session.start_session(100.0),
                  "playtime: start session runs");
            check(session.events().size() == 1,
                  "playtime: start emits one event");
            check(session.events()[0].kind ==
                      SessionClockEventKind::kStarted,
                  "playtime: start event is kStarted");
            check(session.is_running(), "playtime: running after start");
            check(session.session_count() == 1,
                  "playtime: session count 1 after start");
            check(near(session.elapsed_s(160.0), 60.0),
                  "playtime: elapsed 60 s mid-session");
            check(near(session.total_play_s(160.0), 3660.0),
                  "playtime: total 3660 s mid-session");
            check(session.status_line(160.0) ==
                      "in-world 0:01:00, total 1:01:00",
                  "playtime: status line mid-session");
            check(session.in_world_line(160.0) == "In-world: 0:01:00",
                  "playtime: in-world line mid-session");
            check(session.stop_session(200.0),
                  "playtime: stop session runs");
            check(session.events().size() == 1,
                  "playtime: stop emits one event");
            check(session.events()[0].kind ==
                      SessionClockEventKind::kStopped,
                  "playtime: stop event is kStopped");
            check(near(session.events()[0].seconds, 100.0),
                  "playtime: stop event carries 100 s");
            check(!session.is_running(),
                  "playtime: not running after stop");
            check(near(session.last_session_s(), 100.0),
                  "playtime: last session 100 s");
            check(near(session.total_play_s(200.0), 3700.0),
                  "playtime: clock total 3700 s after stop");
            check(near(session.persisted_total_s(), 3700.0),
                  "playtime: store total 3700 s after stop");
            check(session.clock()->total_play_s(200.0) ==
                      session.persisted_total_s(),
                  "playtime: clock and store agree after stop");
        }
        {
            PlayTimeStore reloaded(play_file);
            check(near(reloaded.total_s(), 3700.0),
                  "playtime: reloaded store reads 3700 s");
            std::ifstream in(play_file);
            std::string content((std::istreambuf_iterator<char>(in)),
                                std::istreambuf_iterator<char>());
            check(content == "total_s=3700\n",
                  "playtime: file holds the new total");
        }

        // A second session accumulates onto the first, in
        // both halves.
        {
            PlayTimeStore store(play_file);
            PlayTimeSession session(&store);
            check(session.start_session(300.0),
                  "playtime: second session start runs");
            check(session.stop_session(360.0),
                  "playtime: second session stop runs");
            check(session.session_count() == 1,
                  "playtime: fresh session counts its own session");
            check(near(session.total_play_s(360.0), 3760.0),
                  "playtime: clock total 3760 s after two sessions");
            check(near(session.persisted_total_s(), 3760.0),
                  "playtime: store total 3760 s after two sessions");
        }

        // A zero-length session counts with 0 s and writes
        // nothing new.
        {
            PlayTimeStore store(play_file);
            PlayTimeSession session(&store);
            check(session.start_session(400.0),
                  "playtime: zero-length start runs");
            check(session.stop_session(400.0),
                  "playtime: zero-length stop runs");
            check(session.session_count() == 1,
                  "playtime: zero-length session counts");
            check(near(session.persisted_total_s(), 3760.0),
                  "playtime: zero-length session adds nothing");
        }

        // Refusals leave the clock and the store untouched
        // and emit no event; a valid call still works after
        // them.
        {
            PlayTimeStore store(play_file);
            PlayTimeSession session(&store);
            check(session.start_session(500.0),
                  "playtime: refusal-run start runs");
            check(!session.start_session(510.0),
                  "playtime: start while running refused");
            check(session.events().empty(),
                  "playtime: refused start emits nothing");
            check(session.is_running(),
                  "playtime: refused start leaves it running");
            check(!session.start_session(
                      std::numeric_limits<double>::quiet_NaN()),
                  "playtime: start NaN refused");
            check(!session.start_session(-1.0),
                  "playtime: start negative refused");
            check(!session.start_session(400.0),
                  "playtime: start backwards refused");
            check(!session.stop_session(
                      std::numeric_limits<double>::quiet_NaN()),
                  "playtime: stop NaN refused");
            check(!session.stop_session(-1.0),
                  "playtime: stop negative refused");
            check(!session.stop_session(450.0),
                  "playtime: stop backwards refused");
            check(session.is_running(),
                  "playtime: refused stops leave it running");
            check(!session.reset_for_new_wearer(450.0),
                  "playtime: reset backwards refused");
            check(!session.last_error().empty(),
                  "playtime: refusals set an error");
            check(near(session.persisted_total_s(), 3760.0),
                  "playtime: refusals leave the store alone");
            check(session.stop_session(600.0),
                  "playtime: stop after refusals runs");
            check(near(session.persisted_total_s(), 3860.0),
                  "playtime: stop after refusals writes back");
            check(!session.stop_session(610.0),
                  "playtime: stop with no session refused");
            check(near(session.persisted_total_s(), 3860.0),
                  "playtime: refused stop leaves the store alone");
        }

        // reset_for_new_wearer clears the clock but never
        // touches the store; the next session adds onto the
        // persisted total from a clean clock.
        {
            PlayTimeStore store(play_file);
            PlayTimeSession session(&store);
            check(session.start_session(700.0),
                  "playtime: reset-run start runs");
            check(session.stop_session(800.0),
                  "playtime: reset-run stop runs");
            check(near(session.persisted_total_s(), 3960.0),
                  "playtime: reset-run store 3960 s");
            check(session.reset_for_new_wearer(900.0),
                  "playtime: reset runs");
            check(session.events().size() == 1,
                  "playtime: reset emits one event");
            check(session.events()[0].kind ==
                      SessionClockEventKind::kReset,
                  "playtime: reset event is kReset");
            check(!session.is_running(),
                  "playtime: reset stops the clock");
            check(session.session_count() == 0,
                  "playtime: reset clears the session count");
            check(near(session.total_play_s(900.0), 0.0),
                  "playtime: reset clears the clock total");
            check(near(session.persisted_total_s(), 3960.0),
                  "playtime: reset leaves the store alone");
            check(session.start_session(1000.0),
                  "playtime: start after reset runs");
            check(session.stop_session(1030.0),
                  "playtime: stop after reset runs");
            check(near(session.total_play_s(1030.0), 30.0),
                  "playtime: clock total 30 s after reset");
            check(near(session.persisted_total_s(), 3990.0),
                  "playtime: store total 3990 s after reset");
        }

        // In-memory only: sessions run and the in-memory
        // total accumulates, nothing is written anywhere.
        {
            PlayTimeStore store;
            PlayTimeSession session(&store);
            check(session.start_session(100.0),
                  "playtime: in-memory start runs");
            check(session.stop_session(160.0),
                  "playtime: in-memory stop runs");
            check(near(session.persisted_total_s(), 60.0),
                  "playtime: in-memory total accumulates");
            check(near(session.total_play_s(160.0), 60.0),
                  "playtime: in-memory clock total agrees");
        }
        std::filesystem::remove_all(play_tmp);
    }

    // --- M11.4 chat panel search row + keyboard wiring -----------------
    {
        // The M10.5 follow-up: a Search row on the M9.1 chat
        // panel that opens the M6 keyboard, the typed query
        // feeding the M10.5 filter, the filtered rows
        // replacing the panel rows while the filter is live.
        // The panel never types itself and never reads the
        // keyboard's draft — the app hands the submitted text
        // back with apply_search_query().
        auto row_v = [](int row, int count) {
            return 1.0 -
                   (static_cast<double>(row) + 0.5) /
                       static_cast<double>(count);
        };
        auto post = [](ChatLog& log, const std::string& id,
                       const std::string& name,
                       const std::string& text, bool self,
                       double now_s) {
            ChatMessage message;
            message.agent_id = id;
            message.display_name = name;
            message.text = text;
            message.from_self = self;
            return log.post(message, now_s);
        };
        const std::string kAda =
            "00000000-0000-0000-0000-000000000001";
        const std::string kBo =
            "00000000-0000-0000-0000-000000000002";
        const std::string kMe =
            "00000000-0000-0000-0000-000000000003";

        // Search row geometry with a filter attached: still
        // Search + Type + Close on an empty log, and the
        // filter line reads the filter's own summary.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(21));
            check(panel.is_valid(), "chatsearch: panel valid");
            check(panel.filter() == &filter,
                  "chatsearch: filter accessor");
            check(panel.row_count() == 3,
                  "chatsearch: empty log 3 rows");
            check(panel.row_kind(0) == ChatPanelRowKind::kSearch,
                  "chatsearch: empty row 0 is Search");
            check(panel.row_label(0) == "Search...",
                  "chatsearch: empty Search label");
            check(panel.filter_line() ==
                      "chat filter: no filter (0 messages)",
                  "chatsearch: empty filter line");
            check(panel.search_query().empty(),
                  "chatsearch: empty search query empty");
            check(!panel.is_filtering(),
                  "chatsearch: empty not filtering");
        }

        // Search label states: no keyboard, filtering, long
        // query truncation.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello world", false, 100.0),
                  "chatsearch: label post runs");
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(22));
            check(panel.apply_search_query("hello"),
                  "chatsearch: label set query runs");
            check(panel.row_label(1) == "Search: hello",
                  "chatsearch: filtering Search label");
            check(panel.is_filtering(),
                  "chatsearch: filtering after set");
            check(panel.search_query() == "hello",
                  "chatsearch: search query reads back");
            check(panel.filter_line() ==
                      "chat filter: 1 of 1 matching 'hello'",
                  "chatsearch: filtering filter line");
            // A long query that still matches: the second
            // message is 100 x's, so the 100-x query keeps
            // one match and the Search row stays row 1.
            const std::string long_text(100, 'x');
            check(post(log, kBo, "Bo", long_text, false, 101.0),
                  "chatsearch: label post long runs");
            const std::string long_query(100, 'x');
            check(panel.apply_search_query(long_query),
                  "chatsearch: long query set runs");
            check(panel.row_count() == 4,
                  "chatsearch: long query one match 4 rows");
            const std::string label = panel.row_label(1);
            check(label.size() == 80,
                  "chatsearch: long Search label truncated to 80");
            check(label.substr(0, 8) == "Search: ",
                  "chatsearch: long Search label keeps prefix");
            check(label.substr(label.size() - 3) == "...",
                  "chatsearch: long Search label ends with ellipsis");
            // No keyboard: the Search label says so even
            // with a filter attached (row 1: row 0 is the
            // one message in the log).
            ChatPanel no_keyboard(&log, nullptr, &filter,
                                  default_chat_panel(23));
            check(no_keyboard.row_label(1) ==
                      "Search... (no keyboard)",
                  "chatsearch: nokey Search label");
        }

        // Clicking Search asks for the keyboard; refusals
        // (no keyboard, no filter, invalid filter) leave the
        // panel alone.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatsearch: click post runs");
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(24));
            const int count = panel.row_count();
            check(count == 4, "chatsearch: click panel 4 rows");
            // Row 0 is the message; the Search row is row 1.
            check(panel.handle_click(0.5, row_v(1, count)),
                  "chatsearch: Search click runs");
            check(panel.events().size() == 1,
                  "chatsearch: Search click one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kSearchRequested,
                  "chatsearch: Search event search requested");
            check(panel.visible(),
                  "chatsearch: Search keeps panel open");
            // No keyboard.
            ChatPanel no_keyboard(&log, nullptr, &filter,
                                  default_chat_panel(25));
            check(!no_keyboard.handle_click(
                      0.5, row_v(1, no_keyboard.row_count())),
                  "chatsearch: nokey Search click refused");
            check(no_keyboard.last_error() == "no keyboard attached",
                  "chatsearch: nokey Search error");
            // Invalid filter.
            ChatLogFilter bad_filter(nullptr);
            ChatPanel bad(&log, &keyboard, &bad_filter,
                          default_chat_panel(26));
            check(bad.is_valid(),
                  "chatsearch: invalid filter panel still valid");
            check(!bad.handle_click(0.5, row_v(1, bad.row_count())),
                  "chatsearch: invalid filter Search refused");
            check(bad.last_error() == "filter invalid",
                  "chatsearch: invalid filter Search error");
            check(bad.filter_line() == "chat filter: invalid",
                  "chatsearch: invalid filter line");
        }

        // Filtered rows: only the matches are listed, oldest
        // first, capped at max_rows; the unread badge is
        // untouched by filtering; a message arriving or
        // pruning away while filtering shows up or drops out.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello world", false, 100.0),
                  "chatsearch: rows post Ada runs");
            check(post(log, kBo, "Bo", "goodbye", false, 101.0),
                  "chatsearch: rows post Bo runs");
            check(post(log, kMe, "Me", "hello again", true, 102.0),
                  "chatsearch: rows post self runs");
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(27));
            check(panel.row_count() == 6,
                  "chatsearch: unfiltered 6 rows");
            check(panel.apply_search_query("hello"),
                  "chatsearch: rows set query runs");
            check(panel.events().size() == 1,
                  "chatsearch: set query one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kSearchSet,
                  "chatsearch: set query event search set");
            check(panel.row_count() == 5,
                  "chatsearch: filtered 5 rows");
            check(panel.row_label(0) == "Ada: hello world",
                  "chatsearch: filtered row 0 Ada");
            check(panel.row_label(1) == "You: hello again",
                  "chatsearch: filtered row 1 self");
            check(panel.row_kind(2) == ChatPanelRowKind::kSearch,
                  "chatsearch: filtered row 2 Search");
            check(panel.row_kind(3) == ChatPanelRowKind::kType,
                  "chatsearch: filtered row 3 Type");
            check(panel.row_kind(4) == ChatPanelRowKind::kClose,
                  "chatsearch: filtered row 4 Close");
            // Filtering never touches the unread badge.
            check(panel.unread_badge() == "3 unread",
                  "chatsearch: filtered badge still 3 unread");
            check(panel.summary_line() ==
                      "chat: 3 messages (3 unread)",
                  "chatsearch: filtered summary still counts all");
            // A filtered message row is still read-only.
            check(!panel.handle_click(0.5, row_v(0, 5)),
                  "chatsearch: filtered message click refused");
            check(panel.last_error() ==
                      "message rows are not clickable",
                  "chatsearch: filtered message click error");
            // A new matching message arrives: live re-read.
            check(post(log, kBo, "Bo", "say hello", false, 103.0),
                  "chatsearch: live post runs");
            panel.refresh();
            check(panel.row_count() == 6,
                  "chatsearch: live arrival 6 rows");
            check(panel.row_label(2) == "Bo: say hello",
                  "chatsearch: live arrival newest last");
            // A match prunes away: it drops out.
            check(log.prune(100.0 + 300.0 + 1.0) == 1,
                  "chatsearch: prune drops Ada");
            panel.refresh();
            check(panel.row_count() == 5,
                  "chatsearch: pruned match 5 rows");
            check(panel.row_label(0) == "You: hello again",
                  "chatsearch: pruned first row is self");
            // show() still marks the log read while filtering.
            check(panel.show(), "chatsearch: show while filtering runs");
            check(log.unread_count() == 0,
                  "chatsearch: show marks read while filtering");
        }

        // The cap applies to matches: the most recent
        // max_rows matches, oldest first.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            ChatPanelConfig config;
            config.max_rows = 2;
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(28), config);
            check(post(log, kAda, "Ada", "hello one", false, 100.0),
                  "chatsearch: cap post one runs");
            check(post(log, kBo, "Bo", "hello two", false, 101.0),
                  "chatsearch: cap post two runs");
            check(post(log, kAda, "Ada", "hello three", false, 102.0),
                  "chatsearch: cap post three runs");
            check(panel.apply_search_query("hello"),
                  "chatsearch: cap set query runs");
            check(panel.row_count() == 5,
                  "chatsearch: cap filtered row count 5");
            check(panel.row_label(0) == "Bo: hello two",
                  "chatsearch: cap oldest match is two");
            check(panel.row_label(1) == "Ada: hello three",
                  "chatsearch: cap newest match is three");
        }

        // No match at all: no message rows, the three fixed
        // rows stay, and clearing the filter restores the
        // full log.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatsearch: nomatch post runs");
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(29));
            check(panel.apply_search_query("zzz"),
                  "chatsearch: nomatch set query runs");
            check(panel.row_count() == 3,
                  "chatsearch: nomatch 3 rows");
            check(panel.row_kind(0) == ChatPanelRowKind::kSearch,
                  "chatsearch: nomatch row 0 Search");
            check(panel.filter_line() ==
                      "chat filter: 0 of 1 matching 'zzz'",
                  "chatsearch: nomatch filter line");
            check(panel.clear_search(),
                  "chatsearch: clear search runs");
            check(panel.events().size() == 1,
                  "chatsearch: clear one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kSearchCleared,
                  "chatsearch: clear event search cleared");
            check(!panel.is_filtering(),
                  "chatsearch: clear stops filtering");
            check(panel.row_count() == 4,
                  "chatsearch: cleared 4 rows");
            check(panel.row_label(0) == "Ada: hello",
                  "chatsearch: cleared row 0 Ada");
            check(panel.row_label(1) == "Search...",
                  "chatsearch: cleared Search label");
        }

        // Refusals leave the previous query live: an
        // over-long query, no filter attached, an invalid
        // filter, an invalid panel.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatsearch: refusal post runs");
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(30));
            check(panel.apply_search_query("hello"),
                  "chatsearch: refusal set query runs");
            const std::string too_long(129, 'x');
            check(!panel.apply_search_query(too_long),
                  "chatsearch: over-long query refused");
            check(panel.last_error() == "query too long",
                  "chatsearch: over-long query error");
            check(panel.search_query() == "hello",
                  "chatsearch: over-long keeps previous query");
            check(panel.events().empty(),
                  "chatsearch: refused set emits nothing");
            check(panel.row_count() == 4,
                  "chatsearch: refused set rows unchanged");
            // No filter attached.
            ChatPanel no_filter(&log, &keyboard,
                                default_chat_panel(31));
            check(!no_filter.apply_search_query("hello"),
                  "chatsearch: no-filter apply refused");
            check(no_filter.last_error() == "no filter attached",
                  "chatsearch: no-filter apply error");
            check(!no_filter.clear_search(),
                  "chatsearch: no-filter clear refused");
            // Invalid filter.
            ChatLogFilter bad_filter(nullptr);
            ChatPanel bad(&log, &keyboard, &bad_filter,
                          default_chat_panel(32));
            check(!bad.apply_search_query("hello"),
                  "chatsearch: invalid filter apply refused");
            check(bad.last_error() == "invalid chat filter",
                  "chatsearch: invalid filter apply error");
            // Invalid panel.
            ChatPanel null_log(nullptr, &keyboard, &filter);
            check(!null_log.apply_search_query("hello"),
                  "chatsearch: invalid panel apply refused");
            check(null_log.last_error() == "invalid panel",
                  "chatsearch: invalid panel apply error");
        }

        // set_filter attaches and detaches at runtime: the
        // rows follow the attached filter at once, and
        // detaching returns to the unfiltered log.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello", false, 100.0),
                  "chatsearch: attach post Ada runs");
            check(post(log, kBo, "Bo", "goodbye", false, 101.0),
                  "chatsearch: attach post Bo runs");
            check(filter.set_query("hello"),
                  "chatsearch: attach preset query runs");
            ChatPanel panel(&log, &keyboard, default_chat_panel(33));
            check(panel.row_count() == 5,
                  "chatsearch: before attach 5 rows");
            panel.set_filter(&filter);
            check(panel.row_count() == 4,
                  "chatsearch: after attach 4 rows");
            check(panel.row_label(0) == "Ada: hello",
                  "chatsearch: after attach row 0 Ada");
            check(panel.filter() == &filter,
                  "chatsearch: filter accessor after attach");
            panel.set_filter(nullptr);
            check(panel.filter() == nullptr,
                  "chatsearch: filter accessor after detach");
            check(panel.row_count() == 5,
                  "chatsearch: after detach 5 rows");
            check(panel.row_label(1) == "Bo: goodbye",
                  "chatsearch: after detach row 1 Bo");
            check(panel.filter_line().empty(),
                  "chatsearch: filter line empty after detach");
        }

        // End to end: the whole path the app will wire — aim
        // the laser pointer at the Search row, press and
        // release, the panel asks for the keyboard, the
        // wearer types the query and submits, the app hands
        // the submitted text back, the rows filter.
        {
            ChatLog log;
            VrKeyboard keyboard;
            ChatLogFilter filter(&log);
            check(post(log, kAda, "Ada", "hello world", false, 100.0),
                  "chatsearch: e2e post Ada runs");
            check(post(log, kBo, "Bo", "goodbye", false, 101.0),
                  "chatsearch: e2e post Bo runs");
            ChatPanel panel(&log, &keyboard, &filter,
                            default_chat_panel(34));
            check(panel.row_count() == 5,
                  "chatsearch: e2e 5 rows to start");
            UiPointer pointer;
            check(pointer.add_panel(panel.panel()),
                  "chatsearch: e2e pointer add panel runs");
            // The panel is 0.9 m wide, 0.5 m high, centre
            // (1.5, 0, 1.6), so the middle of the Search row
            // (row 2 of 5) sits at (1.5, 0, 1.6) — v 0.5 —
            // and the ray from the origin through it is
            // (1.5, 0, 0) from (0, 0, 1.6).
            const double ray_origin[3] = {0.0, 0.0, 1.6};
            const double ray_dir[3] = {1.5, 0.0, 0.0};
            check(pointer.update(ray_origin, ray_dir, false),
                  "chatsearch: e2e pointer aim runs");
            check(near(pointer.hover().v, 0.5),
                  "chatsearch: e2e hover v is the Search row");
            check(pointer.update(ray_origin, ray_dir, true),
                  "chatsearch: e2e pointer press runs");
            check(pointer.update(ray_origin, ray_dir, false),
                  "chatsearch: e2e pointer release runs");
            bool saw_click = false;
            UiEvent click_event;
            for (const UiEvent& event : pointer.events()) {
                if (event.kind == UiEventKind::kClick) {
                    saw_click = true;
                    click_event = event;
                }
            }
            check(saw_click, "chatsearch: e2e pointer emits click");
            check(panel.handle_ui_event(click_event),
                  "chatsearch: e2e panel takes the click");
            check(panel.events().size() == 1,
                  "chatsearch: e2e click one event");
            check(panel.events()[0].kind ==
                      ChatPanelEventKind::kSearchRequested,
                  "chatsearch: e2e click asks for keyboard");
            // The wearer types "hello": h is row 2 col 5, e
            // row 1 col 2, l row 2 col 8, o row 1 col 8.
            check(keyboard.press_key(2, 5),
                  "chatsearch: e2e type h runs");
            check(keyboard.press_key(1, 2),
                  "chatsearch: e2e type e runs");
            check(keyboard.press_key(2, 8),
                  "chatsearch: e2e type l runs");
            check(keyboard.press_key(2, 8),
                  "chatsearch: e2e type l runs");
            check(keyboard.press_key(1, 8),
                  "chatsearch: e2e type o runs");
            check(keyboard.text() == "hello",
                  "chatsearch: e2e draft is hello");
            check(keyboard.submit(),
                  "chatsearch: e2e submit runs");
            check(keyboard.events().size() == 1,
                  "chatsearch: e2e submit one event");
            check(keyboard.events()[0].kind ==
                      KeyboardEventKind::kSubmitted,
                  "chatsearch: e2e submit event submitted");
            check(keyboard.events()[0].text == "hello",
                  "chatsearch: e2e submit carries hello");
            check(panel.apply_search_query(keyboard.events()[0].text),
                  "chatsearch: e2e apply submitted query runs");
            panel.refresh();
            check(panel.row_count() == 4,
                  "chatsearch: e2e filtered 4 rows");
            check(panel.row_label(0) == "Ada: hello world",
                  "chatsearch: e2e filtered row 0 Ada");
            check(panel.row_label(1) == "Search: hello",
                  "chatsearch: e2e filtered Search label");
        }
    }

    // --- M11.5 panel manager --------------------------------------------
    {
        // One open panel at a time: the manager owns which
        // panel (if any) is open, opening a panel closes the
        // one already open, and current() stays truthful
        // when a panel hides itself through its own Close row.
        check(std::string(PanelManager::panel_name(PanelId::kNone)) ==
                  "none",
              "panelmgr: none name");
        check(std::string(PanelManager::panel_name(PanelId::kSettings)) ==
                  "Settings",
              "panelmgr: settings name");
        check(std::string(PanelManager::panel_name(PanelId::kChat)) ==
                  "Chat",
              "panelmgr: chat name");
        check(std::string(PanelManager::panel_name(PanelId::kOnboarding)) ==
                  "Onboarding",
              "panelmgr: onboarding name");
        check(std::string(PanelManager::panel_name(
                  static_cast<PanelId>(99))) == "unknown",
              "panelmgr: unknown name");
        check(std::string(PanelManager::event_name(
                  PanelManagerEventKind::kOpened)) == "opened",
              "panelmgr: opened name");
        check(std::string(PanelManager::event_name(
                  PanelManagerEventKind::kClosed)) == "closed",
              "panelmgr: closed name");
        check(std::string(PanelManager::event_name(
                  static_cast<PanelManagerEventKind>(99))) == "unknown",
              "panelmgr: unknown event name");

        // An empty manager: nothing registered, nothing open,
        // every open/close refused, state untouched.
        {
            PanelManager manager;
            check(manager.registered_count() == 0,
                  "panelmgr: empty count 0");
            check(manager.current() == PanelId::kNone,
                  "panelmgr: empty current none");
            check(!manager.is_open(PanelId::kSettings),
                  "panelmgr: empty settings not open");
            check(!manager.registered(PanelId::kSettings),
                  "panelmgr: empty settings unregistered");
            check(!manager.open(PanelId::kSettings),
                  "panelmgr: empty open refused");
            check(manager.current() == PanelId::kNone,
                  "panelmgr: refused open keeps none");
            check(!manager.open(PanelId::kNone),
                  "panelmgr: open none refused");
            check(!manager.close(), "panelmgr: empty close refused");
            check(!manager.close_panel(PanelId::kSettings),
                  "panelmgr: empty close_panel refused");
            check(manager.events().empty(),
                  "panelmgr: refused calls leave no events");
            check(!manager.last_error().empty(),
                  "panelmgr: refusal sets last_error");
        }

        // Registration refusals: kNone, null panel, null
        // callbacks, and a duplicate id.
        {
            PanelManager manager;
            ComfortSettings settings;
            SettingsPanel panel(&settings);
            check(!manager.register_panel(PanelId::kNone, &panel),
                  "panelmgr: register none refused");
            check(!manager.register_panel(PanelId::kSettings,
                                          static_cast<SettingsPanel*>(nullptr)),
                  "panelmgr: register null panel refused");
            check(!manager.register_slot(
                      PanelId::kSettings, nullptr,
                      []() {}, []() { return false; }),
                  "panelmgr: register null show refused");
            check(!manager.register_slot(
                      PanelId::kSettings, []() {}, nullptr,
                      []() { return false; }),
                  "panelmgr: register null hide refused");
            check(!manager.register_slot(
                      PanelId::kSettings, []() {}, []() {}, nullptr),
                  "panelmgr: register null visible refused");
            check(manager.register_panel(PanelId::kSettings, &panel),
                  "panelmgr: register settings runs");
            check(manager.registered_count() == 1,
                  "panelmgr: one registered");
            check(manager.registered(PanelId::kSettings),
                  "panelmgr: settings registered");
            check(!manager.register_panel(PanelId::kSettings, &panel),
                  "panelmgr: duplicate register refused");
            check(manager.registered_count() == 1,
                  "panelmgr: duplicate keeps count 1");
        }

        // Registration hides the panel: panels default to
        // visible, and the manager establishes the invariant
        // that nothing is open until the app opens it.
        {
            PanelManager manager;
            ComfortSettings settings;
            SettingsPanel settings_panel(&settings);
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel teleport_panel(&store, &rig);
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanel chat_panel(&log, &keyboard,
                                 default_chat_panel(31));
            check(settings_panel.visible(),
                  "panelmgr: settings starts visible");
            check(teleport_panel.visible(),
                  "panelmgr: teleport starts visible");
            check(chat_panel.visible(),
                  "panelmgr: chat starts visible");
            check(manager.register_panel(PanelId::kSettings,
                                         &settings_panel),
                  "panelmgr: register settings for hide runs");
            check(!settings_panel.visible(),
                  "panelmgr: register hides settings");
            check(manager.register_panel(PanelId::kTeleport,
                                         &teleport_panel),
                  "panelmgr: register teleport runs");
            check(!teleport_panel.visible(),
                  "panelmgr: register hides teleport");
            check(manager.register_panel_with_show_hide(
                      PanelId::kChat, &chat_panel),
                  "panelmgr: register chat show/hide runs");
            check(!chat_panel.visible(),
                  "panelmgr: register hides chat");
            check(manager.current() == PanelId::kNone,
                  "panelmgr: all registered still none open");
            check(manager.registered_count() == 3,
                  "panelmgr: three registered");
        }

        // open / close / current on real panels: one open at
        // a time, displaced panel closed first, events in
        // order, re-opening the open panel a no-op.
        {
            PanelManager manager;
            ComfortSettings settings;
            SettingsPanel settings_panel(&settings);
            LandmarkStore store;
            AvatarRig rig;
            TeleportPanel teleport_panel(&store, &rig);
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanel chat_panel(&log, &keyboard,
                                 default_chat_panel(32));
            check(manager.register_panel(PanelId::kSettings,
                                         &settings_panel),
                  "panelmgr: open/close register settings runs");
            check(manager.register_panel(PanelId::kTeleport,
                                         &teleport_panel),
                  "panelmgr: open/close register teleport runs");
            check(manager.register_panel_with_show_hide(
                      PanelId::kChat, &chat_panel),
                  "panelmgr: open/close register chat runs");

            check(manager.open(PanelId::kSettings),
                  "panelmgr: open settings runs");
            check(settings_panel.visible(),
                  "panelmgr: settings visible after open");
            check(!teleport_panel.visible(),
                  "panelmgr: teleport hidden while settings open");
            check(!chat_panel.visible(),
                  "panelmgr: chat hidden while settings open");
            check(manager.current() == PanelId::kSettings,
                  "panelmgr: current settings after open");
            check(manager.is_open(PanelId::kSettings),
                  "panelmgr: settings is open");
            check(!manager.is_open(PanelId::kTeleport),
                  "panelmgr: teleport is not open");
            check(manager.events().size() == 1,
                  "panelmgr: open emits one event");
            check(manager.events()[0].kind ==
                      PanelManagerEventKind::kOpened,
                  "panelmgr: open event opened");
            check(manager.events()[0].id == PanelId::kSettings,
                  "panelmgr: open event settings");

            // Re-opening the open panel: a no-op success,
            // no events, the panel stays open.
            check(manager.open(PanelId::kSettings),
                  "panelmgr: reopen settings runs");
            check(manager.events().empty(),
                  "panelmgr: reopen emits no events");
            check(settings_panel.visible(),
                  "panelmgr: settings stays visible on reopen");

            // Opening another panel closes the first: the
            // displaced kClosed comes before the kOpened.
            check(manager.open(PanelId::kTeleport),
                  "panelmgr: open teleport runs");
            check(!settings_panel.visible(),
                  "panelmgr: settings hidden after teleport open");
            check(teleport_panel.visible(),
                  "panelmgr: teleport visible after open");
            check(manager.current() == PanelId::kTeleport,
                  "panelmgr: current teleport after open");
            check(manager.events().size() == 2,
                  "panelmgr: displace emits two events");
            check(manager.events()[0].kind ==
                      PanelManagerEventKind::kClosed &&
                      manager.events()[0].id == PanelId::kSettings,
                  "panelmgr: displace first closes settings");
            check(manager.events()[1].kind ==
                      PanelManagerEventKind::kOpened &&
                      manager.events()[1].id == PanelId::kTeleport,
                  "panelmgr: displace then opens teleport");

            // Opening an unregistered panel is refused and
            // leaves the open panel alone.
            check(!manager.open(PanelId::kHelp),
                  "panelmgr: open unregistered refused");
            check(manager.current() == PanelId::kTeleport,
                  "panelmgr: refused open keeps teleport");
            check(teleport_panel.visible(),
                  "panelmgr: teleport stays visible on refusal");
            check(manager.events().empty(),
                  "panelmgr: refused open leaves no events");

            // close_panel for a panel that is not open is
            // refused; for the open one it closes it.
            check(!manager.close_panel(PanelId::kSettings),
                  "panelmgr: close_panel wrong panel refused");
            check(manager.current() == PanelId::kTeleport,
                  "panelmgr: refused close_panel keeps teleport");
            check(manager.close_panel(PanelId::kTeleport),
                  "panelmgr: close_panel teleport runs");
            check(!teleport_panel.visible(),
                  "panelmgr: teleport hidden after close_panel");
            check(manager.current() == PanelId::kNone,
                  "panelmgr: none open after close_panel");
            check(manager.events().size() == 1,
                  "panelmgr: close_panel emits one event");
            check(manager.events()[0].kind ==
                      PanelManagerEventKind::kClosed &&
                      manager.events()[0].id == PanelId::kTeleport,
                  "panelmgr: close_panel event closes teleport");

            // close() with nothing open is refused.
            check(!manager.close(),
                  "panelmgr: close with none open refused");
            check(manager.events().empty(),
                  "panelmgr: refused close leaves no events");
        }

        // A panel that hides itself: the Close row sets its
        // own flag directly, and current() notices — the
        // manager never claims a closed panel is open, and
        // close() afterwards is a refused no-op, not a lie.
        {
            PanelManager manager;
            ComfortSettings settings;
            SettingsPanel settings_panel(&settings);
            check(manager.register_panel(PanelId::kSettings,
                                         &settings_panel),
                  "panelmgr: selfclose register runs");
            check(manager.open(PanelId::kSettings),
                  "panelmgr: selfclose open runs");
            check(manager.current() == PanelId::kSettings,
                  "panelmgr: selfclose current settings");
            // The panel's own Close row: hide it directly,
            // the way handle_click on the Close row does.
            settings_panel.set_visible(false);
            check(manager.current() == PanelId::kNone,
                  "panelmgr: self-hidden panel drops current");
            check(!manager.is_open(PanelId::kSettings),
                  "panelmgr: self-hidden panel not open");
            check(!manager.close(),
                  "panelmgr: close after self-hide refused");
            // And the panel opens again cleanly afterwards.
            check(manager.open(PanelId::kSettings),
                  "panelmgr: reopen after self-hide runs");
            check(settings_panel.visible(),
                  "panelmgr: reopened panel visible");
            check(manager.current() == PanelId::kSettings,
                  "panelmgr: current settings after reopen");
            check(manager.close(), "panelmgr: close after reopen runs");
            check(manager.current() == PanelId::kNone,
                  "panelmgr: none open after close");
        }

        // ChatPanel through the show/hide form: opening it
        // marks the log read, the way show() promises — the
        // plain set_visible form would have skipped that.
        {
            PanelManager manager;
            ChatLog log;
            VrKeyboard keyboard;
            ChatPanel chat_panel(&log, &keyboard,
                                 default_chat_panel(33));
            ChatMessage message;
            message.agent_id =
                "00000000-0000-0000-0000-000000000001";
            message.display_name = "Ada";
            message.text = "hello world";
            message.from_self = false;
            check(log.post(message, 100.0),
                  "panelmgr: chat post runs");
            check(chat_panel.unread_badge() == "1 unread",
                  "panelmgr: one unread before open");
            check(manager.register_panel_with_show_hide(
                      PanelId::kChat, &chat_panel),
                  "panelmgr: chat register show/hide runs");
            check(manager.open(PanelId::kChat),
                  "panelmgr: open chat runs");
            check(chat_panel.visible(),
                  "panelmgr: chat visible after open");
            check(chat_panel.unread_badge().empty(),
                  "panelmgr: opening chat marks log read");
            check(manager.events().size() == 1,
                  "panelmgr: open chat emits one event");
            check(manager.events()[0].kind ==
                      PanelManagerEventKind::kOpened,
                  "panelmgr: open chat event opened");
            check(manager.close(), "panelmgr: close chat runs");
            check(!chat_panel.visible(),
                  "panelmgr: chat hidden after close");
        }

        // A raw slot: a panel with no set_visible at all,
        // driven by the app's own callbacks — the route the
        // logout flow and the context menu would take.
        {
            struct FakePanel {
                bool visible = true;
                void show() { visible = true; }
                void hide() { visible = false; }
            };
            PanelManager manager;
            FakePanel fake;
            ComfortSettings settings;
            SettingsPanel settings_panel(&settings);
            check(manager.register_slot(
                      PanelId::kFriends, [&fake]() { fake.show(); },
                      [&fake]() { fake.hide(); },
                      [&fake]() { return fake.visible; }),
                  "panelmgr: register fake slot runs");
            check(!fake.visible,
                  "panelmgr: register slot hides fake");
            check(manager.register_panel(PanelId::kSettings,
                                         &settings_panel),
                  "panelmgr: slot register settings runs");
            check(manager.open(PanelId::kFriends),
                  "panelmgr: open fake runs");
            check(fake.visible, "panelmgr: fake visible after open");
            check(manager.current() == PanelId::kFriends,
                  "panelmgr: current fake after open");
            check(manager.open(PanelId::kSettings),
                  "panelmgr: open settings displaces fake");
            check(!fake.visible,
                  "panelmgr: fake hidden after displace");
            check(settings_panel.visible(),
                  "panelmgr: settings visible after displace");
            check(manager.events().size() == 2,
                  "panelmgr: slot displace emits two events");
            check(manager.events()[0].kind ==
                      PanelManagerEventKind::kClosed &&
                      manager.events()[0].id == PanelId::kFriends,
                  "panelmgr: slot displace closes friends");
            check(manager.close(), "panelmgr: close slot manager runs");
            check(manager.current() == PanelId::kNone,
                  "panelmgr: none open after slot close");
        }
    }

    // --- M12.1 VrApp session lifecycle + per-frame tick ---------
    // The app object: the play-time session + idle tracker
    // required, the resumer / panel manager / mirror status
    // optional; start / stop in the M7.4 teardown order,
    // tick as the per-frame heartbeat, the mirror block
    // read live.
    {
        const std::filesystem::path app_tmp =
            unique_harness_dir("lpoculus_app_harness");
        std::filesystem::remove_all(app_tmp);
        std::filesystem::create_directories(app_tmp);
        const std::string app_file =
            (app_tmp / "play_time.txt").string();

        // Names.
        check(std::string(VrApp::event_name(
                  VrAppEventKind::kSessionStarted)) == "session-started",
              "app: event name session-started");
        check(std::string(VrApp::event_name(
                  VrAppEventKind::kSessionStopped)) == "session-stopped",
              "app: event name session-stopped");
        check(std::string(VrApp::event_name(
                  VrAppEventKind::kWentAway)) == "went-away",
              "app: event name went-away");
        check(std::string(VrApp::event_name(
                  VrAppEventKind::kReturned)) == "returned",
              "app: event name returned");
        check(std::string(VrApp::event_name(
                  static_cast<VrAppEventKind>(99))) == "unknown",
              "app: unknown event name");

        // An invalid app (null play-time or null idle)
        // refuses every mutating call and reads what is
        // known for sure.
        {
            PlayTimeStore store;
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            VrApp no_play(nullptr, &idle);
            check(!no_play.is_valid(), "app: null play-time invalid");
            check(!no_play.start_session(100.0),
                  "app: invalid start refused");
            check(!no_play.stop_session(200.0),
                  "app: invalid stop refused");
            check(!no_play.tick(100.0, true),
                  "app: invalid tick refused");
            check(!no_play.last_error().empty(),
                  "app: invalid calls set an error");
            check(!no_play.is_running(), "app: invalid not running");
            check(no_play.status_block(100.0).empty(),
                  "app: invalid status block empty");
            check(no_play.play_time() == nullptr,
                  "app: invalid play-time accessor null");
            check(no_play.idle() == &idle,
                  "app: invalid idle accessor kept");
            VrApp no_idle(&session, nullptr);
            check(!no_idle.is_valid(), "app: null idle invalid");
            check(!no_idle.start_session(100.0),
                  "app: null-idle start refused");
            check(no_idle.play_time() == &session,
                  "app: null-idle play-time accessor kept");
            check(no_idle.idle() == nullptr,
                  "app: null-idle idle accessor null");
        }

        // An app on an invalid play-time session (null
        // store) propagates the session's refusal: the
        // idle reset runs first and is benign, the start
        // itself fails with the session's error.
        {
            PlayTimeSession invalid(nullptr);
            IdleTracker idle(IdleConfig{30.0});
            VrApp app(&invalid, &idle);
            check(app.is_valid(), "app: pointers live, app valid");
            check(!app.start_session(100.0),
                  "app: invalid session start refused");
            check(!app.last_error().empty(),
                  "app: session refusal carries an error");
            check(!app.is_running(), "app: refused start not running");
        }

        // One session: start notes activity, the play-time
        // totals agree after the stop, and a fresh store
        // reloaded from the file agrees too.
        {
            PlayTimeStore store(app_file);
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            VrApp app(&session, &idle);
            check(app.is_valid(), "app: session app valid");
            check(app.play_time() == &session,
                  "app: play-time accessor kept");
            check(app.idle() == &idle, "app: idle accessor kept");
            check(app.resumer() == nullptr,
                  "app: unwired resumer null");
            check(app.panels() == nullptr, "app: unwired panels null");
            check(app.status() == nullptr, "app: unwired status null");
            check(!app.is_running(), "app: not running before start");
            check(!app.tick(100.0, false),
                  "app: tick with no session refused");
            check(app.start_session(100.0), "app: start session runs");
            check(app.is_running(), "app: running after start");
            check(app.last_seen_s() == 100.0,
                  "app: last seen is the start time");
            check(app.events().size() == 1 &&
                      app.events()[0].kind ==
                          VrAppEventKind::kSessionStarted,
                  "app: start emits session-started");
            check(!app.start_session(110.0),
                  "app: double start refused");
            check(app.is_running(),
                  "app: refused double start keeps running");
            check(near(app.play_time()->elapsed_s(150.0), 50.0),
                  "app: elapsed 50 s mid-session");
            check(near(app.play_time()->total_play_s(150.0), 50.0),
                  "app: total 50 s mid-session");
            check(app.stop_session(200.0), "app: stop session runs");
            check(!app.is_running(), "app: not running after stop");
            check(app.events().size() == 1 &&
                      app.events()[0].kind ==
                          VrAppEventKind::kSessionStopped,
                  "app: stop emits session-stopped");
            check(app.play_time()->session_count() == 1,
                  "app: one session counted");
            check(near(app.play_time()->last_session_s(), 100.0),
                  "app: last session banked 100 s");
            check(near(app.play_time()->persisted_total_s(), 100.0),
                  "app: persisted total 100 s after stop");
            check(!app.stop_session(210.0),
                  "app: stop with no session refused");
            PlayTimeStore reloaded(app_file);
            check(near(reloaded.total_s(), 100.0),
                  "app: fresh store reloads the same total");
        }

        // Clock refusals: non-finite, negative, and
        // backwards times leave the session alone.
        {
            PlayTimeStore store;
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            VrApp app(&session, &idle);
            const double nan =
                std::numeric_limits<double>::quiet_NaN();
            check(!app.start_session(nan), "app: NaN start refused");
            check(!app.start_session(-1.0),
                  "app: negative start refused");
            check(app.start_session(300.0), "app: start at 300 runs");
            check(!app.tick(299.0, false),
                  "app: backwards tick refused");
            check(app.is_running(),
                  "app: refused tick keeps running");
            check(!app.stop_session(299.0),
                  "app: backwards stop refused");
            check(app.is_running(),
                  "app: refused stop keeps running");
            check(app.stop_session(400.0), "app: stop at 400 runs");
            check(!app.start_session(350.0),
                  "app: backwards start refused");
        }

        // Tick drives the idle timer: input notes activity,
        // a quiet frame advances it, away / returned are
        // forwarded as the app's own events with the
        // tracker's idle seconds. The threshold is exclusive
        // — exactly 30 s idle still counts as active.
        {
            PlayTimeStore store;
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            VrApp app(&session, &idle);
            check(app.start_session(100.0), "app: idle start runs");
            check(app.tick(110.0, true), "app: input tick runs");
            check(idle.activity_count() == 1,
                  "app: input tick notes activity");
            check(app.events().empty(),
                  "app: active input tick emits nothing");
            check(app.tick(129.0, false), "app: quiet tick runs");
            check(!idle.is_away(), "app: 19 s idle still active");
            check(app.tick(140.0, false),
                  "app: boundary tick runs");
            check(!idle.is_away(),
                  "app: exactly 30 s idle still active");
            check(app.events().empty(),
                  "app: boundary tick emits nothing");
            check(app.tick(141.0, false), "app: away tick runs");
            check(idle.is_away(), "app: 31 s idle goes away");
            check(app.events().size() == 1 &&
                      app.events()[0].kind ==
                          VrAppEventKind::kWentAway &&
                      near(app.events()[0].idle_s, 31.0),
                  "app: away forwarded with 31 s");
            check(app.tick(142.0, false), "app: away tick runs");
            check(app.events().empty(),
                  "app: staying away emits nothing");
            check(app.tick(145.0, true), "app: return tick runs");
            check(!idle.is_away(), "app: input returns to active");
            check(app.events().size() == 1 &&
                      app.events()[0].kind ==
                          VrAppEventKind::kReturned &&
                      near(app.events()[0].idle_s, 35.0),
                  "app: return forwarded with 35 s");
            check(app.stop_session(150.0), "app: idle stop runs");
        }

        // Stop closes the open panel through the manager.
        {
            PlayTimeStore store;
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            ComfortSettings comfort;
            SettingsPanel panel(&comfort);
            PanelManager manager;
            check(manager.register_panel(PanelId::kSettings, &panel),
                  "app: panel registers");
            check(manager.open(PanelId::kSettings),
                  "app: settings opens");
            check(panel.visible(), "app: settings visible");
            VrApp app(&session, &idle, nullptr, &manager);
            check(app.panels() == &manager,
                  "app: panels accessor kept");
            check(app.start_session(100.0), "app: panel start runs");
            check(app.stop_session(200.0), "app: panel stop runs");
            check(manager.current() == PanelId::kNone,
                  "app: stop closes the open panel");
            check(!panel.visible(), "app: panel hidden after stop");
        }

        // The status block delegates to the wired
        // MirrorStatus and reads "" when unwired.
        {
            PlayTimeStore store;
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            ComfortSettings comfort;
            MirrorStatus status(nullptr, nullptr, nullptr, &idle,
                                &comfort);
            VrApp wired(&session, &idle, nullptr, nullptr, &status);
            check(wired.status() == &status,
                  "app: status accessor kept");
            // Before any session the block still reads: the
            // idle tracker reports idle since 0.0, honestly.
            check(wired.status_block(150.0).find(
                      "idle: active, idle 150 s") != std::string::npos,
                  "app: block reads idle-since-0 before start");
            check(wired.start_session(100.0), "app: status start runs");
            const std::string block = wired.status_block(150.0);
            check(!block.empty(), "app: block non-empty in session");
            check(block.find("login: no session") != std::string::npos,
                  "app: block login line reads no session");
            check(block.find("idle: active, idle 50 s") !=
                      std::string::npos,
                  "app: block idle line reads 50 s");
            check(block.find("comfort: ") != std::string::npos,
                  "app: block carries a comfort line");
            check(block.find("voice: no data") != std::string::npos,
                  "app: block voice line reads no data");
            check(wired.stop_session(200.0), "app: status stop runs");
            VrApp unwired(&session, &idle);
            check(unwired.status_block(150.0).empty(),
                  "app: unwired block is empty");
        }

        // The resumer through the app: a drop schedules
        // retries on the app's tick, and the stop zeroes
        // the stored password. Needs the mock base (the
        // login replay runs against it).
        if (argc < 2) {
            std::printf("no mock base path given — app resumer tests "
                        "skipped\n");
        } else {
            struct AppResumeWaiter {
                std::mutex mutex;
                std::condition_variable cv;
                std::vector<ResumeEvent> seen;
                void operator()(const ResumeEvent& e) {
                    std::lock_guard<std::mutex> lock(mutex);
                    seen.push_back(e);
                    cv.notify_all();
                }
                bool wait_count(ResumeEventKind kind, int n, int ms) {
                    std::unique_lock<std::mutex> lock(mutex);
                    return cv.wait_for(
                        lock, std::chrono::milliseconds(ms),
                        [this, kind, n] {
                            int c = 0;
                            for (const ResumeEvent& e : seen)
                                if (e.kind == kind) ++c;
                            return c >= n;
                        });
                }
            };
            BaseBridge mock;
            check(mock.load(argv[1]), "app-resume: mock base loads");
            LoginController ctl(mock);
            const ResumeConfig fast{0.1, 0.4, 3};
            SessionResumer resumer(ctl, fast);
            AppResumeWaiter waiter;
            resumer.set_event_callback(std::ref(waiter));
            const LpLoginRequest req =
                mock_request("Test User", "wrong-password");
            LpLoginResult fake{};
            check(resumer.on_connected(req, fake),
                  "app-resume: on_connected accepted");
            PlayTimeStore store;
            PlayTimeSession session(&store);
            IdleTracker idle(IdleConfig{30.0});
            VrApp app(&session, &idle, &resumer);
            check(app.resumer() == &resumer,
                  "app: resumer accessor kept");
            check(app.start_session(100.0), "app-resume: start runs");
            check(resumer.on_dropped(100.0),
                  "app-resume: drop accepted");
            check(resumer.status_line(100.0) ==
                      "connection dropped — retry 1/3 in 0s",
                  "app-resume: dropped status line");
            check(app.tick(100.05, false),
                  "app-resume: early tick runs");
            check(resumer.attempts() == 0,
                  "app-resume: early tick starts nothing");
            check(app.tick(100.11, false),
                  "app-resume: retry tick runs");
            // 15 s, not the 5 s the M7.2 waiter tests use:
            // the mock failure is instant, but the worker
            // thread's outcome can arrive late when this
            // shared cell is loaded (the same load
            // sensitivity the M7.2 resume-fail test shows
            // under parallel runs) — the wait only costs
            // wall time when the outcome is actually late.
            check(waiter.wait_count(ResumeEventKind::kAttemptFailed,
                                    1, 15000),
                  "app-resume: first attempt failed");
            check(resumer.state() == ResumeState::kDropped,
                  "app-resume: dropped after first failure");
            check(resumer.attempts() == 1,
                  "app-resume: one failed attempt");
            check(app.tick(100.32, false),
                  "app-resume: second retry tick runs");
            check(waiter.wait_count(ResumeEventKind::kAttemptFailed,
                                    2, 15000),
                  "app-resume: second attempt failed");
            check(resumer.attempts() == 2,
                  "app-resume: two failed attempts");
            check(app.stop_session(101.0), "app-resume: stop runs");
            check(resumer.state() == ResumeState::kStopped,
                  "app-resume: resumer stopped on app stop");
            check(!resumer.has_stored_credentials(),
                  "app-resume: password zeroed on app stop");
            ctl.join();
        }

        std::filesystem::remove_all(app_tmp);
    }

    check(!default_report_dir().empty(), "diag: default report dir set");
    check(default_log_file().find("linkpoint-oculus.log") !=
              std::string::npos,
          "diag: default log file named");
    std::filesystem::remove_all(diag_tmp);

    std::printf("probe_harness: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
