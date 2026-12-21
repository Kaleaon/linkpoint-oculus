// tos_acceptance.cpp — ToS acceptance + critical-message record
// (see tos_acceptance.h). Platform-independent; the file store is
// plain text, one "gridkey=1" line per accepted grid.
#include "linkpoint_oculus/tos_acceptance.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "linkpoint_oculus/base_bridge.h"  // kGridAgni / kGridAditi

namespace lpoculus {

const char* terms_url(const char* grid_key) {
    if (grid_key == nullptr) return "";
    if (std::strcmp(grid_key, kGridAgni) == 0 ||
        std::strcmp(grid_key, kGridAditi) == 0) {
        return kSlTermsUrl;
    }
    return "";
}

std::string terms_url_for(const BaseBridge& bridge,
                          const char* grid_key) {
    std::string url;
    if (bridge.grid_terms_url(grid_key, &url) ==
        BaseBridge::Status::kOk) {
        return url;  // base answer wins, "" included
    }
    return terms_url(grid_key);  // older DLL: local table
}

TosAcceptance::TosAcceptance(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

bool TosAcceptance::tos_accepted(const char* grid_key) const {
    if (is_blank(grid_key)) return false;
    const auto it = accepted_.find(grid_key);
    return it != accepted_.end() && it->second;
}

void TosAcceptance::set_tos_accepted(const char* grid_key, bool accepted) {
    if (is_blank(grid_key)) return;  // a blank key is never stored
    if (accepted) {
        accepted_[grid_key] = true;
    } else {
        accepted_.erase(grid_key);
    }
    save();
}

bool TosAcceptance::critical_shown(const char* grid_key) const {
    if (is_blank(grid_key)) return false;
    return critical_shown_.find(grid_key) != critical_shown_.end();
}

void TosAcceptance::mark_critical_shown(const char* grid_key) {
    if (is_blank(grid_key)) return;
    critical_shown_.insert(grid_key);
}

void TosAcceptance::reset_session() { critical_shown_.clear(); }

std::string TosAcceptance::default_tos_accepted_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "tos_accepted.txt")
            .string();
    }
    return "tos_accepted.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "tos_accepted.txt")
            .string();
    }
    return "tos_accepted.txt";
#endif
}

void TosAcceptance::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts empty — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (value == "1") accepted_[key] = true;
        // Any other value ("0", "yes", junk) means not accepted;
        // the line is dropped, never trusted.
    }
}

void TosAcceptance::save() {
    if (file_path_.empty()) return;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return;  // a failed write keeps the in-memory state
    for (const auto& kv : accepted_) {
        if (kv.second) out << kv.first << "=1\n";
    }
}

}  // namespace lpoculus
