// main.cpp — linkpoint-oculus entry point (M1 skeleton).
//
// Startup order (never crash, always tell the truth on the mirror):
//   1. Diagnostics first: log file + crash handlers + restore the
//      previous run's queued reports and crash marker, flush at
//      launch. A crash in step 2 or 3 must still leave evidence.
//   2. Probe for an OpenXR runtime / headset (xr_probe).
//   3. Try to load the linkpoint-base DLL (base_bridge) — absence is
//      reported, not hidden.
//   4. Open the desktop mirror window with both results in the
//      status area. On non-Windows builds (the Linux harness) the
//      same two results are printed to stdout instead.
//
// Diagnostics transport: on Windows the reporter POSTs through
// WinHTTP (src/http_winhttp.cpp); on the Linux console build there
// is no HTTP client, so flush keeps reports queued on-device —
// capture + queue work, delivery starts when the ingest endpoint
// is live and the Windows leg runs.
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/diagnostics.h"
#include "linkpoint_oculus/diagnostics_prefs.h"
#include "linkpoint_oculus/xr_probe.h"
#include "linkpoint_oculus/vulkan_device_probe.h"
#include "linkpoint_oculus/vulkan_instance.h"
#include "linkpoint_oculus/vulkan_loader_probe.h"
#include "linkpoint_oculus/xr_frame_probe.h"
#include "linkpoint_oculus/xr_locate_views_probe.h"
#include "linkpoint_oculus/xr_projection_layer_probe.h"
#include "linkpoint_oculus/filament_frame_probe.h"
#include "linkpoint_oculus/filament_seam_probe.h"
#include "linkpoint_oculus/xr_layer_submit_probe.h"
#include "linkpoint_oculus/xr_swapchain_clear_probe.h"
#include "linkpoint_oculus/xr_swapchain_probe.h"
#include "linkpoint_oculus/xr_touch_actions_probe.h"
#include "linkpoint_oculus/xr_vulkan_session_probe.h"
#include "linkpoint_oculus/xr_session.h"

#if defined(_WIN32)
#include "linkpoint_oculus/mirror_window.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

// M19.56: one version string for diagnostics and
// --version, defined with the pure parser.
constexpr const char* kAppVersion =
    lpoculus::kLinkpointOculusVersion;

std::string probe_summary(const lpoculus::ProbeResult& probe,
                          const lpoculus::XrSession& session) {
    if (probe.kind == lpoculus::ProbeKind::kPresent) {
        return "Headset: " +
               (probe.system_name.empty() ? std::string("OpenXR HMD")
                                          : probe.system_name) +
               " — runtime: " + probe.runtime_name +
               " — XR state: " +
               lpoculus::XrSession::state_name(session.state()) +
               " — " + lpoculus::probe_capability_summary(probe);
    }
    return "XR: " + probe.reason + " — the viewer still opens in flat "
           "mirror mode; nothing is faked.";
}

std::string base_summary(const lpoculus::BaseBridge& base) {
    if (base.loaded())
        return "linkpoint-base: linked, version " + base.base_version() +
               " — " + base.optional_surfaces_summary();
    return "linkpoint-base: not linked (" + base.last_error() +
           ") — login is unavailable in this build.";
}

// M19.8: build the session plan from the probe (no shell
// extension additions or enumerated queue families exist at
// startup yet, so the plan blocks honestly until the device
// leg) and probe-create a VkInstance only if plan + loader
// both clear. Today this prints why creation was not
// attempted; on a headset PC with a ready plan it creates and
// destroys a real instance as the M2 session leg's first step.
std::string instance_summary(const lpoculus::ProbeResult& probe,
                             const lpoculus::VulkanLoaderProbe& loader) {
    const lpoculus::VulkanSessionPlan plan =
        lpoculus::build_vulkan_session_plan(probe, {}, {}, {});
    return lpoculus::vulkan_instance_summary(
        lpoculus::probe_create_vulkan_instance(plan, loader));
}

