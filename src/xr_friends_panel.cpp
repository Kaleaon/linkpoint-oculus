// xr_friends_panel.cpp — M8 nearby / friends panel (see
// xr_friends_panel.h).
#include "linkpoint_oculus/xr_friends_panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The roster cap is at most 512 (valid_social_config), so
// asking nearest() for 512 ids enumerates the whole roster.
constexpr std::size_t kRosterEnumerateLimit = 512;
}  // namespace

bool valid_friends_panel_config(const FriendsPanelConfig& cfg) {
    return cfg.max_rows >= 1 && cfg.max_rows <= 512;
}

UiPanel default_friends_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kFriendsPanelWidthM;
    // One row with an empty roster (Close only); refresh()
    // grows it as avatars arrive.
    panel.height_m = 1.0 * kFriendsPanelRowHeightM;
    return panel;
}

const char* FriendsPanel::event_name(FriendsPanelEventKind kind) {
    switch (kind) {
        case FriendsPanelEventKind::kFaced:
            return "faced";
        case FriendsPanelEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* FriendsPanel::row_kind_name(FriendsPanelRowKind kind) {
    switch (kind) {
        case FriendsPanelRowKind::kAvatar:
            return "avatar";
        case FriendsPanelRowKind::kClose:
            return "close";
        case FriendsPanelRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

FriendsPanel::FriendsPanel(SocialRoster* roster, AvatarRig* rig,
                           const UiPanel& panel,
                           const FriendsPanelConfig& config)
    : roster_(roster), rig_(rig), panel_(panel), config_(config) {
    if (roster_ == nullptr) {
        last_error_ = "roster must not be null";
        return;
    }
    if (rig_ == nullptr) {
        last_error_ = "rig must not be null";
        return;
    }
    if (!valid_friends_panel_config(config_)) {
        last_error_ = "invalid friends panel config";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
    refresh();
}

FriendsPanel::FriendsPanel(SocialRoster* roster, AvatarRig* rig,
                           const FriendsPanelConfig& config)
    : FriendsPanel(roster, rig, default_friends_panel(), config) {}

bool FriendsPanel::avatar_ids(std::vector<std::string>* out) const {
    if (out == nullptr) return false;
    // Enumerate the whole roster through nearest() (its 3D
    // ordering is irrelevant here — the panel re-sorts by
    // ground distance, like the radar), then keep the nearest
    // max_rows by the ground-plane distance from the rig's
    // feet, ties by id. A record that vanished between the
    // enumerate and the read-back is skipped.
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
    for (std::size_t i = 0; i < scored.size() && i < config_.max_rows;
         ++i) {
        out->push_back(scored[i].id);
    }
    return true;
}

int FriendsPanel::row_count() const {
    if (!valid_) return 0;
    // One row per listed avatar plus Close. A failed roster
    // lookup degrades to Close only rather than an empty
    // panel — the wearer can still close it.
    std::vector<std::string> ids;
    if (!avatar_ids(&ids)) return 1;
    return static_cast<int>(ids.size()) + 1;
}

FriendsPanelRowKind FriendsPanel::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return FriendsPanelRowKind::kInvalid;
    }
    if (row == count - 1) return FriendsPanelRowKind::kClose;
    return FriendsPanelRowKind::kAvatar;
}

int FriendsPanel::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout, and
    // teleport panels. The +1e-9 is load-bearing: 1.0 - 0.8 is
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

bool FriendsPanel::presence_for_row(int row, AvatarPresence* out) const {
    if (out == nullptr) return false;
    if (row_kind(row) != FriendsPanelRowKind::kAvatar) return false;
    // Avatar rows are 0..N-1 in the roster's nearest order.
    // The record is re-read live, so an avatar who left
    // since the panel was drawn is simply gone.
    std::vector<std::string> ids;
    if (!avatar_ids(&ids)) return false;
    const std::size_t index = static_cast<std::size_t>(row);
    if (index >= ids.size()) return false;
    return roster_->get(ids[index], out);
}

double FriendsPanel::distance_to(const AvatarPresence& presence) const {
    // Ground-plane distance (z ignored, like the radar): a
    // friends panel is a top-down who's-near list, and the
    // roster's positions are feet on the ground plane.
    const double dx = presence.position[0] - rig_->feet()[0];
    const double dy = presence.position[1] - rig_->feet()[1];
    return std::sqrt(dx * dx + dy * dy);
}

std::string FriendsPanel::row_label(int row) const {
    if (!valid_) return "";
    switch (row_kind(row)) {
        case FriendsPanelRowKind::kClose:
            return "Close";
        case FriendsPanelRowKind::kAvatar: {
            AvatarPresence presence;
            if (!presence_for_row(row, &presence)) return "";
            // "Ada — 12.3 m", with the speaking / mute
            // markers the roster reports. A muted avatar
            // never speaks, so the two never both show.
            char buffer[256];
            std::snprintf(buffer, sizeof(buffer), "%s — %.1f m",
                          presence.display_name.c_str(),
                          distance_to(presence));
            std::string label(buffer);
            if (presence.speaking) label += " [speaking]";
            if (roster_->is_muted(presence.agent_id)) label += " [muted]";
            return label;
        }
        case FriendsPanelRowKind::kInvalid:
            return "";
    }
    return "";
}

void FriendsPanel::refresh() {
    if (!valid_) return;
    panel_.height_m =
        static_cast<double>(row_count()) * kFriendsPanelRowHeightM;
}

bool FriendsPanel::face_avatar(const AvatarPresence& presence) {
    const double dx = presence.position[0] - rig_->feet()[0];
    const double dy = presence.position[1] - rig_->feet()[1];
    // An avatar standing exactly on the wearer's feet has
    // no direction to face: refuse rather than invent a
    // yaw. (1e-9 m is far below any real separation.)
    if (std::sqrt(dx * dx + dy * dy) < 1e-9) {
        last_error_ = "avatar is at the wearer's position";
        events_.clear();
        return false;
    }
    // atan2 returns (-180, 180]; normalise to [0, 360) so
    // the event carries the yaw the rig actually holds.
    double yaw_degrees = std::atan2(dy, dx) * 180.0 / 3.141592653589793;
    if (yaw_degrees < 0.0) yaw_degrees += 360.0;
    // AvatarRig::reset() is the rig's own repositioning
    // call: feet exactly as they are, yaw as computed. It
    // refuses non-finite input, leaving the rig untouched.
    if (!rig_->reset(rig_->feet(), yaw_degrees)) {
        last_error_ = rig_->last_error();
        events_.clear();
        return false;
    }
    FriendsPanelEvent event;
    event.kind = FriendsPanelEventKind::kFaced;
    event.agent_id = presence.agent_id;
    event.name = presence.display_name;
    event.yaw_degrees = rig_->yaw_degrees();
    events_.push_back(event);
    return true;
}

bool FriendsPanel::handle_click(double u, double v) {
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
        case FriendsPanelRowKind::kAvatar: {
            AvatarPresence presence;
            if (!presence_for_row(row, &presence)) {
                last_error_ = "avatar row no longer exists";
                return false;
            }
            // The wearer turns in place: the feet stay
            // where they are, only the yaw changes.
            return face_avatar(presence);
        }
        case FriendsPanelRowKind::kClose: {
            visible_ = false;
            FriendsPanelEvent event;
            event.kind = FriendsPanelEventKind::kClosed;
            events_.push_back(event);
            return true;
        }
        case FriendsPanelRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool FriendsPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

}  // namespace lpoculus
