// xr_social.cpp — M4 social presence: roster, speaking
// hysteresis, name tags, local mute. See xr_social.h.
#include "linkpoint_oculus/xr_social.h"

#include <algorithm>
#include <cmath>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

namespace {
constexpr std::size_t kMaxIdChars = 128;
constexpr std::size_t kMaxNameChars = 128;
constexpr double kPi = 3.14159265358979323846;

bool finite_position(const double v[3]) {
    return v && finite3(v);
}
}  // namespace

bool valid_avatar_presence(const AvatarPresence& presence) {
    if (presence.agent_id.empty() ||
        presence.agent_id.size() > kMaxIdChars) {
        return false;
    }
    if (presence.display_name.empty() ||
        presence.display_name.size() > kMaxNameChars) {
        return false;
    }
    if (!finite_position(presence.position)) return false;
    if (!std::isfinite(presence.voice_level) || presence.voice_level < 0.0 ||
        presence.voice_level > 1.0) {
        return false;
    }
    return true;
}

bool valid_social_config(const SocialConfig& cfg) {
    if (!(cfg.stale_after_s > 0.0) || cfg.stale_after_s > 3600.0) return false;
    if (!std::isfinite(cfg.speaking_on_level) ||
        !std::isfinite(cfg.speaking_off_level)) {
        return false;
    }
    if (cfg.speaking_off_level < 0.0 ||
        cfg.speaking_on_level > 1.0 ||
        cfg.speaking_off_level >= cfg.speaking_on_level) {
        return false;
    }
    if (cfg.speaking_release_frames < 1 || cfg.speaking_release_frames > 60) {
        return false;
    }
    if (!(cfg.nametag_max_distance_m > 0.0) ||
        cfg.nametag_max_distance_m > 1000.0) {
        return false;
    }
    if (!(cfg.nametag_head_height_m > 0.0) ||
        cfg.nametag_head_height_m > 2.0) {
        return false;
    }
    if (!(cfg.nametag_half_fov_rad > 0.0) ||
        cfg.nametag_half_fov_rad >= kPi / 2.0) {
        return false;
    }
    if (cfg.max_avatars < 1 || cfg.max_avatars > 512) return false;
    return true;
}

const char* SocialRoster::event_name(SocialEventKind kind) {
    switch (kind) {
        case SocialEventKind::kAvatarArrived: return "avatar_arrived";
        case SocialEventKind::kAvatarLeft: return "avatar_left";
        case SocialEventKind::kSpeakingStarted: return "speaking_started";
        case SocialEventKind::kSpeakingStopped: return "speaking_stopped";
    }
    return "unknown";
}

SocialRoster::Entry* SocialRoster::find_entry(const std::string& agent_id) {
    for (auto& entry : entries_) {
        if (entry.presence.agent_id == agent_id) return &entry;
    }
    return nullptr;
}

const SocialRoster::Entry* SocialRoster::find_entry(
    const std::string& agent_id) const {
    for (const auto& entry : entries_) {
        if (entry.presence.agent_id == agent_id) return &entry;
    }
    return nullptr;
}

void SocialRoster::apply_voice(Entry& entry, double voice_level) {
    if (is_muted(entry.presence.agent_id)) {
        // A muted avatar never speaks. If it was speaking (muted
        // after the fact is handled in mute(); this covers a
        // muted avatar whose record was refreshed), force it off
        // without an event — the stop was already emitted.
        entry.presence.speaking = false;
        entry.below_off_frames = 0;
        return;
    }
    if (!entry.presence.speaking) {
        if (voice_level >= config_.speaking_on_level) {
            entry.presence.speaking = true;
            entry.below_off_frames = 0;
            events_.push_back(SocialEvent{SocialEventKind::kSpeakingStarted,
                                          entry.presence.agent_id});
        }
        return;
    }
    // Speaking: count consecutive updates below the off level.
    if (voice_level < config_.speaking_off_level) {
        ++entry.below_off_frames;
        if (entry.below_off_frames >= config_.speaking_release_frames) {
            entry.presence.speaking = false;
            entry.below_off_frames = 0;
            events_.push_back(SocialEvent{SocialEventKind::kSpeakingStopped,
                                          entry.presence.agent_id});
        }
    } else {
        entry.below_off_frames = 0;
    }
}

