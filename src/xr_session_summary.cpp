// xr_session_summary.cpp — M10 session summary (see the header).
#include "linkpoint_oculus/xr_session_summary.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

bool SessionSummary::note_message(bool from_self) {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return false;
    }
    if (from_self) {
        ++messages_sent_;
    } else {
        ++messages_received_;
    }
    return true;
}

bool SessionSummary::note_gesture(GestureKind kind) {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return false;
    }
    GestureInfo info;
    if (!gesture_info(kind, &info)) {
        last_error_ = "session summary: invalid gesture";
        return false;
    }
    ++gestures_played_;
    return true;
}

bool SessionSummary::note_teleport() {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return false;
    }
    ++teleports_;
    return true;
}

bool SessionSummary::reset() {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return false;
    }
    messages_sent_ = 0;
    messages_received_ = 0;
    gestures_played_ = 0;
    teleports_ = 0;
    return true;
}

std::string SessionSummary::time_line(double now_s) const {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return "";
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "session summary: invalid time";
        return "";
    }
    char buf[128];
    std::snprintf(buf, sizeof(buf), "In-world: %s (total %s)",
                  SessionClock::format_duration(
                      clock_->elapsed_s(now_s)).c_str(),
                  SessionClock::format_duration(
                      clock_->total_play_s(now_s)).c_str());
    return std::string(buf);
}

std::string SessionSummary::messages_line() const {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return "";
    }
    char buf[128];
    std::snprintf(buf, sizeof(buf), "Messages: %llu sent, %llu received",
                  static_cast<unsigned long long>(messages_sent_),
                  static_cast<unsigned long long>(messages_received_));
    return std::string(buf);
}

std::string SessionSummary::gestures_line() const {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return "";
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Gestures played: %llu",
                  static_cast<unsigned long long>(gestures_played_));
    return std::string(buf);
}

std::string SessionSummary::teleports_line() const {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return "";
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Teleports: %llu",
                  static_cast<unsigned long long>(teleports_));
    return std::string(buf);
}

std::string SessionSummary::block(double now_s) const {
    if (!valid_) {
        last_error_ = "session summary: invalid summary";
        return "session summary: invalid";
    }
    const std::string time = time_line(now_s);
    if (time.empty()) {
        return "";
    }
    return "Session summary\n" + time + "\n" + messages_line() +
           "\n" + gestures_line() + "\n" + teleports_line();
}

}  // namespace lpoculus
