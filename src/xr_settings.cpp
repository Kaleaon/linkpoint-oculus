// xr_settings.cpp — persisted comfort settings (see xr_settings.h).
// Platform-independent; the file store is plain text, one
// "key=value" line per setting, in the DiagnosticsPrefs style.
#include "linkpoint_oculus/xr_settings.h"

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
// drops trailing zeros (1.7 stays "1.7", 45 stays "45").
std::string format_double(double value) {
    std::ostringstream out;
    out << std::setprecision(17) << value;
    return out.str();
}

// Parse a double strictly: the whole value must be one number,
// and it must be finite. std::stod alone would accept "1.7junk"
// (stops at the junk) and "nan"/"inf" — both are refused here.
// The ComfortSettings setters then apply their own range check,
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

ComfortSettingsStore::ComfortSettingsStore(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

bool ComfortSettingsStore::set_turn_mode(TurnMode mode) {
    if (!settings_.set_turn_mode(mode)) return false;
    save();  // write-through: a crash right after changing a
             // setting must still leave the new choice on disk
    return true;
}

bool ComfortSettingsStore::set_snap_turn_angle_deg(double angle_deg) {
    if (!settings_.set_snap_turn_angle_deg(angle_deg)) return false;
    save();
    return true;
}

bool ComfortSettingsStore::set_locomotion_mode(LocomotionMode mode) {
    if (!settings_.set_locomotion_mode(mode)) return false;
    save();
    return true;
}

bool ComfortSettingsStore::set_seated(bool seated) {
    if (!settings_.set_seated(seated)) return false;
    save();
    return true;
}

bool ComfortSettingsStore::set_standing_eye_height_m(double height_m) {
    if (!settings_.set_standing_eye_height_m(height_m)) return false;
    save();
    return true;
}

bool ComfortSettingsStore::set_seated_eye_height_m(double height_m) {
    if (!settings_.set_seated_eye_height_m(height_m)) return false;
    save();
    return true;
}

bool ComfortSettingsStore::set_walk_speed_m_s(double speed_m_s) {
    if (!settings_.set_walk_speed_m_s(speed_m_s)) return false;
    save();
    return true;
}

bool ComfortSettingsStore::set_vignette_strength(double strength) {
    if (!settings_.set_vignette_strength(strength)) return false;
    save();
    return true;
}

void ComfortSettingsStore::reset() {
    settings_.reset();
    save();
}

bool ComfortSettingsStore::save() {
    if (file_path_.empty()) return false;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;  // a failed write keeps the in-memory state
    const ComfortSettingsValues& v = settings_.values();
    out << "turn_mode=" << turn_mode_name(v.turn_mode) << "\n";
    out << "snap_turn_angle_deg=" << format_double(v.snap_turn_angle_deg)
        << "\n";
    out << "locomotion_mode=" << locomotion_mode_name(v.locomotion_mode)
        << "\n";
    out << "seated=" << (v.seated ? "1" : "0") << "\n";
    out << "standing_eye_height_m="
        << format_double(v.standing_eye_height_m) << "\n";
    out << "seated_eye_height_m=" << format_double(v.seated_eye_height_m)
        << "\n";
    out << "walk_speed_m_s=" << format_double(v.walk_speed_m_s) << "\n";
    out << "vignette_strength=" << format_double(v.vignette_strength)
        << "\n";
    return static_cast<bool>(out);
}

std::string ComfortSettingsStore::default_comfort_settings_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "comfort_settings.txt")
            .string();
    }
    return "comfort_settings.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "comfort_settings.txt")
            .string();
    }
    return "comfort_settings.txt";
#endif
}

void ComfortSettingsStore::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts on the defaults — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        // Every value goes through the ComfortSettings setters,
        // so the file can never smuggle in a value the setters
        // would refuse. A refused line leaves that setting as it
        // was (the default on first load, or the earlier valid
        // line's value when a key repeats).
        if (key == "turn_mode") {
            if (value == "snap") {
                settings_.set_turn_mode(TurnMode::kSnap);
            } else if (value == "smooth") {
                settings_.set_turn_mode(TurnMode::kSmooth);
            }
        } else if (key == "snap_turn_angle_deg") {
            double parsed = 0.0;
            if (parse_double(value, &parsed)) {
                settings_.set_snap_turn_angle_deg(parsed);
            }
        } else if (key == "locomotion_mode") {
            if (value == "smooth") {
                settings_.set_locomotion_mode(LocomotionMode::kSmooth);
            } else if (value == "teleport") {
                settings_.set_locomotion_mode(LocomotionMode::kTeleport);
            }
        } else if (key == "seated") {
            // Only the exact values count — "yes", "1 " with a
            // trailing space, and "" are junk, as in prefs.
            if (value == "0") settings_.set_seated(false);
            if (value == "1") settings_.set_seated(true);
        } else if (key == "standing_eye_height_m") {
            double parsed = 0.0;
            if (parse_double(value, &parsed)) {
                settings_.set_standing_eye_height_m(parsed);
            }
        } else if (key == "seated_eye_height_m") {
            double parsed = 0.0;
            if (parse_double(value, &parsed)) {
                settings_.set_seated_eye_height_m(parsed);
            }
        } else if (key == "walk_speed_m_s") {
            double parsed = 0.0;
            if (parse_double(value, &parsed)) {
                settings_.set_walk_speed_m_s(parsed);
            }
        } else if (key == "vignette_strength") {
            double parsed = 0.0;
            if (parse_double(value, &parsed)) {
                settings_.set_vignette_strength(parsed);
            }
        }
        // Unknown keys are ignored.
    }
}

}  // namespace lpoculus
