// xr_nametag_store.cpp — persisted name-tag options (see
// xr_nametag_store.h). Platform-independent; the file store
// is plain text, one "key=value" line per setting, in the
// ComfortSettingsStore style.
#include "linkpoint_oculus/xr_nametag_store.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace lpoculus {

namespace {

// Format a double for the file: 17 significant digits, so a
// save / load round-trip is exact. Default float formatting
// drops trailing zeros (32 stays "32", 16.5 stays "16.5").
std::string format_double(double value) {
    std::ostringstream out;
    out << std::setprecision(17) << value;
    return out.str();
}

// Parse a double strictly: the whole value must be one number,
// and it must be finite. std::stod alone would accept "16junk"
// (stops at the junk) and "nan"/"inf" — both are refused here.
// The NameTagOptions setters then apply their own range check,
// so a parsed-but-out-of-range value still never lands.
bool parse_double(const std::string& text, double* value) {
    if (text.empty()) return false;
    try {
        std::size_t used = 0;
        const double parsed = std::stod(text, &used);
        if (used != text.size()) return false;
        if (!std::isfinite(parsed)) return false;
        *value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

}  // namespace

NameTagOptionsStore::NameTagOptionsStore(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

bool NameTagOptionsStore::set_show_tags(bool show) {
    if (!options_.set_show_tags(show)) return false;
    save();  // write-through: a crash right after changing a
             // setting must still leave the new choice on disk
    return true;
}

bool NameTagOptionsStore::set_max_distance_m(double distance_m) {
    if (!options_.set_max_distance_m(distance_m)) return false;
    save();
    return true;
}

bool NameTagOptionsStore::set_speaking_highlight(bool highlight) {
    if (!options_.set_speaking_highlight(highlight)) return false;
    save();
    return true;
}

void NameTagOptionsStore::reset() {
    options_.reset();
    save();
}

bool NameTagOptionsStore::save() {
    if (file_path_.empty()) return false;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;  // a failed write keeps the in-memory state
    const NameTagOptionsValues& v = options_.values();
    out << "show_tags=" << (v.show_tags ? "1" : "0") << "\n";
    out << "max_distance_m=" << format_double(v.max_distance_m) << "\n";
    out << "speaking_highlight=" << (v.speaking_highlight ? "1" : "0")
        << "\n";
    return static_cast<bool>(out);
}

std::string NameTagOptionsStore::default_nametag_options_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "nametag_options.txt")
            .string();
    }
    return "nametag_options.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "nametag_options.txt")
            .string();
    }
    return "nametag_options.txt";
#endif
}

void NameTagOptionsStore::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts on the defaults — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        // Every value goes through the NameTagOptions setters,
        // so the file can never smuggle in a value the setters
        // would refuse. A refused line leaves that setting as it
        // was (the default on first load, or the earlier valid
        // line's value when a key repeats).
        if (key == "show_tags") {
            // Only the exact values count — "yes", "1 " with a
            // trailing space, and "" are junk, as in prefs.
            if (value == "0") options_.set_show_tags(false);
            if (value == "1") options_.set_show_tags(true);
        } else if (key == "max_distance_m") {
            double parsed = 0.0;
            if (parse_double(value, &parsed)) {
                options_.set_max_distance_m(parsed);
            }
        } else if (key == "speaking_highlight") {
            if (value == "0") options_.set_speaking_highlight(false);
            if (value == "1") options_.set_speaking_highlight(true);
        }
        // Unknown keys are ignored.
    }
}

}  // namespace lpoculus
