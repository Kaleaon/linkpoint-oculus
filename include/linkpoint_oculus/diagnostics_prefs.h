// diagnostics_prefs.h — persistence for the diagnostics auto-send
// toggle in linkpoint-oculus (M1 follow-up, Dec 3, 2026).
//
// The mirror window's "Send bug reports automatically" checkbox used
// to live in memory only: unchecking it lasted until the viewer
// closed, and the next launch silently re-enabled auto-send. This
// module persists the choice across runs, in the same plain-text,
// per-user app-data style as TosAcceptance:
//
//   * File: diagnostics_prefs.txt, one "auto_send=1|0" line, in the
//     per-user app-data dir:
//       Windows: %LOCALAPPDATA%\Linkpoint\diagnostics_prefs.txt
//       Linux console build: ~/.local/share/linkpoint/diagnostics_prefs.txt
//     (same parent as the diagnostics bug-reports/ dir and the ToS
//     file). No secrets ever live in it — one boolean.
//   * Default ON (Joe's order: automatic bug reports are on unless
//     the user turns them off). A missing file starts ON; malformed
//     lines and unknown keys are ignored, never trusted to turn
//     anything off — only the exact line "auto_send=0" disables.
//   * Write-through: set_auto_send() saves immediately, so a crash
//     right after unchecking still leaves the OFF choice on disk.
//
// The toggle's meaning is unchanged: DiagnosticsReporter::enabled()
// gates capture() (off queues nothing). main() applies the
// persisted value to the reporter at startup — before the crash
// marker is restored — so a user who turned auto-send off does not
// get a CRASH report captured at the next launch either. The
// mirror window reflects the persisted value in its checkbox and
// saves on every click.
#pragma once

#include <string>

namespace lpoculus {

class DiagnosticsPrefs {
public:
    // `file_path` is where the toggle is persisted; "" means
    // in-memory only (no file is read or written). A missing file
    // starts with auto-send ON.
    explicit DiagnosticsPrefs(std::string file_path = "");
    ~DiagnosticsPrefs() = default;
    DiagnosticsPrefs(const DiagnosticsPrefs&) = delete;
    DiagnosticsPrefs& operator=(const DiagnosticsPrefs&) = delete;

    // "Send bug reports automatically" — default ON (Joe's order).
    bool auto_send() const { return auto_send_; }
    void set_auto_send(bool enabled);

    const std::string& file_path() const { return file_path_; }

    // Default persistence path (see the header comment).
    static std::string default_diagnostics_prefs_path();

private:
    void load();
    void save();

    std::string file_path_;
    bool auto_send_ = true;
};

}  // namespace lpoculus
