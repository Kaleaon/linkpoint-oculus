// xr_gesture.cpp — M9 gestures / emotes (see xr_gesture.h).
#include "linkpoint_oculus/xr_gesture.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {

// The gesture table, in display order: name, looping, default
// duration in seconds (-1 for looping gestures, which have no
// defined end). Durations are the shell's defaults for how
// long a one-shot emote reads — the core animation path may
// report its own lengths when it lands.
const GestureInfo kGestureTable[] = {
    {GestureKind::kWave, "wave", true, -1.0},
    {GestureKind::kNod, "nod", false, 1.5},
    {GestureKind::kPoint, "point", true, -1.0},
    {GestureKind::kShrug, "shrug", false, 1.2},
    {GestureKind::kBow, "bow", false, 2.0},
    {GestureKind::kClap, "clap", true, -1.0},
    {GestureKind::kLaugh, "laugh", false, 2.5},
    {GestureKind::kDance, "dance", true, -1.0},
};

constexpr std::size_t kGestureCount =
    sizeof(kGestureTable) / sizeof(kGestureTable[0]);

}  // namespace

std::vector<GestureKind> all_gestures() {
    std::vector<GestureKind> kinds;
    kinds.reserve(kGestureCount);
    for (const GestureInfo& info : kGestureTable) {
        kinds.push_back(info.kind);
    }
    return kinds;
}

const char* gesture_name(GestureKind kind) {
    GestureInfo info;
    if (!gesture_info(kind, &info)) {
        return "";
    }
    return info.name;
}

bool gesture_info(GestureKind kind, GestureInfo* out) {
    if (out == nullptr) {
        return false;
    }
    for (const GestureInfo& info : kGestureTable) {
        if (info.kind == kind) {
            *out = info;
            return true;
        }
    }
    return false;
}

bool gesture_from_name(const std::string& name, GestureKind* out) {
    if (out == nullptr) {
        return false;
    }
    for (const GestureInfo& info : kGestureTable) {
        if (name == info.name) {
            *out = info.kind;
            return true;
        }
    }
    return false;
}

const char* GesturePlayer::event_name(GestureEventKind kind) {
    switch (kind) {
        case GestureEventKind::kStarted:
            return "started";
        case GestureEventKind::kStopped:
            return "stopped";
        case GestureEventKind::kFinished:
            return "finished";
    }
    return "unknown";
}

bool GesturePlayer::start(GestureKind kind, double now_s) {
    events_.clear();
    GestureInfo info;
    if (!gesture_info(kind, &info)) {
        last_error_ = "unknown gesture";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    if (playing_) {
        // The old gesture stops first, so the avatar never
        // plays two emotes at once.
        events_.push_back(
            GestureEvent{GestureEventKind::kStopped, current_, now_s});
    }
    current_ = kind;
    start_s_ = now_s;
    last_now_s_ = now_s;
    has_clock_ = true;
    playing_ = true;
    events_.push_back(
        GestureEvent{GestureEventKind::kStarted, kind, now_s});
    return true;
}

bool GesturePlayer::stop(double now_s) {
    events_.clear();
    if (!playing_) {
        last_error_ = "no gesture playing";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    const GestureKind stopped = current_;
    playing_ = false;
    current_ = GestureKind::kInvalid;
    last_now_s_ = now_s;
    events_.push_back(
        GestureEvent{GestureEventKind::kStopped, stopped, now_s});
    return true;
}

bool GesturePlayer::tick(double now_s) {
    events_.clear();
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    last_now_s_ = now_s;
    has_clock_ = true;
    if (!playing_) {
        return true;
    }
    GestureInfo info;
    if (!gesture_info(current_, &info)) {
        // Unreachable: start() only admits table gestures.
        last_error_ = "unknown gesture";
        return false;
    }
    if (info.looping) {
        return true;
    }
    // One-shot: the expiry boundary is inclusive, like the
    // chat bubble lifetime — a tick at exactly start +
    // duration finishes the gesture.
    const double end_s = start_s_ + info.default_duration_s;
    if (now_s >= end_s) {
        const GestureKind finished = current_;
        playing_ = false;
        current_ = GestureKind::kInvalid;
        events_.push_back(
            GestureEvent{GestureEventKind::kFinished, finished, end_s});
    }
    return true;
}

double GesturePlayer::elapsed(double now_s) const {
    if (!playing_) {
        return -1.0;
    }
    if (!std::isfinite(now_s) || now_s < start_s_) {
        return 0.0;
    }
    return now_s - start_s_;
}

double GesturePlayer::progress(double now_s) const {
    if (!playing_) {
        return -1.0;
    }
    GestureInfo info;
    if (!gesture_info(current_, &info) || info.looping) {
        return -1.0;
    }
    const double elapsed_s = elapsed(now_s);
    if (elapsed_s <= 0.0) {
        return 0.0;
    }
    const double progress = elapsed_s / info.default_duration_s;
    return progress > 1.0 ? 1.0 : progress;
}

std::string GesturePlayer::summary_line(double now_s) const {
    if (!playing_) {
        return "Gesture: none";
    }
    GestureInfo info;
    if (!gesture_info(current_, &info)) {
        return "Gesture: none";
    }
    char buffer[128];
    if (info.looping) {
        std::snprintf(buffer, sizeof(buffer), "Gesture: %s (looping, %.1f s)",
                      info.name, elapsed(now_s));
    } else {
        std::snprintf(buffer, sizeof(buffer), "Gesture: %s (%.1f / %.1f s)",
                      info.name, elapsed(now_s), info.default_duration_s);
    }
    return buffer;
}

}  // namespace lpoculus