// M19.9: the device leg the M19.8 note sequenced. Same plan,
// but the device probe tolerates the one blocker it exists to
// answer ("queue families not reported" — instance creation
// needs no queue family), so on a headset PC it creates the
// instance, enumerates physical devices, and names the
// selected GPU + graphics queue family; every other blocker
// still blocks by name, so today this prints why the probe was
// not attempted.
std::string device_summary(const lpoculus::ProbeResult& probe,
                           const lpoculus::VulkanLoaderProbe& loader) {
    const lpoculus::VulkanSessionPlan plan =
        lpoculus::build_vulkan_session_plan(probe, {}, {}, {});
    return lpoculus::vulkan_device_summary(
        lpoculus::probe_vulkan_physical_devices(plan, loader));
}

// M19.10: one leg further — same plan, but the probe now
// creates a VkDevice on the selected physical device (one
// graphics queue, exactly the plan's device extensions),
// obtains queue 0, and destroys device then instance. Every
// blocker still blocks by name, so today this prints why
// creation was not attempted; on a headset PC it proves the
// logical-device leg the xrCreateSession step will consume.
std::string logical_device_summary(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    const lpoculus::VulkanSessionPlan plan =
        lpoculus::build_vulkan_session_plan(probe, {}, {}, {});
    return lpoculus::vulkan_device_create_summary(
        lpoculus::probe_create_vulkan_device(plan, loader));
}

// M19.11: the xrCreateSession leg — XrInstance + system +
// graphics requirements, runtime graphics-device cross-check,
// VkDevice, session created and destroyed, reverse teardown.
// Gate blockers still block by name, so today this prints why
// no session was attempted; on a headset PC it proves the
// session leg M2's swapchain work will build on.
std::string session_summary(const lpoculus::ProbeResult& probe,
                            const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_vulkan_session_summary(
        lpoculus::probe_create_xr_vulkan_session(probe, loader));
}

// M19.12: the swapchain leg inside the M19.11 session —
// formats enumerated, format chosen only from what the runtime
// offers, one swapchain per eye created, image counts read,
// both destroyed in reverse order before session teardown.
// Gate blockers still block by name, so today this prints why
// no swapchain was attempted.
std::string swapchain_summary(const lpoculus::ProbeResult& probe,
                              const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_swapchain_summary(
        lpoculus::probe_create_xr_swapchains(probe, loader));
}

// M19.13: one bounded frame cycle inside the M19.12
// swapchains — READY gate, xrBeginSession, wait/begin frame,
// per-eye acquire/wait/release when shouldRender, empty
// xrEndFrame, orderly exit. Gate blockers still block by name,
// so today this prints why no frame was attempted.
std::string frame_summary(const lpoculus::ProbeResult& probe,
                          const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_frame_summary(
        lpoculus::probe_xr_frame_cycle(probe, loader));
}

// M19.14: reference space + xrLocateViews inside the M19.13
// begun frame — LOCAL preferred (VIEW fallback), views
// validated, space destroyed, still zero layers. Gate
// blockers still block by name, so today this prints why no
// views were located.
std::string locate_views_summary(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_locate_views_summary(
        lpoculus::probe_xr_locate_views(probe, loader));
}

// M19.15: projection layer built live inside the M19.14 begun
// frame from the located views + per-eye swapchains, validated
// and deliberately not submitted (images unwritten until the
// clear leg). Gate blockers still block by name, so today this
// prints why no layer was attempted.
std::string projection_layer_summary(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_projection_layer_summary(
        lpoculus::probe_xr_projection_layer(probe, loader));
}

// M19.16/M19.17: swapchain clear — inputs validated inside
// the M19.14 begun frame, then the write itself between
// acquire/wait and release (barriers + vkCmdClearColorImage +
// fence wait; still zero layers submitted). Gate blockers
// still block by name, so today this prints why no clear was
// attempted.
std::string swapchain_clear_summary(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_swapchain_clear_summary(
        lpoculus::probe_xr_swapchain_clear(probe, loader));
}

// M19.18: the joined leg — layer built from located views,
// both acquired images cleared and released, then the layer
// submitted in xrEndFrame only on a clear decision, space
// destroyed after. M19.19 sustains it over a bounded loop
// (kXrLayerSubmitProbeFrames) so swapchain rotation and
// repeated acquire/clear/release are proven, not one frame.
// Gate blockers still block by name, so today this prints
// why no submission was attempted.
std::string layer_submit_summary(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_layer_submit_summary(
        lpoculus::probe_xr_layer_submit(
            probe, loader, "",
            lpoculus::kXrLayerSubmitProbeFrames));
}

