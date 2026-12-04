// xr_media.cpp — M5 media on a prim / MOAP.
//
// The M5.7 logic half: per-prim media URL + playback state.
// No OpenXR calls, no rendering, no grid traffic.
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET and
// UNVERIFIED-AGAINST-REAL-DLL until a Windows + Rift run proves
// it against live grid data.
#include "linkpoint_oculus/xr_media.h"

#include <algorithm>
#include <cmath>

namespace lpoculus {

namespace {

bool valid_prim_id(const std::string& prim_id) {
    return !prim_id.empty() && prim_id.size() <= 128;
}

bool valid_url(const std::string& url) {
    if (url.empty() || url.size() > 2048) return false;
    if (url.rfind("http://", 0) == 0) return url.size() > 7;
    if (url.rfind("https://", 0) == 0) return url.size() > 8;
    return false;
}

bool finite_non_negative(double v) {
    return std::isfinite(v) && v >= 0.0;
}

}  // namespace

const char* media_state_name(MediaState state) {
    switch (state) {
        case MediaState::kStopped: return "stopped";
        case MediaState::kPlaying: return "playing";
        case MediaState::kPaused: return "paused";
        default: return "unknown";
    }
}

bool valid_media_entry(const MediaEntry& entry) {
    if (!valid_prim_id(entry.prim_id)) return false;
    if (!valid_url(entry.url)) return false;
    if (entry.volume < 0.0 || entry.volume > 1.0 ||
        !std::isfinite(entry.volume)) {
        return false;
    }
    if (entry.duration_s != -1.0 &&
        (!std::isfinite(entry.duration_s) || entry.duration_s <= 0.0)) {
        return false;
    }
    if (!finite_non_negative(entry.current_s)) return false;
    if (entry.duration_s != -1.0 && entry.current_s > entry.duration_s) {
        return false;
    }
    switch (entry.state) {
        case MediaState::kStopped:
        case MediaState::kPlaying:
        case MediaState::kPaused:
            return true;
        default:
            return false;
    }
}

bool valid_media_config(const MediaConfig& cfg) {
    return cfg.max_surfaces >= 1 && cfg.max_surfaces <= 256;
}

const char* MediaSurface::event_name(MediaEventKind kind) {
    switch (kind) {
        case MediaEventKind::kMediaSet: return "media_set";
        case MediaEventKind::kPlaying: return "playing";
        case MediaEventKind::kPaused: return "paused";
        case MediaEventKind::kStopped: return "stopped";
        case MediaEventKind::kEnded: return "ended";
        case MediaEventKind::kCleared: return "cleared";
        case MediaEventKind::kVolumeChanged: return "volume_changed";
        case MediaEventKind::kSeeked: return "seeked";
        default: return "unknown";
    }
}

MediaEntry* MediaSurface::find_media(const std::string& prim_id) {
    auto it = media_.find(prim_id);
    return it == media_.end() ? nullptr : &it->second;
}

const MediaEntry* MediaSurface::find_media(const std::string& prim_id) const {
    auto it = media_.find(prim_id);
    return it == media_.end() ? nullptr : &it->second;
}

bool MediaSurface::set_media(const std::string& prim_id,
                             const std::string& url) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    if (!valid_url(url)) {
        last_error_ = "invalid media url";
        return false;
    }
    auto it = media_.find(prim_id);
    if (it == media_.end() && media_.size() >= config_.max_surfaces) {
        last_error_ = "media surface cap reached";
        return false;
    }
    double kept_volume = 1.0;
    if (it != media_.end()) kept_volume = it->second.volume;
    MediaEntry entry;
    entry.prim_id = prim_id;
    entry.url = url;
    entry.state = MediaState::kStopped;
    entry.volume = kept_volume;
    entry.autoplay = false;
    entry.loop = false;
    entry.duration_s = -1.0;
    entry.current_s = 0.0;
    media_[prim_id] = entry;
    events_.push_back(MediaEvent{MediaEventKind::kMediaSet, prim_id, 0.0});
    return true;
}

bool MediaSurface::clear_media(const std::string& prim_id) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    auto it = media_.find(prim_id);
    if (it == media_.end()) {
        last_error_ = "unknown prim id";
        return false;
    }
    media_.erase(it);
    events_.push_back(MediaEvent{MediaEventKind::kCleared, prim_id, 0.0});
    return true;
}

