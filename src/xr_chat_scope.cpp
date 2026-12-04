// xr_chat_scope.cpp — M9 chat scope selector (see xr_chat_scope.h).
#include "linkpoint_oculus/xr_chat_scope.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The roster cap is at most 512 (valid_social_config), so
// asking nearest() for 512 ids enumerates the whole roster.
constexpr std::size_t kRosterEnumerateLimit = 512;
// Three scope rows, in kNearby / kWhisper / kShout order.
constexpr int kScopeRowCount = 3;
}  // namespace

double scope_range_m(ChatScope scope) {
    switch (scope) {
        case ChatScope::kNearby:
            return kNearbyRangeM;
        case ChatScope::kWhisper:
            return kWhisperRangeM;
        case ChatScope::kShout:
            return kShoutRangeM;
    }
    return 0.0;
}

const char* scope_name(ChatScope scope) {
    switch (scope) {
        case ChatScope::kNearby:
            return "nearby";
        case ChatScope::kWhisper:
            return "whisper";
        case ChatScope::kShout:
            return "shout";
    }
    return "";
}

bool valid_chat_scope_config(const ChatScopeConfig& cfg) {
    return cfg.max_targets >= 1 && cfg.max_targets <= 512;
}

UiPanel default_chat_scope_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kChatScopeWidthM;
    // Three scope rows + Close with no targets; refresh()
    // grows it when the scope is Whisper and avatars are near.
    panel.height_m = 4.0 * kChatScopeRowHeightM;
    return panel;
}

