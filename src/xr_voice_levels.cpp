// xr_voice_levels.cpp — M9 voice level meter (see xr_voice_levels.h).
#include "linkpoint_oculus/xr_voice_levels.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {

// The wearer's display name in the readout lines.
const char* kLocalName = "You";

// One line's level, always two decimals ("0.80", "1.00").
std::string format_level(double level) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", level);
    return std::string(buf);
}

}  // namespace

bool valid_voice_level_config(const VoiceLevelConfig& cfg) {
    return std::isfinite(cfg.loud_at) && std::isfinite(cfg.quiet_below) &&
           cfg.quiet_below >= 0.0 && cfg.quiet_below < cfg.loud_at &&
           cfg.loud_at <= 1.0 && cfg.max_display >= 1 &&
           cfg.max_display <= 512 && cfg.bar_width >= 1 &&
           cfg.bar_width <= 40 && std::isfinite(cfg.local_timeout_s) &&
           cfg.local_timeout_s > 0.0 && cfg.local_timeout_s <= 3600.0;
}

bool VoiceLevelMeter::is_valid() const {
    return roster_ != nullptr && valid_voice_level_config(config_);
}

bool VoiceLevelMeter::set_local_level(double level, double now_s) {
    if (!is_valid()) {
        last_error_ = "invalid voice level meter";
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
    if (!std::isfinite(level) || level < 0.0 || level > 1.0) {
        last_error_ = "level must be in [0, 1]";
        return false;
    }
    local_level_ = level;
    local_last_report_s_ = now_s;
    has_local_level_ = true;
    last_now_s_ = now_s;
    has_clock_ = true;
    return true;
}

bool VoiceLevelMeter::local_live(double now_s) const {
    if (!is_valid() || !has_local_level_ || !std::isfinite(now_s)) {
        return false;
    }
    if (now_s < local_last_report_s_) return false;
    // Inclusive boundary: exactly at the timeout the level
    // still lives, like the chat bubble lifetime.
    return now_s - local_last_report_s_ <= config_.local_timeout_s;
}

double VoiceLevelMeter::local_level(double now_s) const {
    if (!is_valid() || !local_live(now_s)) return -1.0;
    return local_level_;
}

bool VoiceLevelMeter::local_loud(double now_s) const {
    const double level = local_level(now_s);
    return level >= 0.0 && level >= config_.loud_at;
}

bool VoiceLevelMeter::local_quiet(double now_s) const {
    const double level = local_level(now_s);
    return level >= 0.0 && level < config_.quiet_below;
}

std::vector<VoiceLevelMeter::LiveLevel> VoiceLevelMeter::live_levels(
    double now_s) const {
    std::vector<LiveLevel> live;
    if (!is_valid() || !std::isfinite(now_s)) return live;
    if (local_live(now_s)) {
        live.push_back(LiveLevel{"", kLocalName, local_level_});
    }
    if (roster_->count() == 0) return live;
    // All ids, in the roster's own order — the meter re-sorts
    // by level, so the roster's distance order is only a way
    // to enumerate the records.
    const double origin[3] = {0.0, 0.0, 0.0};
    std::vector<std::string> ids;
    if (!roster_->nearest(roster_->count(), origin, &ids)) return live;
    for (const std::string& id : ids) {
        // A muted avatar shows no level: the wearer hears
        // nothing from them, so a bar would lie about what
        // reaches the wearer.
        if (roster_->is_muted(id)) continue;
        AvatarPresence presence;
        if (!roster_->get(id, &presence)) continue;
        // Stale exactly when the roster would prune the
        // record: now_s - last_seen_s past stale_after_s
        // (exclusive boundary, like the roster's own prune).
        // A now_s before the record's last_seen_s is not
        // live either — the clock only moves forward.
        if (now_s < presence.last_seen_s) continue;
        if (now_s - presence.last_seen_s >
            roster_->config().stale_after_s) {
            continue;
        }
        live.push_back(
            LiveLevel{id, presence.display_name, presence.voice_level});
    }
    std::sort(live.begin(), live.end(),
              [](const LiveLevel& a, const LiveLevel& b) {
                  if (a.level != b.level) return a.level > b.level;
                  return a.display_name < b.display_name;
              });
    return live;
}

double VoiceLevelMeter::level_of(const std::string& agent_id,
                                 double now_s) const {
    if (!is_valid()) return -1.0;
    for (const LiveLevel& entry : live_levels(now_s)) {
        if (entry.agent_id == agent_id) return entry.level;
    }
    return -1.0;
}

bool VoiceLevelMeter::has_level(const std::string& agent_id,
                                double now_s) const {
    return level_of(agent_id, now_s) >= 0.0;
}

bool VoiceLevelMeter::is_loud(const std::string& agent_id,
                              double now_s) const {
    const double level = level_of(agent_id, now_s);
    return level >= 0.0 && level >= config_.loud_at;
}

bool VoiceLevelMeter::is_quiet(const std::string& agent_id,
                               double now_s) const {
    const double level = level_of(agent_id, now_s);
    return level >= 0.0 && level < config_.quiet_below;
}

std::size_t VoiceLevelMeter::count(double now_s) const {
    return live_levels(now_s).size();
}

std::string VoiceLevelMeter::line_for(const LiveLevel& entry) const {
    // Filled cells = floor(level * width + 1e-9): 1.0 fills
    // the bar, 0.5 fills exactly half of a 10-cell bar, and a
    // level just under a cell boundary does not round up
    // into it.
    const int filled = static_cast<int>(
        entry.level * static_cast<double>(config_.bar_width) + 1e-9);
    std::string bar;
    bar.reserve(static_cast<std::size_t>(config_.bar_width));
    for (int i = 0; i < config_.bar_width; ++i) {
        bar.push_back(i < filled ? '#' : '-');
    }
    return entry.display_name + " [" + bar + "] " +
           format_level(entry.level);
}

std::vector<std::string> VoiceLevelMeter::level_lines(double now_s) const {
    std::vector<std::string> lines;
    const std::vector<LiveLevel> live = live_levels(now_s);
    for (std::size_t i = 0; i < live.size() && i < config_.max_display;
         ++i) {
        lines.push_back(line_for(live[i]));
    }
    return lines;
}

std::string VoiceLevelMeter::loudest_line(double now_s) const {
    const std::vector<LiveLevel> live = live_levels(now_s);
    if (live.empty()) return "";
    return "Loudest: " + live[0].display_name + " (" +
           format_level(live[0].level) + ")";
}

std::string VoiceLevelMeter::loudest_name(double now_s) const {
    const std::vector<LiveLevel> live = live_levels(now_s);
    if (live.empty()) return "";
    return live[0].display_name;
}

double VoiceLevelMeter::loudest_level(double now_s) const {
    const std::vector<LiveLevel> live = live_levels(now_s);
    if (live.empty()) return -1.0;
    return live[0].level;
}

}  // namespace lpoculus
