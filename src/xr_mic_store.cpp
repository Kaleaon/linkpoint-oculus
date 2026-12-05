// xr_mic_store.cpp — persisted mic state (see
// xr_mic_store.h). Platform-independent; the file store
// is plain text, one "key=value" line per setting, in
// the ComfortSettingsStore style.
#include "linkpoint_oculus/xr_mic_store.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace lpoculus {

MicStateStore::MicStateStore(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

bool MicStateStore::set_muted(bool muted) {
    muted_ = muted;
    save();  // write-through: a crash right after muting
             // must still leave the new choice on disk
    return true;
}

bool MicStateStore::set_mode(MicMode mode) {
    // The gate: only the two real modes persist. A cast
    // int from a bad file line or a bad caller never
    // lands — the values stay as they were and the file
    // is not rewritten.
    if (mode != MicMode::kOpen && mode != MicMode::kPushToTalk) {
        return false;
    }
    mode_ = mode;
    save();
    return true;
}

bool MicStateStore::save() {
    if (file_path_.empty()) return false;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;  // a failed write keeps the in-memory state
    out << "muted=" << (muted_ ? "1" : "0") << "\n";
    out << "mode=" << (mode_ == MicMode::kPushToTalk ? "push-to-talk" : "open")
        << "\n";
    return static_cast<bool>(out);
}

std::string MicStateStore::default_mic_state_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "mic_state.txt")
            .string();
    }
    return "mic_state.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "mic_state.txt")
            .string();
    }
    return "mic_state.txt";
#endif
}

void MicStateStore::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts on the defaults — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        // Every value is gated the way the MicState
        // setters gate it, so the file can never smuggle
        // in a value the setters would refuse. A refused
        // line leaves that setting as it was (the default
        // on first load, or the earlier valid line's value
        // when a key repeats).
        if (key == "muted") {
            // Only the exact values count — "yes", "1 "
            // with a trailing space, and "" are junk, as
            // in prefs.
            if (value == "0") muted_ = false;
            if (value == "1") muted_ = true;
        } else if (key == "mode") {
            if (value == "open") mode_ = MicMode::kOpen;
            if (value == "push-to-talk") mode_ = MicMode::kPushToTalk;
        }
        // Unknown keys are ignored.
    }
}

}  // namespace lpoculus