const char* ChatScopeSelector::event_name(ChatScopeEventKind kind) {
    switch (kind) {
        case ChatScopeEventKind::kScopeChanged:
            return "scope_changed";
        case ChatScopeEventKind::kTargetChanged:
            return "target_changed";
        case ChatScopeEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* ChatScopeSelector::row_kind_name(ChatScopeRowKind kind) {
    switch (kind) {
        case ChatScopeRowKind::kScope:
            return "scope";
        case ChatScopeRowKind::kTarget:
            return "target";
        case ChatScopeRowKind::kClose:
            return "close";
        case ChatScopeRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

ChatScopeSelector::ChatScopeSelector(SocialRoster* roster, AvatarRig* rig,
                                     const UiPanel& panel,
                                     const ChatScopeConfig& config)
    : roster_(roster), rig_(rig), panel_(panel), config_(config) {
    if (roster_ == nullptr) {
        last_error_ = "roster must not be null";
        return;
    }
    if (rig_ == nullptr) {
        last_error_ = "rig must not be null";
        return;
    }
    if (!valid_chat_scope_config(config_)) {
        last_error_ = "invalid chat scope config";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
    refresh();
}

ChatScopeSelector::ChatScopeSelector(SocialRoster* roster, AvatarRig* rig,
                                     const ChatScopeConfig& config)
    : ChatScopeSelector(roster, rig, default_chat_scope_panel(), config) {
}

bool ChatScopeSelector::target_ids(std::vector<std::string>* out) const {
    if (out == nullptr) return false;
    // Enumerate the whole roster through nearest() (its 3D
    // ordering is irrelevant here — the panel re-sorts by
    // ground distance, like the radar and the friends
    // panel), then keep the nearest max_targets by the
    // ground-plane distance from the rig's feet, ties by
    // id. A record that vanished between the enumerate and
    // the read-back is skipped.
    std::vector<std::string> ids;
    if (!roster_->nearest(kRosterEnumerateLimit, rig_->feet(), &ids)) {
        last_error_ = roster_->last_error();
        return false;
    }
    struct Scored {
        std::string id;
        double ground_m = 0.0;
    };
    std::vector<Scored> scored;
    for (const std::string& id : ids) {
        AvatarPresence presence;
        if (!roster_->get(id, &presence)) continue;
        Scored item;
        item.id = id;
        item.ground_m = distance_to(presence);
        scored.push_back(std::move(item));
    }
    std::sort(scored.begin(), scored.end(),
              [](const Scored& a, const Scored& b) {
                  if (a.ground_m != b.ground_m) {
                      return a.ground_m < b.ground_m;
                  }
                  return a.id < b.id;
              });
    out->clear();
    for (std::size_t i = 0; i < scored.size() && i < config_.max_targets;
         ++i) {
        out->push_back(scored[i].id);
    }
    return true;
}

int ChatScopeSelector::row_count() const {
    if (!valid_) return 0;
    // Three scope rows + Close, plus the listed targets
    // while the scope is Whisper. A failed roster lookup
    // degrades to the scope rows + Close rather than an
    // empty panel — the wearer can still pick a scope and
    // close it.
    int count = kScopeRowCount + 1;
    if (scope_ == ChatScope::kWhisper) {
        std::vector<std::string> ids;
        if (target_ids(&ids)) {
            count += static_cast<int>(ids.size());
        }
    }
    return count;
}

ChatScopeRowKind ChatScopeSelector::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return ChatScopeRowKind::kInvalid;
    }
    if (row == count - 1) return ChatScopeRowKind::kClose;
    if (row < kScopeRowCount) return ChatScopeRowKind::kScope;
    return ChatScopeRowKind::kTarget;
}

ChatScope ChatScopeSelector::scope_for_row(int row) {
    switch (row) {
        case 0:
            return ChatScope::kNearby;
        case 1:
            return ChatScope::kWhisper;
        case 2:
            return ChatScope::kShout;
        default:
            return ChatScope::kNearby;
    }
}

int ChatScopeSelector::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout,
    // teleport, friends, region, chat, details, and mute
    // panels. The +1e-9 is load-bearing: 1.0 - 0.8 is
    // 0.19999999999999996 in binary floating point, so
    // (1.0 - 0.8) * 5 lands just under 1.0 and would map a
    // click exactly on the 4/5 boundary to the row above it
    // instead of the row below; the epsilon (1e-10 m on the
    // panel at most) puts exact decimal boundaries back on
    // their documented row.
    int row = static_cast<int>((1.0 - v) * count + 1e-9);
    if (row >= count) row = count - 1;
    return row;
}

bool ChatScopeSelector::presence_for_row(int row,
                                         AvatarPresence* out) const {
    if (out == nullptr) return false;
    if (row_kind(row) != ChatScopeRowKind::kTarget) return false;
    // Target rows are kScopeRowCount..N-1 in the roster's
    // ground-plane nearest order. The record is re-read
    // live, so an avatar who left since the panel was drawn
    // is simply gone.
    std::vector<std::string> ids;
    if (!target_ids(&ids)) return false;
    const std::size_t index =
        static_cast<std::size_t>(row - kScopeRowCount);
    if (index >= ids.size()) return false;
    return roster_->get(ids[index], out);
}

double ChatScopeSelector::distance_to(const AvatarPresence& presence) const {
    // Ground-plane distance (z ignored, like the radar and
    // the friends panel): a whisper target is picked by how
    // near they stand, and the roster's positions are feet
    // on the ground plane.
    const double dx = presence.position[0] - rig_->feet()[0];
    const double dy = presence.position[1] - rig_->feet()[1];
    return std::sqrt(dx * dx + dy * dy);
}

bool ChatScopeSelector::nearest_target_id(std::string* out) const {
    if (out == nullptr) return false;
    std::vector<std::string> ids;
    if (!target_ids(&ids)) return false;
    if (ids.empty()) return false;
    *out = ids.front();
    return true;
}

bool ChatScopeSelector::apply_scope(ChatScope scope) {
    switch (scope) {
        case ChatScope::kNearby:
        case ChatScope::kWhisper:
        case ChatScope::kShout:
            break;
        default:
            last_error_ = "unknown chat scope";
            return false;
    }
    scope_ = scope;
    if (scope_ == ChatScope::kWhisper) {
        // Keep the stored target when it is still listed;
        // otherwise pick the nearest avatar when one is
        // nearby. An empty roster leaves no target — the
        // scope still becomes Whisper, and ready_to_send()
        // reads false until a target is picked.
        if (!whisper_target_id_.empty() &&
            roster_->has(whisper_target_id_)) {
            AvatarPresence presence;
            if (roster_->get(whisper_target_id_, &presence)) {
                whisper_target_name_ = presence.display_name;
            }
            // The scope change may have added the target
            // rows — the geometry follows it now, not at
            // the next per-frame refresh().
            refresh();
            return true;
        }
        std::string nearest;
        if (nearest_target_id(&nearest)) {
            AvatarPresence presence;
            if (roster_->get(nearest, &presence)) {
                whisper_target_id_ = nearest;
                whisper_target_name_ = presence.display_name;
                refresh();
                return true;
            }
        }
        whisper_target_id_.clear();
        whisper_target_name_.clear();
        refresh();
        return true;
    }
    // Nearby / Shout carry no target.
    whisper_target_id_.clear();
    whisper_target_name_.clear();
    refresh();
    return true;
}

bool ChatScopeSelector::ready_to_send() const {
    if (!valid_) return false;
    if (scope_ != ChatScope::kWhisper) return true;
    if (whisper_target_id_.empty()) return false;
    return roster_->has(whisper_target_id_);
}

bool ChatScopeSelector::whisper_target_left() const {
    if (!valid_) return false;
    if (whisper_target_id_.empty()) return false;
    return !roster_->has(whisper_target_id_);
}

bool ChatScopeSelector::set_scope(ChatScope scope) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    return apply_scope(scope);
}

bool ChatScopeSelector::set_whisper_target(const std::string& agent_id) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (agent_id.empty()) {
        last_error_ = "whisper target id must not be empty";
        return false;
    }
    AvatarPresence presence;
    if (!roster_->get(agent_id, &presence)) {
        last_error_ = "whisper target is not nearby";
        return false;
    }
    scope_ = ChatScope::kWhisper;
    whisper_target_id_ = agent_id;
    whisper_target_name_ = presence.display_name;
    // The scope change may have added the target rows —
    // the geometry follows it now, not at the next
    // per-frame refresh().
    refresh();
    return true;
}

