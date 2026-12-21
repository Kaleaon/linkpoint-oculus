// xr_avatar_details.cpp — M9 avatar details panel (see
// xr_avatar_details.h).
#include "linkpoint_oculus/xr_avatar_details.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

UiPanel default_avatar_details_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kAvatarDetailsWidthM;
    // Five rows once a subject opens (0.5 m). The height
    // must start above zero or the panel is invalid at
    // construction (valid_ui_panel); refresh() sets it to 0
    // with no subject open and back to 0.5 m on open().
    panel.height_m = 5.0 * kAvatarDetailsRowHeightM;
    return panel;
}

const char* AvatarDetailsPanel::event_name(AvatarDetailsEventKind kind) {
    switch (kind) {
        case AvatarDetailsEventKind::kOpened:
            return "opened";
        case AvatarDetailsEventKind::kMuted:
            return "muted";
        case AvatarDetailsEventKind::kUnmuted:
            return "unmuted";
        case AvatarDetailsEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* AvatarDetailsPanel::row_kind_name(AvatarDetailsRowKind kind) {
    switch (kind) {
        case AvatarDetailsRowKind::kName:
            return "name";
        case AvatarDetailsRowKind::kDistance:
            return "distance";
        case AvatarDetailsRowKind::kSpeaking:
            return "speaking";
        case AvatarDetailsRowKind::kMute:
            return "mute";
        case AvatarDetailsRowKind::kClose:
            return "close";
        case AvatarDetailsRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

AvatarDetailsPanel::AvatarDetailsPanel(SocialRoster* roster, AvatarRig* rig,
                                       const UiPanel& panel)
    : roster_(roster), rig_(rig), panel_(panel) {
    if (roster_ == nullptr) {
        last_error_ = "roster must not be null";
        return;
    }
    if (rig_ == nullptr) {
        last_error_ = "rig must not be null";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
    refresh();
}

AvatarDetailsPanel::AvatarDetailsPanel(SocialRoster* roster, AvatarRig* rig)
    : AvatarDetailsPanel(roster, rig, default_avatar_details_panel()) {}

bool AvatarDetailsPanel::presence(AvatarPresence* out) const {
    if (out == nullptr) return false;
    if (agent_id_.empty()) return false;
    // The record is re-read live, so an avatar who left
    // since the panel opened is simply gone — the name row
    // falls back to the name stored at open().
    return roster_->get(agent_id_, out);
}

double AvatarDetailsPanel::distance_to(
    const AvatarPresence& presence) const {
    // Ground-plane distance (z ignored, like the friends
    // panel and the radar): a details panel is about who's
    // near, and the roster's positions are feet on the
    // ground plane.
    const double dx = presence.position[0] - rig_->feet()[0];
    const double dy = presence.position[1] - rig_->feet()[1];
    return std::sqrt(dx * dx + dy * dy);
}

bool AvatarDetailsPanel::subject_present() const {
    if (!valid_ || agent_id_.empty()) return false;
    return roster_->has(agent_id_);
}

bool AvatarDetailsPanel::open(const std::string& agent_id) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (agent_id.empty()) {
        last_error_ = "agent id must not be empty";
        return false;
    }
    AvatarPresence presence;
    if (!roster_->get(agent_id, &presence)) {
        last_error_ = "avatar is not in the roster";
        return false;
    }
    agent_id_ = agent_id;
    name_ = presence.display_name;
    visible_ = true;
    refresh();
    AvatarDetailsEvent event;
    event.kind = AvatarDetailsEventKind::kOpened;
    event.agent_id = agent_id_;
    event.name = name_;
    events_.push_back(event);
    return true;
}

bool AvatarDetailsPanel::open_from_friends_event(
    const FriendsPanelEvent& event) {
    // Only a kFaced event carries an avatar to show: a
    // kClosed event has no subject, and opening for it
    // would invent one.
    if (event.kind != FriendsPanelEventKind::kFaced) {
        last_error_ = "only a faced event opens the details panel";
        return false;
    }
    return open(event.agent_id);
}

bool AvatarDetailsPanel::close() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "panel is hidden";
        return false;
    }
    if (agent_id_.empty()) {
        last_error_ = "no subject open";
        return false;
    }
    visible_ = false;
    AvatarDetailsEvent event;
    event.kind = AvatarDetailsEventKind::kClosed;
    event.agent_id = agent_id_;
    event.name = name_;
    events_.push_back(event);
    return true;
}

int AvatarDetailsPanel::row_count() const {
    if (!valid_) return 0;
    if (agent_id_.empty()) return 0;
    return kAvatarDetailsRowCount;
}

AvatarDetailsRowKind AvatarDetailsPanel::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return AvatarDetailsRowKind::kInvalid;
    }
    switch (row) {
        case 0:
            return AvatarDetailsRowKind::kName;
        case 1:
            return AvatarDetailsRowKind::kDistance;
        case 2:
            return AvatarDetailsRowKind::kSpeaking;
        case 3:
            return AvatarDetailsRowKind::kMute;
        case 4:
            return AvatarDetailsRowKind::kClose;
        default:
            return AvatarDetailsRowKind::kInvalid;
    }
}

