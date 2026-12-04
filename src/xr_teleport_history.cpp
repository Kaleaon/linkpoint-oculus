// xr_teleport_history.cpp — M8 teleport history (see
// xr_teleport_history.h).
#include "linkpoint_oculus/xr_teleport_history.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The rig's own normalisation (xr_rig.cpp): fmod into
// [0, 360), with -0.0 landing on 0.0.
double normalise_yaw(double yaw_degrees) {
    double yaw = std::fmod(yaw_degrees, 360.0);
    if (yaw < 0.0) yaw += 360.0;
    if (yaw == 0.0) yaw = 0.0;
    return yaw;
}

bool same_position(const HistoryPosition& a, const HistoryPosition& b) {
    return a.feet[0] == b.feet[0] && a.feet[1] == b.feet[1] &&
           a.feet[2] == b.feet[2] && a.yaw_degrees == b.yaw_degrees;
}
}  // namespace

bool valid_teleport_history_config(const TeleportHistoryConfig& cfg) {
    return cfg.max_entries >= 1 && cfg.max_entries <= 256;
}

TeleportHistory::TeleportHistory(AvatarRig* rig,
                                 const TeleportHistoryConfig& config)
    : rig_(rig), config_(config) {
    if (rig_ == nullptr) {
        last_error_ = "rig must not be null";
        return;
    }
    if (!valid_teleport_history_config(config_)) {
        last_error_ = "invalid teleport history config";
        return;
    }
    valid_ = true;
}

bool TeleportHistory::record(const double feet[3], double yaw_degrees) {
    if (!valid_) {
        last_error_ = "invalid history";
        return false;
    }
    if (feet == nullptr) {
        last_error_ = "feet must not be null";
        return false;
    }
    if (!std::isfinite(feet[0]) || !std::isfinite(feet[1]) ||
        !std::isfinite(feet[2]) || !std::isfinite(yaw_degrees)) {
        last_error_ = "position must be finite";
        return false;
    }
    HistoryPosition position;
    position.feet[0] = feet[0];
    position.feet[1] = feet[1];
    position.feet[2] = feet[2];
    position.yaw_degrees = normalise_yaw(yaw_degrees);
    // A duplicate departure is a no-op: recording the same
    // position twice must not stack two identical entries,
    // or one Back would land the wearer where they already
    // are and the next Back would be the one that moves them.
    if (!back_.empty() && same_position(back_.back(), position)) {
        return true;
    }
    // The cap drops the oldest entry, not the newest: the
    // recent hops are the ones Back is for.
    if (static_cast<int>(back_.size()) >= config_.max_entries) {
        back_.erase(back_.begin());
    }
    back_.push_back(position);
    // A new teleport abandons the forward path, browser-style:
    // the positions ahead of the wearer are no longer where
    // they are going.
    forward_.clear();
    return true;
}

bool TeleportHistory::step(std::vector<HistoryPosition>* from,
                          std::vector<HistoryPosition>* to) {
    if (!valid_) {
        last_error_ = "invalid history";
        return false;
    }
    if (from->empty()) {
        last_error_ = "nothing to go to";
        return false;
    }
    // The rig's current position is where forward() / back()
    // returns to — read it before the move, and push it only
    // once the move has succeeded, so a refused move leaves
    // both stacks exactly as they were.
    HistoryPosition current;
    current.feet[0] = rig_->feet()[0];
    current.feet[1] = rig_->feet()[1];
    current.feet[2] = rig_->feet()[2];
    current.yaw_degrees = rig_->yaw_degrees();
    const HistoryPosition destination = from->back();
    from->pop_back();
    if (!rig_->reset(destination.feet, destination.yaw_degrees)) {
        last_error_ = rig_->last_error();
        from->push_back(destination);
        return false;
    }
    to->push_back(current);
    return true;
}

bool TeleportHistory::back() { return step(&back_, &forward_); }

bool TeleportHistory::forward() { return step(&forward_, &back_); }

void TeleportHistory::clear() {
    back_.clear();
    forward_.clear();
}

std::string TeleportHistory::status_line() const {
    if (back_.empty() && forward_.empty()) return "history: empty";
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "history: %d back, %d forward",
                  back_depth(), forward_depth());
    return std::string(buffer);
}

}  // namespace lpoculus
