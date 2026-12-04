// mirror_window.h — the desktop mirror window (Windows only).
//
// The mirror window is where login happens: credentials are typed
// on the desktop (never with a VR laser pointer), the XR probe
// result and session state are shown as plain text, and a mono copy
// of the left-eye view will be presented here in M2. It is a plain
// Win32 window on purpose for M1 — no WinUI dependency until the
// design question in docs/SCOPE.md is decided by Joe.
#pragma once

#if defined(_WIN32)

#include <string>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/diagnostics.h"
#include "linkpoint_oculus/diagnostics_prefs.h"

namespace lpoculus {

// Runs the mirror window message loop. `base` is the (possibly
// unloaded) linkpoint-base bridge: the Log in button drives it
// through a LoginController on a worker thread, so the UI never
// blocks on a grid login. The Log in button stays disabled until
// the Terms of Service box is ticked for the selected grid (the
// acceptance is persisted per grid; the controller refuses a login
// that asserts none). `reporter` is the diagnostics reporter
// (never null): the "Send bug report" button captures a MANUAL
// report through it, a successful login flushes the queue through
// it, and the auto-send checkbox toggles it. `prefs` is the
// persisted auto-send toggle (never null from wWinMain): the
// checkbox reflects it at startup and every click saves through
// it, so the choice survives restarts. `probe_summary` and
// `base_summary` are shown in the status area at startup (e.g. "No
// XR runtime found on this device", "linkpoint-base: not linked").
// Returns the process exit code.
int run_mirror_window(BaseBridge& base, DiagnosticsReporter* reporter,
                      DiagnosticsPrefs* prefs,
                      const std::string& probe_summary,
                      const std::string& base_summary);

}  // namespace lpoculus

#endif  // _WIN32