int AvatarDetailsPanel::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout,
    // teleport, friends, region, and chat panels. The +1e-9
    // is load-bearing: 1.0 - 0.8 is 0.19999999999999996 in
    // binary floating point, so (1.0 - 0.8) * 5 lands just
    // under 1.0 and would map a click exactly on the 4/5
    // boundary to the row above it instead of the row below;
    // the epsilon (1e-10 m on the panel at most) puts exact
    // decimal boundaries back on their documented row.
    int row = static_cast<int>((1.0 - v) * count + 1e-9);
    if (row >= count) row = count - 1;
    return row;
}

std::string AvatarDetailsPanel::row_label(int row) const {
    if (!valid_) return "";
    AvatarPresence record;
    const bool present = presence(&record);
    switch (row_kind(row)) {
        case AvatarDetailsRowKind::kName:
            // The stored name survives the avatar leaving;
            // "(left)" says the record is gone, not the name.
            return present ? "Name: " + name_
                           : "Name: " + name_ + " (left)";
        case AvatarDetailsRowKind::kDistance: {
            if (!present) return "Distance: —";
            char buffer[256];
            std::snprintf(buffer, sizeof(buffer), "Distance: %.1f m",
                          distance_to(record));
            return buffer;
        }
        case AvatarDetailsRowKind::kSpeaking:
            if (!present) return "Speaking: —";
            return record.speaking ? "Speaking: yes" : "Speaking: no";
        case AvatarDetailsRowKind::kMute:
            return roster_->is_muted(agent_id_) ? "Unmute" : "Mute";
        case AvatarDetailsRowKind::kClose:
            return "Close";
        case AvatarDetailsRowKind::kInvalid:
            return "";
    }
    return "";
}

void AvatarDetailsPanel::refresh() {
    if (!valid_) return;
    panel_.height_m =
        static_cast<double>(row_count()) * kAvatarDetailsRowHeightM;
}

bool AvatarDetailsPanel::handle_click(double u, double v) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "panel is hidden";
        return false;
    }
    if (agent_id_.empty()) {
        last_error_ = "no subject open";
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
        case AvatarDetailsRowKind::kName:
        case AvatarDetailsRowKind::kDistance:
        case AvatarDetailsRowKind::kSpeaking:
            last_error_ = "info rows are read-only";
            return false;
        case AvatarDetailsRowKind::kMute: {
            // The mute toggle works even after the avatar
            // left: the roster's mute set survives leaves,
            // and muting an absent id sticks (the M4 rule).
            AvatarDetailsEvent event;
            event.agent_id = agent_id_;
            event.name = name_;
            if (roster_->is_muted(agent_id_)) {
                if (!roster_->unmute(agent_id_)) {
                    last_error_ = roster_->last_error();
                    return false;
                }
                event.kind = AvatarDetailsEventKind::kUnmuted;
            } else {
                if (!roster_->mute(agent_id_)) {
                    last_error_ = roster_->last_error();
                    return false;
                }
                event.kind = AvatarDetailsEventKind::kMuted;
            }
            events_.push_back(event);
            return true;
        }
        case AvatarDetailsRowKind::kClose: {
            visible_ = false;
            AvatarDetailsEvent event;
            event.kind = AvatarDetailsEventKind::kClosed;
            event.agent_id = agent_id_;
            event.name = name_;
            events_.push_back(event);
            return true;
        }
        case AvatarDetailsRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool AvatarDetailsPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

bool AvatarDetailsPanel::toggle_mute() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (agent_id_.empty()) {
        last_error_ = "no subject open";
        return false;
    }
    AvatarDetailsEvent event;
    event.agent_id = agent_id_;
    event.name = name_;
    if (roster_->is_muted(agent_id_)) {
        if (!roster_->unmute(agent_id_)) {
            last_error_ = roster_->last_error();
            return false;
        }
        event.kind = AvatarDetailsEventKind::kUnmuted;
    } else {
        if (!roster_->mute(agent_id_)) {
            last_error_ = roster_->last_error();
            return false;
        }
        event.kind = AvatarDetailsEventKind::kMuted;
    }
    events_.push_back(event);
    return true;
}

std::string AvatarDetailsPanel::summary_line() const {
    if (!valid_) return "details: invalid";
    if (agent_id_.empty()) return "details: none";
    AvatarPresence presence;
    if (!this->presence(&presence)) return name_ + " (left)";
    char buffer[256];
    std::snprintf(buffer, sizeof(buffer), "%s — %.1f m", name_.c_str(),
                  distance_to(presence));
    std::string line(buffer);
    if (presence.speaking) line += ", speaking";
    if (roster_->is_muted(agent_id_)) line += ", muted";
    return line;
}

}  // namespace lpoculus
