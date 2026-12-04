// diagnostics_prefs.cpp — persisted auto-send toggle (see
// diagnostics_prefs.h). Platform-independent; the file store is
// plain text, one "auto_send=1|0" line.
#include "linkpoint_oculus/diagnostics_prefs.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace lpoculus {

DiagnosticsPrefs::DiagnosticsPrefs(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

void DiagnosticsPrefs::set_auto_send(bool enabled) {
    auto_send_ = enabled;
    save();  // write-through: a crash right after unchecking must
             // still leave the OFF choice on disk
}

std::string DiagnosticsPrefs::default_diagnostics_prefs_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "diagnostics_prefs.txt")
            .string();
    }
    return "diagnostics_prefs.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "diagnostics_prefs.txt")
            .string();
    }
    return "diagnostics_prefs.txt";
#endif
}

void DiagnosticsPrefs::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts ON (Joe's order) — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (key != "auto_send") continue;  // unknown keys ignored
        // Only the exact values count: "0" disables, "1" enables,
        // anything else ("yes", "0 " with a trailing space, "") is
        // junk and leaves the current value alone — a malformed
        // line must never silently flip the toggle.
        if (value == "0") auto_send_ = false;
        if (value == "1") auto_send_ = true;
    }
}

void DiagnosticsPrefs::save() {
    if (file_path_.empty()) return;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return;  // a failed write keeps the in-memory state
    out << "auto_send=" << (auto_send_ ? "1" : "0") << "\n";
}

}  // namespace lpoculus
