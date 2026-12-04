// xr_session_clock.cpp — M8 session clock / play-time (logic
// half). The clock is two times plus a running flag: the
// session start, the latest time any call has seen (the
// backwards-clock floor), and the accumulated play-time the
// finished sessions built up. Every mutating call validates
// the clock first, then its own precondition, so a refused
// call changes nothing. See the header for the contract.
#include "linkpoint_oculus/xr_session_clock.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace lpoculus {

namespace {

// Format a double for the file: 17 significant digits, so a
// save / load round-trip is exact. Default float formatting
// drops trailing zeros (5025.5 stays "5025.5", 3600 stays
// "3600").
std::string format_double(double value) {
    std::ostringstream out;
    out << std::setprecision(17) << value;
    return out.str();
}

// Parse a double strictly: the whole value must be one
// number, and it must be finite. std::stod alone would accept
// "1.5junk" (stops at the junk) and "nan"/"inf" — both are
// refused here. The callers then apply their own range check,
// so a parsed-but-negative value still never lands.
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

bool SessionClock::valid_now(double now_s) const {
    if (!std::isfinite(now_s)) {
        last_error_ = "session time must be finite";
        return false;
    }
    if (now_s < 0.0) {
        last_error_ = "session time must not be negative";
        return false;
    }
    if (now_s < last_seen_s_) {
        last_error_ = "session time moved backwards";
        return false;
    }
    return true;
}

bool SessionClock::start(double now_s) {
    events_.clear();
    if (!valid_now(now_s)) return false;
    if (running_) {
        last_error_ = "session already started";
        return false;
    }
    last_seen_s_ = now_s;
    start_s_ = now_s;
    running_ = true;
    ++session_count_;
    events_.push_back(
        SessionClockEvent{SessionClockEventKind::kStarted, 0.0});
    return true;
}

bool SessionClock::stop(double now_s) {
    events_.clear();
    if (!valid_now(now_s)) return false;
    if (!running_) {
        last_error_ = "no session running";
        return false;
    }
    last_seen_s_ = now_s;
    const double elapsed = now_s - start_s_;
    last_session_s_ = elapsed;
    accumulated_s_ += elapsed;
    running_ = false;
    events_.push_back(
        SessionClockEvent{SessionClockEventKind::kStopped, elapsed});
    return true;
}

bool SessionClock::reset(double now_s) {
    events_.clear();
    if (!valid_now(now_s)) return false;
    last_seen_s_ = now_s;
    running_ = false;
    start_s_ = 0.0;
    last_session_s_ = 0.0;
    accumulated_s_ = 0.0;
    session_count_ = 0;
    events_.push_back(
        SessionClockEvent{SessionClockEventKind::kReset, 0.0});
    return true;
}

bool SessionClock::set_total_play_s(double seconds) {
    if (!std::isfinite(seconds)) {
        last_error_ = "total play-time must be finite";
        return false;
    }
    if (seconds < 0.0) {
        last_error_ = "total play-time must not be negative";
        return false;
    }
    accumulated_s_ = seconds;
    return true;
}

double SessionClock::elapsed_s(double now_s) const {
    if (!std::isfinite(now_s)) return 0.0;
    if (running_) {
        if (now_s < start_s_) return 0.0;
        return now_s - start_s_;
    }
    return last_session_s_;
}

double SessionClock::total_play_s(double now_s) const {
    if (!std::isfinite(now_s) || now_s < last_seen_s_) {
        return accumulated_s_;
    }
    if (running_) return accumulated_s_ + (now_s - start_s_);
    return accumulated_s_;
}

std::string SessionClock::format_duration(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) return "—";
    // Whole seconds only, truncated: a session that lasted
    // 7.9 s has been in-world for 7 whole seconds, not 8.
    const long long whole = static_cast<long long>(seconds);
    const long long hours = whole / 3600;
    const long long minutes = (whole % 3600) / 60;
    const long long secs = whole % 60;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld", hours, minutes,
                  secs);
    return std::string(buf);
}

std::string SessionClock::status_line(double now_s) const {
    return "in-world " + format_duration(elapsed_s(now_s)) +
           ", total " + format_duration(total_play_s(now_s));
}

std::string SessionClock::in_world_line(double now_s) const {
    return "In-world: " + format_duration(elapsed_s(now_s));
}

std::string SessionClock::total_line(double now_s) const {
    return "Total play-time: " + format_duration(total_play_s(now_s));
}

const char* SessionClock::event_name(SessionClockEventKind kind) {
    switch (kind) {
        case SessionClockEventKind::kStarted: return "started";
        case SessionClockEventKind::kStopped: return "stopped";
        case SessionClockEventKind::kReset: return "reset";
    }
    return "unknown";
}

PlayTimeStore::PlayTimeStore(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

bool PlayTimeStore::set_total_s(double seconds) {
    if (!std::isfinite(seconds)) return false;
    if (seconds < 0.0) return false;
    total_s_ = seconds;
    save();  // write-through: a crash right after setting the
             // total must still leave the new number on disk
    return true;
}

bool PlayTimeStore::add_session_s(double seconds) {
    if (!std::isfinite(seconds)) return false;
    if (seconds < 0.0) return false;
    total_s_ += seconds;
    save();
    return true;
}

bool PlayTimeStore::save() {
    if (file_path_.empty()) return false;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;  // a failed write keeps the in-memory state
    out << "total_s=" << format_double(total_s_) << "\n";
    return static_cast<bool>(out);
}

std::string PlayTimeStore::default_play_time_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "play_time.txt")
            .string();
    }
    return "play_time.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "play_time.txt")
            .string();
    }
    return "play_time.txt";
#endif
}

void PlayTimeStore::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts at 0.0 — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (key == "total_s") {
            double parsed = 0.0;
            // A negative or junk value leaves the stored total
            // as it was (0.0 on first load, or the earlier valid
            // line's value when the key repeats). A later valid
            // line wins over an earlier one.
            if (parse_double(value, &parsed) && parsed >= 0.0) {
                total_s_ = parsed;
            }
        }
        // Unknown keys are ignored.
    }
}

}  // namespace lpoculus