void SocialRoster::erase_entry(std::vector<Entry>::iterator it) {
    if (it->presence.speaking) {
        events_.push_back(SocialEvent{SocialEventKind::kSpeakingStopped,
                                      it->presence.agent_id});
    }
    events_.push_back(SocialEvent{SocialEventKind::kAvatarLeft,
                                  it->presence.agent_id});
    entries_.erase(it);
}

bool SocialRoster::update_presence(const AvatarPresence& presence,
                                   double now_s) {
    events_.clear();
    if (!valid_social_config(config_)) {
        last_error_ = "invalid social config";
        return false;
    }
    if (!valid_avatar_presence(presence)) {
        last_error_ = "invalid avatar presence";
        return false;
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "invalid now_s";
        return false;
    }
    Entry* entry = find_entry(presence.agent_id);
    if (!entry) {
        if (entries_.size() >= config_.max_avatars) {
            last_error_ = "roster full";
            return false;
        }
        Entry fresh;
        fresh.presence = presence;
        fresh.presence.speaking = false;
        fresh.presence.last_seen_s = now_s;
        fresh.below_off_frames = 0;
        entries_.push_back(fresh);
        entry = &entries_.back();
        events_.push_back(SocialEvent{SocialEventKind::kAvatarArrived,
                                      presence.agent_id});
    } else {
        if (now_s < entry->presence.last_seen_s) {
            last_error_ = "now_s went backwards";
            return false;
        }
        entry->presence.display_name = presence.display_name;
        entry->presence.position[0] = presence.position[0];
        entry->presence.position[1] = presence.position[1];
        entry->presence.position[2] = presence.position[2];
        entry->presence.voice_level = presence.voice_level;
        entry->presence.last_seen_s = now_s;
    }
    apply_voice(*entry, presence.voice_level);
    return true;
}

bool SocialRoster::remove_presence(const std::string& agent_id) {
    events_.clear();
    if (!valid_social_config(config_)) {
        last_error_ = "invalid social config";
        return false;
    }
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->presence.agent_id == agent_id) {
            erase_entry(it);
            return true;
        }
    }
    return false;
}

std::size_t SocialRoster::prune_stale(double now_s) {
    events_.clear();
    if (!valid_social_config(config_)) {
        last_error_ = "invalid social config";
        return 0;
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "invalid now_s";
        return 0;
    }
    std::size_t dropped = 0;
    for (std::size_t i = 0; i < entries_.size();) {
        if (now_s - entries_[i].presence.last_seen_s >
            config_.stale_after_s) {
            erase_entry(entries_.begin() +
                        static_cast<std::ptrdiff_t>(i));
            ++dropped;
            // Do not advance i: the next entry slid into place.
        } else {
            ++i;
        }
    }
    return dropped;
}

bool SocialRoster::get(const std::string& agent_id,
                       AvatarPresence* out) const {
    if (!out) return false;
    const Entry* entry = find_entry(agent_id);
    if (!entry) return false;
    *out = entry->presence;
    return true;
}

bool SocialRoster::has(const std::string& agent_id) const {
    return find_entry(agent_id) != nullptr;
}

bool SocialRoster::nearest(std::size_t limit, const double from[3],
                           std::vector<std::string>* out) const {
    if (!out) return false;
    if (!finite_position(from)) {
        last_error_ = "invalid from position";
        return false;
    }
    if (!valid_social_config(config_)) {
        last_error_ = "invalid social config";
        return false;
    }
    if (limit == 0) {
        last_error_ = "limit must be > 0";
        return false;
    }
    std::vector<std::pair<double, std::string>> scored;
    scored.reserve(entries_.size());
    for (const auto& entry : entries_) {
        const double dx = entry.presence.position[0] - from[0];
        const double dy = entry.presence.position[1] - from[1];
        const double dz = entry.presence.position[2] - from[2];
        scored.push_back({dx * dx + dy * dy + dz * dz,
                          entry.presence.agent_id});
    }
    std::sort(scored.begin(), scored.end(),
              [](const std::pair<double, std::string>& a,
                 const std::pair<double, std::string>& b) {
                  if (a.first != b.first) return a.first < b.first;
                  return a.second < b.second;
              });
    out->clear();
    for (std::size_t i = 0; i < scored.size() && i < limit; ++i) {
        out->push_back(scored[i].second);
    }
    return true;
}