// M19.20: the Filament seam plan built from the live
// handles inside the begun frame (shared VkDevice, per-eye
// bundles, queue assignment). Filament is not linked yet,
// so today this prints why no Engine was created; on a
// headset PC the plan leg still names that blocker until
// the Engine leg lands.
std::string filament_seam_text(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::filament_seam_summary(
        lpoculus::probe_filament_seam(probe, loader));
}

// M19.25: Engine + scene wired into the submitted frame
// leg with head pose, sustained over the same bounded
// loop; without Filament linked (today) every frame
// takes the clear fallback and the line names why. Gate
// blockers still block by name, so today this prints
// why no Filament frame was attempted. M19.28: a
// sustained run (--vr / --vr-frames N) passes its frame
// count here instead of the probe count. M19.30: this
// leg also attaches/syncs Touch in its own session, so
// its summary names the Touch outcome too.
std::string filament_frame_text(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader,
    uint32_t frames = lpoculus::kXrLayerSubmitProbeFrames) {
    return lpoculus::filament_frame_summary(
        lpoculus::probe_filament_frame(probe, loader, "",
                                       frames));
}

// M19.29: Touch action set + bindings attached inside
// its own bounded frame leg, synced and read per frame
// into the xr_input seam. Gate blockers still block by
// name, so today this prints why no actions were created.
// Probe runs only: since M19.30 a sustained --vr run
// syncs Touch inside the Filament frame leg's own
// session (named in that leg's summary line), so this
// standalone leg is no longer listed as skipped there.
std::string touch_actions_text(
    const lpoculus::ProbeResult& probe,
    const lpoculus::VulkanLoaderProbe& loader) {
    return lpoculus::xr_touch_actions_summary(
        lpoculus::probe_xr_touch_actions(probe, loader));
}

// Startup lines in order (M19.28). Probe run: every leg,
// exactly as before. Sustained run: probe + base + loader,
// then the mode and skipped-legs lines, then only the
// Filament frame leg for the requested frames — the
// intermediate legs each create/destroy their own
// OpenXR/Vulkan sessions, which on a real headset is churn
// before the one leg the wearer is meant to see. A parse
// error leads with its named line and runs the probe legs.
std::vector<std::string> startup_lines(
    const lpoculus::ProbeResult& probe,
    const lpoculus::XrSession& session,
    const lpoculus::BaseBridge& base,
    const lpoculus::VulkanLoaderProbe& loader,
    const lpoculus::VrRunOptions& options) {
    std::vector<std::string> lines;
    if (!options.error.empty())
        lines.push_back(
            lpoculus::vr_run_options_summary(options));
    lines.push_back(probe_summary(probe, session));
    lines.push_back(base_summary(base));
    lines.push_back(lpoculus::vulkan_loader_summary(loader));
    if (options.sustained) {
        lines.push_back(
            lpoculus::vr_run_options_summary(options));
        lines.push_back(
            "startup probe legs skipped for sustained VR "
            "run (instance/device/session/swapchain/frame/"
            "locate/projection/clear/submit/seam) — "
            "running only the Filament frame leg "
            "(Touch joined into its session)");
        lines.push_back(
            filament_frame_text(probe, loader,
                                options.frames));
        return lines;
    }
    lines.push_back(instance_summary(probe, loader));
    lines.push_back(device_summary(probe, loader));
    lines.push_back(logical_device_summary(probe, loader));
    lines.push_back(session_summary(probe, loader));
    lines.push_back(swapchain_summary(probe, loader));
    lines.push_back(frame_summary(probe, loader));
    lines.push_back(locate_views_summary(probe, loader));
    lines.push_back(projection_layer_summary(probe, loader));
    lines.push_back(swapchain_clear_summary(probe, loader));
    lines.push_back(layer_submit_summary(probe, loader));
    lines.push_back(filament_seam_text(probe, loader));
    lines.push_back(filament_frame_text(probe, loader));
    lines.push_back(touch_actions_text(probe, loader));
    return lines;
}

