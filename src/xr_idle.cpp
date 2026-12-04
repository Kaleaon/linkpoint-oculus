// xr_idle.cpp — M6 idle / auto-away (logic half).
//
// The timer is two times: the last noted activity and the
// latest time any call has seen (the backwards-clock floor).
// Every mutating call validates the clock first, then the
// config, so a refused call changes nothing. See the header
// for the contract.
#include "linkpoint_oculus/xr_idle.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

bool valid_idle_config(const IdleConfig& cfg) {
    return std::isfinite(cfg.away_after_s) &&
           cfg.away_after_s >= IdleTracker::kMinAwayAfterS &&
           cfg.away_after_s <= IdleTracker::kMaxAwayAfterS;
}

bool IdleTracker::valid_now(double now_s) const {
    if (!std::isfinite(now_s)) {
        last_error_ = "idle time must be finite";
        return false;
    }
    if (now_s < 0.0) {
        last_error_ = "idle time must not be negative";
        return false;
    }
    if (now_s < last_seen_s_) {
        last_error_ = "idle time moved backwards";
        return false;
    }
    return true;
}

bool IdleTracker::note_activity(double now_s) {
    events_.clear();
    if (!valid_now(now_s)) return false;
    if (!valid_idle_config(config_)) {
        last_error_ = "invalid idle config";
        return false;
    }
    const double idle_before = now_s - last_activity_s_;
    const bool was_away = is_away();
    last_seen_s_ = now_s;
    last_activity_s_ = now_s;
    ++activity_count_;
    if (was_away) {
        state_ = IdleState::kActive;
        events_.push_back(IdleEvent{IdleEventKind::kReturned, idle_before});
    }
    return true;
}

bool IdleTracker::update(double now_s) {
    events_.clear();
    if (!valid_now(now_s)) return false;
    if (!valid_idle_config(config_)) {
        last_error_ = "invalid idle config";
        return false;
    }
    last_seen_s_ = now_s;
    ++update_count_;
    if (state_ == IdleState::kActive &&
        (now_s - last_activity_s_) > config_.away_after_s) {
        state_ = IdleState::kAway;
        ++away_count_;
        events_.push_back(
            IdleEvent{IdleEventKind::kWentAway, now_s - last_activity_s_});
    }
    return true;
}

bool IdleTracker::set_away_after_s(double seconds) {
    if (!std::isfinite(seconds)) {
        last_error_ = "away threshold must be finite";
        return false;
    }
    if (seconds < kMinAwayAfterS || seconds > kMaxAwayAfterS) {
        last_error_ = "away threshold outside [30, 3600] s";
        return false;
    }
    config_.away_after_s = seconds;
    return true;
}

bool IdleTracker::reset(double now_s) {
    events_.clear();
    if (!valid_now(now_s)) return false;
    if (!valid_idle_config(config_)) {
        last_error_ = "invalid idle config";
        return false;
    }
    last_seen_s_ = now_s;
    last_activity_s_ = now_s;
    state_ = IdleState::kActive;
    activity_count_ = 0;
    update_count_ = 0;
    away_count_ = 0;
    events_.push_back(IdleEvent{IdleEventKind::kReset, 0.0});
    return true;
}

double IdleTracker::idle_seconds(double now_s) const {
    if (!std::isfinite(now_s) || now_s < last_activity_s_) return 0.0;
    return now_s - last_activity_s_;
}

std::string IdleTracker::status_line(double now_s) const {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s, idle %lld s",
                  state_name(state_),
                  static_cast<long long>(idle_seconds(now_s)));
    return std::string(buf);
}

const char* IdleTracker::state_name(IdleState state) {
    switch (state) {
        case IdleState::kActive: return "active";
        case IdleState::kAway: return "away";
    }
    return "unknown";
}

const char* IdleTracker::event_name(IdleEventKind kind) {
    switch (kind) {
        case IdleEventKind::kWentAway: return "went_away";
        case IdleEventKind::kReturned: return "returned";
        case IdleEventKind::kReset: return "reset";
    }
    return "unknown";
}

}  // namespace lpoculus