bool MediaSurface::play(const std::string& prim_id) {
    events_.clear();
    MediaEntry* entry = nullptr;
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    if (entry->state == MediaState::kPlaying) {
        last_error_ = "already playing";
        return false;
    }
    entry->state = MediaState::kPlaying;
    events_.push_back(
        MediaEvent{MediaEventKind::kPlaying, prim_id, entry->current_s});
    return true;
}

bool MediaSurface::pause(const std::string& prim_id) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    if (entry->state != MediaState::kPlaying) {
        last_error_ = "not playing";
        return false;
    }
    entry->state = MediaState::kPaused;
    events_.push_back(
        MediaEvent{MediaEventKind::kPaused, prim_id, entry->current_s});
    return true;
}

bool MediaSurface::stop(const std::string& prim_id) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    if (entry->state == MediaState::kStopped) {
        last_error_ = "already stopped";
        return false;
    }
    entry->state = MediaState::kStopped;
    entry->current_s = 0.0;
    events_.push_back(MediaEvent{MediaEventKind::kStopped, prim_id, 0.0});
    return true;
}

bool MediaSurface::set_volume(const std::string& prim_id, double volume) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    if (!std::isfinite(volume) || volume < 0.0 || volume > 1.0) {
        last_error_ = "volume out of range";
        return false;
    }
    entry->volume = volume;
    events_.push_back(
        MediaEvent{MediaEventKind::kVolumeChanged, prim_id, entry->current_s});
    return true;
}

bool MediaSurface::seek(const std::string& prim_id, double time_s) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    if (!finite_non_negative(time_s)) {
        last_error_ = "invalid seek time";
        return false;
    }
    if (entry->duration_s != -1.0 && time_s > entry->duration_s) {
        time_s = entry->duration_s;
    }
    entry->current_s = time_s;
    events_.push_back(
        MediaEvent{MediaEventKind::kSeeked, prim_id, entry->current_s});
    return true;
}

bool MediaSurface::set_duration(const std::string& prim_id,
                                double duration_s) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    if (duration_s != -1.0 &&
        (!std::isfinite(duration_s) || duration_s <= 0.0)) {
        last_error_ = "invalid duration";
        return false;
    }
    entry->duration_s = duration_s;
    if (duration_s != -1.0 && entry->current_s > duration_s) {
        entry->current_s = duration_s;
    }
    return true;
}

bool MediaSurface::set_autoplay(const std::string& prim_id, bool autoplay) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    entry->autoplay = autoplay;
    return true;
}

bool MediaSurface::set_loop(const std::string& prim_id, bool loop) {
    events_.clear();
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) {
        last_error_ = "unknown prim id";
        return false;
    }
    entry->loop = loop;
    return true;
}

bool MediaSurface::tick(double dt_s) {
    events_.clear();
    if (!finite_non_negative(dt_s)) {
        last_error_ = "invalid tick step";
        return false;
    }
    if (dt_s == 0.0) return true;
    for (auto& kv : media_) {
        MediaEntry& entry = kv.second;
        if (entry.state != MediaState::kPlaying) continue;
        if (entry.duration_s == -1.0) {
            entry.current_s += dt_s;
            continue;
        }
        entry.current_s += dt_s;
        if (entry.current_s < entry.duration_s) continue;
        if (entry.loop) {
            // Wrap, possibly more than once for a large dt.
            entry.current_s = std::fmod(entry.current_s, entry.duration_s);
            continue;
        }
        entry.current_s = entry.duration_s;
        entry.state = MediaState::kStopped;
        events_.push_back(MediaEvent{MediaEventKind::kEnded, kv.first,
                                     entry.current_s});
    }
    return true;
}

bool MediaSurface::media(const std::string& prim_id,
                         MediaEntry* out) const {
    if (!valid_prim_id(prim_id)) {
        last_error_ = "invalid prim id";
        return false;
    }
    const MediaEntry* entry = find_media(prim_id);
    if (entry == nullptr) return false;
    if (out != nullptr) *out = *entry;
    return true;
}

bool MediaSurface::has_media(const std::string& prim_id) const {
    if (!valid_prim_id(prim_id)) return false;
    return find_media(prim_id) != nullptr;
}

std::vector<std::string> MediaSurface::media_ids() const {
    std::vector<std::string> ids;
    ids.reserve(media_.size());
    for (const auto& kv : media_) ids.push_back(kv.first);
    return ids;
}

bool MediaSurface::any_playing() const {
    for (const auto& kv : media_) {
        if (kv.second.state == MediaState::kPlaying) return true;
    }
    return false;
}

}  // namespace lpoculus
