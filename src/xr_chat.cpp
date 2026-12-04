// xr_chat.cpp — M4 text chat / chat bubbles: history, unread,
// bubble geometry. See xr_chat.h.
#include "linkpoint_oculus/xr_chat.h"

#include <algorithm>
#include <cmath>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

namespace {
constexpr std::size_t kMaxIdChars = 128;
constexpr std::size_t kMaxNameChars = 128;
constexpr double kPi = 3.14159265358979323846;
}  // namespace

bool valid_chat_message(const ChatMessage& message,
                        std::size_t max_text_chars) {
    if (message.agent_id.empty() ||
        message.agent_id.size() > kMaxIdChars) {
        return false;
    }
    if (message.display_name.empty() ||
        message.display_name.size() > kMaxNameChars) {
        return false;
    }
    if (message.text.empty() || message.text.size() > max_text_chars) {
        return false;
    }
    return true;
}

bool valid_chat_config(const ChatConfig& cfg) {
    if (cfg.max_messages < 1 || cfg.max_messages > 1000) return false;
    if (cfg.max_text_chars < 1 || cfg.max_text_chars > 4096) return false;
    if (!(cfg.bubble_lifetime_s > 0.0) || cfg.bubble_lifetime_s > 120.0) {
        return false;
    }
    if (!(cfg.bubble_max_distance_m > 0.0) ||
        cfg.bubble_max_distance_m > 1000.0) {
        return false;
    }
    if (!(cfg.bubble_head_height_m > 0.0) ||
        cfg.bubble_head_height_m > 2.0) {
        return false;
    }
    if (!(cfg.bubble_half_fov_rad > 0.0) ||
        cfg.bubble_half_fov_rad >= kPi / 2.0) {
        return false;
    }
    if (!(cfg.retention_s > 0.0) || cfg.retention_s > 86400.0) return false;
    return true;
}

void ChatLog::drop_front(std::size_t n) {
    if (n == 0) return;
    if (n >= messages_.size()) {
        messages_.clear();
        read_count_ = 0;
        return;
    }
    messages_.erase(messages_.begin(),
                    messages_.begin() + static_cast<std::ptrdiff_t>(n));
    read_count_ = read_count_ >= n ? read_count_ - n : 0;
}

bool ChatLog::post(const ChatMessage& message, double now_s) {
    if (!valid_chat_config(config_)) {
        last_error_ = "invalid chat config";
        return false;
    }
    if (!valid_chat_message(message, config_.max_text_chars)) {
        last_error_ = "invalid chat message";
        return false;
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "invalid now_s";
        return false;
    }
    if (!messages_.empty() && now_s < messages_.back().posted_s) {
        last_error_ = "now_s went backwards";
        return false;
    }
    ChatMessage stamped = message;
    stamped.posted_s = now_s;
    messages_.push_back(stamped);
    if (messages_.size() > config_.max_messages) {
        drop_front(messages_.size() - config_.max_messages);
    }
    return true;
}

std::size_t ChatLog::prune(double now_s) {
    if (!valid_chat_config(config_)) {
        last_error_ = "invalid chat config";
        return 0;
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "invalid now_s";
        return 0;
    }
    if (!messages_.empty() && now_s < messages_.back().posted_s) {
        last_error_ = "now_s went backwards";
        return 0;
    }
    std::size_t dropped = 0;
    while (dropped < messages_.size() &&
           now_s - messages_[dropped].posted_s > config_.retention_s) {
        ++dropped;
    }
    drop_front(dropped);
    return dropped;
}

bool ChatLog::latest_from(const std::string& agent_id,
                          ChatMessage* out) const {
    if (!out) return false;
    for (auto it = messages_.rbegin(); it != messages_.rend(); ++it) {
        if (it->agent_id == agent_id) {
            *out = *it;
            return true;
        }
    }
    return false;
}

bool ChatLog::bubble_for(const std::string& agent_id,
                         const double sender_position[3],
                         const double head_position[3],
                         const double head_orientation[4], double now_s,
                         ChatBubble* out) const {
    if (!out) return false;
    if (!sender_position || !finite3(sender_position)) {
        last_error_ = "invalid sender position";
        return false;
    }
    if (!head_position || !finite3(head_position)) {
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
    if (!valid_chat_config(config_)) {
        last_error_ = "invalid chat config";
        return false;
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "invalid now_s";
        return false;
    }
    ChatMessage latest;
    if (!latest_from(agent_id, &latest)) return false;  // no message yet
    if (now_s < latest.posted_s) {
        last_error_ = "now_s went backwards";
        return false;
    }
    const double age_s = now_s - latest.posted_s;
    if (age_s > config_.bubble_lifetime_s) return false;  // expired
    out->agent_id = latest.agent_id;
    out->display_name = latest.display_name;
    out->text = latest.text;
    out->age_s = age_s;
    out->anchor[0] = sender_position[0];
    out->anchor[1] = sender_position[1];
    out->anchor[2] = sender_position[2] + config_.bubble_head_height_m;
    const double dx = out->anchor[0] - head_position[0];
    const double dy = out->anchor[1] - head_position[1];
    const double dz = out->anchor[2] - head_position[2];
    const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist > config_.bubble_max_distance_m) {
        out->visible = false;
        return true;
    }
    if (dist == 0.0) {
        out->visible = true;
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
    out->visible = dot >= std::cos(config_.bubble_half_fov_rad);
    return true;
}

void ChatLog::clear() {
    messages_.clear();
    read_count_ = 0;
}

}  // namespace lpoculus