#if defined(_WIN32)
// Splits the wWinMain command line into ASCII arguments for
// parse_vr_run_args: whitespace-separated, double quotes
// group, non-ASCII becomes '?' so it parses as an unknown
// argument and is named, never silently dropped.
std::vector<std::string> command_line_args(PWSTR command_line) {
    std::vector<std::string> args;
    if (!command_line) return args;
    std::string current;
    bool quoted = false;
    bool in_arg = false;
    for (const wchar_t* p = command_line;; ++p) {
        const wchar_t c = *p;
        if (c == L'\0' ||
            (!quoted && (c == L' ' || c == L'\t'))) {
            if (in_arg) args.push_back(current);
            current.clear();
            in_arg = false;
            if (c == L'\0') break;
        } else if (c == L'"') {
            quoted = !quoted;
            in_arg = true;
        } else {
            in_arg = true;
            current.push_back(
                c >= 0x20 && c < 0x7f
                    ? static_cast<char>(c)
                    : '?');
        }
    }
    return args;
}
#endif

#if defined(_WIN32)
// M19.55/M19.56: the Windows entry is a GUI-subsystem app
// with no console, so --help / --version show the same pure
// text in a message box and exit before
// diagnostics/probing/DLL load.
void show_text_message_box(const std::string& usage,
                           const wchar_t* title) {
    std::wstring wide;
    wide.reserve(usage.size());
    for (const char c : usage)
        wide.push_back(c == '\n' ? L'\r' : static_cast<wchar_t>(c));
    // MessageBoxW wants CRLF pairs for line breaks.
    std::wstring text;
    text.reserve(wide.size() + 16);
    for (const wchar_t c : wide) {
        text.push_back(c);
        if (c == L'\r') text.push_back(L'\n');
    }
    MessageBoxW(nullptr, text.c_str(), title,
                MB_OK | MB_ICONINFORMATION);
}
#endif

// Flushes the report queue and deletes the files of the reports
// that were accepted (2xx). Runs on a background thread at launch
// and after login, never on the UI thread or the crash path.
void flush_and_prune(const std::string& report_dir,
                     lpoculus::DiagnosticsReporter* reporter) {
    if (!reporter) return;
    const std::vector<std::string> sent = reporter->flush();
    for (const std::string& id : sent) lpoculus::remove_report(report_dir, id);
    if (!sent.empty())
        lpoculus::LpLog::i("diagnostics", "sent " +
                           std::to_string(sent.size()) + " queued report(s)");
}

// Diagnostics setup shared by both entries: log file, crash
// handlers, restore of the previous run's queue + crash marker.
// The persisted auto-send toggle (`prefs`, never null in either
// entry) is applied to the reporter BEFORE the crash marker is
// restored, so a user who turned auto-send off does not get a CRASH
// report captured at the next launch either. Returns the reporter
// (never null) and the report dir.
std::unique_ptr<lpoculus::DiagnosticsReporter> init_diagnostics(
    std::string* report_dir_out, lpoculus::DiagnosticsPrefs* prefs) {
    const std::string report_dir = lpoculus::default_report_dir();
    const std::string log_file = lpoculus::default_log_file();
    *report_dir_out = report_dir;
    lpoculus::ensure_report_dir(report_dir);
    lpoculus::LpLog::set_log_file(log_file);
    lpoculus::install_crash_handlers(report_dir);
#if defined(_WIN32)
    lpoculus::HttpPostFn http = &lpoculus::winhttp_post;
#else
    lpoculus::HttpPostFn http;  // no HTTP client in the console build
#endif
    auto reporter = std::make_unique<lpoculus::DiagnosticsReporter>(
        http, lpoculus::DiagnosticsReporter::kDefaultEndpoint,
        lpoculus::DiagnosticsReporter::kPlatform, kAppVersion);
    if (prefs) reporter->set_enabled(prefs->auto_send());
    reporter->restore_pending(lpoculus::load_pending_reports(report_dir));
    if (lpoculus::restore_crash_marker(report_dir, log_file, *reporter))
        lpoculus::LpLog::w("diagnostics",
                           "previous run crashed — CRASH report queued");
    if (reporter->pending_count() > 0)
        lpoculus::LpLog::i("diagnostics",
                           std::to_string(reporter->pending_count()) +
                               " queued report(s) restored");
    return reporter;
}

}  // namespace