bool SocialRoster::nametag_anchor(const std::string& agent_id,
                                  double out[3]) const {
    if (!out) return false;
    const Entry* entry = find_entry(agent_id);
    if (!entry) return false;
    out[0] = entry->presence.position[0];
    out[1] = entry->presence.position[1];
    out[2] = entry->presence.position[2] + config_.nametag_head_height_m;
    return true;
}

bool SocialRoster::nametag_visible(const std::string& agent_id,
                                   const double head_position[3],
                                   const double head_orientation[4],
                                   bool* out) const {
    return nametag_visible_at(agent_id, head_position, head_orientation,
                              config_.nametag_max_distance_m, out);
}

bool SocialRoster::nametag_visible_at(const std::string& agent_id,
                                      const double head_position[3],
                                      const double head_orientation[4],
                                      double max_distance_m,
                                      bool* out) const {
    if (!out) return false;
    if (!finite_position(head_position)) {
        last_error_ = "invalid head position";
        return false;
    }
    if (!head_orientation || !std::isfinite(head_orientation[0]) ||
        !std::isfinite(head_orientation[1]) ||
        !std::isfinite(head_orientation[2]) ||
        !std::isfinite(head_orientation[3])) {
        last_error_ = "invalid head orientation";
        return false;
    }
    if (!std::isfinite(max_distance_m) || max_distance_m <= 0.0 ||
        max_distance_m > 1000.0) {
        last_error_ = "invalid max distance";
        return false;
    }
    double anchor[3];
    if (!nametag_anchor(agent_id, anchor)) {
        last_error_ = "unknown avatar";
        return false;
    }
    const double dx = anchor[0] - head_position[0];
    const double dy = anchor[1] - head_position[1];
    const double dz = anchor[2] - head_position[2];
    const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist > max_distance_m) {
        *out = false;
        return true;
    }
    if (dist == 0.0) {
        *out = true;
        return true;
    }
    const double kX[3] = {1.0, 0.0, 0.0};
    double forward[3];
    if (!rotate_vector(head_orientation, kX, forward)) {
        last_error_ = "head orientation failed";
        return false;
    }
    const double dot = (forward[0] * dx + forward[1] * dy +
                        forward[2] * dz) /
                       dist;
    *out = dot >= std::cos(config_.nametag_half_fov_rad);
    return true;
}

bool SocialRoster::mute(const std::string& agent_id) {
    events_.clear();
    if (agent_id.empty() || agent_id.size() > kMaxIdChars) {
        last_error_ = "invalid agent id";
        return false;
    }
    if (is_muted(agent_id)) return false;
    muted_.push_back(agent_id);
    Entry* entry = find_entry(agent_id);
    if (entry && entry->presence.speaking) {
        entry->presence.speaking = false;
        entry->below_off_frames = 0;
        events_.push_back(SocialEvent{SocialEventKind::kSpeakingStopped,
                                      agent_id});
    }
    return true;
}

bool SocialRoster::unmute(const std::string& agent_id) {
    events_.clear();
    for (auto it = muted_.begin(); it != muted_.end(); ++it) {
        if (*it == agent_id) {
            muted_.erase(it);
            return true;
        }
    }
    return false;
}

bool SocialRoster::is_muted(const std::string& agent_id) const {
    for (const auto& id : muted_) {
        if (id == agent_id) return true;
    }
    return false;
}

bool SocialRoster::muted_ids(std::vector<std::string>* out) const {
    if (out == nullptr) return false;
    *out = muted_;
    return true;
}

}  // namespace lpoculus