std::string ChatScopeSelector::row_label(int row) const {
    if (!valid_) return "";
    switch (row_kind(row)) {
        case ChatScopeRowKind::kClose:
            return "Close";
        case ChatScopeRowKind::kScope: {
            const ChatScope scope = scope_for_row(row);
            // Capitalised scope name, like the panel's other
            // labels ("Close", "Type..."): "Nearby (20 m)".
            const char* name = "Nearby";
            if (scope == ChatScope::kWhisper) name = "Whisper";
            if (scope == ChatScope::kShout) name = "Shout";
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%s (%.0f m)", name,
                          scope_range_m(scope));
            std::string label(buffer);
            if (scope == scope_) label += " [current]";
            return label;
        }
        case ChatScopeRowKind::kTarget: {
            AvatarPresence presence;
            if (!presence_for_row(row, &presence)) return "";
            char buffer[256];
            std::snprintf(buffer, sizeof(buffer), "%s — %.1f m",
                          presence.display_name.c_str(),
                          distance_to(presence));
            std::string label(buffer);
            if (presence.agent_id == whisper_target_id_) {
                label += " [target]";
            }
            return label;
        }
        case ChatScopeRowKind::kInvalid:
            return "";
    }
    return "";
}

void ChatScopeSelector::refresh() {
    if (!valid_) return;
    panel_.height_m =
        static_cast<double>(row_count()) * kChatScopeRowHeightM;
}

bool ChatScopeSelector::handle_click(double u, double v) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "panel is hidden";
        return false;
    }
    if (!std::isfinite(u) || !std::isfinite(v)) {
        last_error_ = "click coordinates must be finite";
        return false;
    }
    const int row = row_at(v);
    if (row < 0) {
        last_error_ = "click v outside the panel";
        return false;
    }
    switch (row_kind(row)) {
        case ChatScopeRowKind::kScope: {
            const ChatScope scope = scope_for_row(row);
            // A click on the scope that is already current is
            // a no-op success with no event — unless applying
            // it would change the target (Whisper with no
            // target picks the nearest avatar when one is
            // nearby). The before/after comparison decides,
            // so every case reads the same way.
            const ChatScope before_scope = scope_;
            const std::string before_target = whisper_target_id_;
            if (!apply_scope(scope)) {
                return false;
            }
            if (scope_ == before_scope &&
                whisper_target_id_ == before_target) {
                return true;
            }
            ChatScopeEvent event;
            event.kind = ChatScopeEventKind::kScopeChanged;
            event.scope = scope_;
            event.agent_id = whisper_target_id_;
            event.name = whisper_target_name_;
            events_.push_back(event);
            return true;
        }
        case ChatScopeRowKind::kTarget: {
            AvatarPresence presence;
            if (!presence_for_row(row, &presence)) {
                last_error_ = "whisper target row no longer exists";
                return false;
            }
            whisper_target_id_ = presence.agent_id;
            whisper_target_name_ = presence.display_name;
            ChatScopeEvent event;
            event.kind = ChatScopeEventKind::kTargetChanged;
            event.scope = ChatScope::kWhisper;
            event.agent_id = presence.agent_id;
            event.name = presence.display_name;
            events_.push_back(event);
            return true;
        }
        case ChatScopeRowKind::kClose: {
            visible_ = false;
            ChatScopeEvent event;
            event.kind = ChatScopeEventKind::kClosed;
            event.scope = scope_;
            events_.push_back(event);
            return true;
        }
        case ChatScopeRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool ChatScopeSelector::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

std::string ChatScopeSelector::summary_line() const {
    if (!valid_) return "scope panel: invalid";
    char buffer[320];
    if (scope_ == ChatScope::kWhisper) {
        if (whisper_target_id_.empty()) {
            return "chat scope: whisper (no target)";
        }
        std::snprintf(buffer, sizeof(buffer),
                      "chat scope: whisper to %s (10 m)%s",
                      whisper_target_name_.c_str(),
                      whisper_target_left() ? " (left)" : "");
        return std::string(buffer);
    }
    std::snprintf(buffer, sizeof(buffer), "chat scope: %s (%.0f m)",
                  scope_name(scope_), scope_range_m(scope_));
    return std::string(buffer);
}

}  // namespace lpoculus