#if defined(_WIN32)
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR command_line,
                    int) {
    const lpoculus::VrRunOptions options =
        lpoculus::parse_vr_run_args(
            command_line_args(command_line));
    if (options.help) {
        show_text_message_box(
            lpoculus::vr_run_usage_text(),
            L"Linkpoint Oculus \u2014 usage");
        return 0;
    }
    if (options.version) {
        show_text_message_box(
            lpoculus::vr_run_version_text(),
            L"Linkpoint Oculus \u2014 version");
        return 0;
    }
    std::string report_dir;
    lpoculus::DiagnosticsPrefs prefs(
        lpoculus::DiagnosticsPrefs::default_diagnostics_prefs_path());
    auto reporter = init_diagnostics(&report_dir, &prefs);
    // Mode line: startup_lines carries it for sustained and
    // argument-error runs; log it here for a plain probe run
    // so the log always names the chosen mode.
    if (!options.sustained && options.error.empty())
        lpoculus::LpLog::i(
            "startup",
            lpoculus::vr_run_options_summary(options));
    lpoculus::BaseBridge base;
    base.load("");
    lpoculus::XrSession session;
    const lpoculus::ProbeResult probe = lpoculus::probe_openxr_runtime();
    session.probe_runtime(probe);
    const std::string probe_text = probe_summary(probe, session);
    const std::string base_text = base_summary(base);
    const lpoculus::VulkanLoaderProbe loader =
        lpoculus::probe_vulkan_loader();
    for (const std::string& line : startup_lines(
             probe, session, base, loader, options))
        lpoculus::LpLog::i("startup", line);
    // Flush at launch on a background thread: a crashed run's queue
    // goes out first, without blocking the mirror window.
    lpoculus::DiagnosticsReporter* reporter_ptr = reporter.get();
    std::thread([report_dir, reporter_ptr] {
        flush_and_prune(report_dir, reporter_ptr);
    }).detach();
    return lpoculus::run_mirror_window(base, reporter_ptr, &prefs,
                                       probe_text, base_text);
}
#else
int main(int argc, char** argv) {
    const lpoculus::VrRunOptions options =
        lpoculus::parse_vr_run_args(
            argc > 1 ? std::vector<std::string>(argv + 1,
                                                argv + argc)
                     : std::vector<std::string>{});
    if (options.help) {
        std::printf("%s", lpoculus::vr_run_usage_text().c_str());
        return 0;
    }
    if (options.version) {
        std::printf("%s",
                    lpoculus::vr_run_version_text().c_str());
        return 0;
    }
    std::string report_dir;
    lpoculus::DiagnosticsPrefs prefs(
        lpoculus::DiagnosticsPrefs::default_diagnostics_prefs_path());
    auto reporter = init_diagnostics(&report_dir, &prefs);
    // Mode line: startup_lines carries it for sustained and
    // argument-error runs; log it here for a plain probe run
    // so the log always names the chosen mode.
    if (!options.sustained && options.error.empty())
        lpoculus::LpLog::i(
            "startup",
            lpoculus::vr_run_options_summary(options));
    lpoculus::BaseBridge base;
    base.load("");
    lpoculus::XrSession session;
    const lpoculus::ProbeResult probe = lpoculus::probe_openxr_runtime();
    session.probe_runtime(probe);
    const lpoculus::VulkanLoaderProbe loader =
        lpoculus::probe_vulkan_loader();
    const std::vector<std::string> lines = startup_lines(
        probe, session, base, loader, options);
    for (const std::string& line : lines) {
        lpoculus::LpLog::i("startup", line);
        std::printf("%s\n", line.c_str());
    }
    // Console build: no HTTP client, so this keeps everything
    // queued (and prints the count) instead of pretending to send.
    flush_and_prune(report_dir, reporter.get());
    std::printf("diagnostics: %zu queued report(s) in %s\n",
                reporter->pending_count(), report_dir.c_str());
    return 0;
}
#endif
