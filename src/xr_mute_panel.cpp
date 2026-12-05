// xr_mute_panel.cpp — M9 mute / block panel (see
// xr_mute_panel.h).
#include "linkpoint_oculus/xr_mute_panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lpoculus {

bool valid_mute_panel_config(const MutePanelConfig& cfg) {
    return cfg.max_rows >= 1 && cfg.max_rows <= 512;
}

UiPanel default_mute_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kMutePanelWidthM;
    // One row with an empty mute set (Close only); refresh()
    // grows it as avatars are muted.
    panel.height_m = 1.0 * kMutePanelRowHeightM;
    return panel;
}

const char* MutePanel::event_name(MutePanelEventKind kind) {
    switch (kind) {
        case MutePanelEventKind::kUnmuted:
            return "unmuted";
        case MutePanelEventKind::kUnmutedAll:
            return "unmuted_all";
        case MutePanelEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* MutePanel::row_kind_name(MutePanelRowKind kind) {
    switch (kind) {
        case MutePanelRowKind::kMuted:
            return "muted";
        case MutePanelRowKind::kUnmuteAll:
            return "unmute_all";
        case MutePanelRowKind::kClose:
            return "close";
        case MutePanelRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

MutePanel::MutePanel(SocialRoster* roster, const UiPanel& panel,
                     const MutePanelConfig& config)
    : roster_(roster), panel_(panel), config_(config) {
    if (roster_ == nullptr) {
        last_error_ = "roster must not be null";
        return;
    }
    if (!valid_mute_panel_config(config_)) {
        last_error_ = "invalid mute panel config";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
    refresh();
}

MutePanel::MutePanel(SocialRoster* roster,
                     const MutePanelConfig& config)
    : MutePanel(roster, default_mute_panel(), config) {}

bool MutePanel::muted_row_ids(std::vector<std::string>* out) const {
    if (out == nullptr) return false;
    std::vector<std::string> ids;
    if (!sorted_muted_ids(&ids)) return false;
    out->clear();
    for (std::size_t i = 0; i < ids.size() && i < config_.max_rows;
         ++i) {
        out->push_back(ids[i]);
    }
    return true;
}

bool MutePanel::sorted_muted_ids(std::vector<std::string>* out) const {
    if (out == nullptr) return false;
    // The roster's muted_ids() is the mute set in mute
    // order; the panel sorts by the name shown on the row
    // (display name when listed, agent id when left), ties
    // by id. muted_row_ids() applies the display cap on top
    // of this; the summary line lists the whole set.
    std::vector<std::string> ids;
    if (!roster_->muted_ids(&ids)) {
        last_error_ = roster_->last_error();
        return false;
    }
    struct Scored {
        std::string id;
        std::string sort_key;
    };
    std::vector<Scored> scored;
    for (const std::string& id : ids) {
        Scored item;
        item.id = id;
        AvatarPresence presence;
        if (roster_->get(id, &presence)) {
            item.sort_key = presence.display_name;
        } else {
            // Left since they were muted: sort by id, and
            // the row shows the id + " (left)".
            item.sort_key = id;
        }
        scored.push_back(std::move(item));
    }
    std::sort(scored.begin(), scored.end(),
              [](const Scored& a, const Scored& b) {
                  if (a.sort_key != b.sort_key) {
                      return a.sort_key < b.sort_key;
                  }
                  return a.id < b.id;
              });
    out->clear();
    for (const Scored& item : scored) out->push_back(item.id);
    return true;
}

bool MutePanel::row_name(const std::string& agent_id,
                         std::string* out) const {
    if (out == nullptr) return false;
    if (!roster_->is_muted(agent_id)) return false;
    AvatarPresence presence;
    if (roster_->get(agent_id, &presence)) {
        *out = presence.display_name;
        return true;
    }
    *out = agent_id;
    return true;
}

int MutePanel::row_count() const {
    if (!valid_) return 0;
    // One row per listed muted avatar, plus Unmute all
    // when at least one avatar is muted, plus Close. A
    // failed roster lookup degrades to Close only rather
    // than an empty panel — the wearer can still close it.
    std::vector<std::string> ids;
    if (!muted_row_ids(&ids)) return 1;
    int count = static_cast<int>(ids.size()) + 1;  // + Close
    if (!ids.empty()) count += 1;                  // + Unmute all
    return count;
}

MutePanelRowKind MutePanel::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return MutePanelRowKind::kInvalid;
    }
    if (row == count - 1) return MutePanelRowKind::kClose;
    // With at least one muted avatar the row above Close is
    // Unmute all; with an empty mute set there is no such
    // row (row_count() is 1, the Close row).
    if (count >= 3 && row == count - 2) {
        return MutePanelRowKind::kUnmuteAll;
    }
    return MutePanelRowKind::kMuted;
}

int MutePanel::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout,
    // teleport, friends, region, chat, and details panels.
    // The +1e-9 is load-bearing: 1.0 - 0.8 is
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

std::string MutePanel::row_label(int row) const {
    if (!valid_) return "";
    switch (row_kind(row)) {
        case MutePanelRowKind::kClose:
            return "Close";
        case MutePanelRowKind::kUnmuteAll:
            return "Unmute all";
        case MutePanelRowKind::kMuted: {
            std::vector<std::string> ids;
            if (!muted_row_ids(&ids)) return "";
            const std::size_t index = static_cast<std::size_t>(row);
            if (index >= ids.size()) return "";
            std::string name;
            if (!row_name(ids[index], &name)) return "";
            // A muted avatar who left shows their id + the
            // "(left)" marker, like the details panel's
            // name row; a listed avatar shows the display
            // name.
            if (!roster_->has(ids[index])) {
                return name + " (left)";
            }
            return name;
        }
        case MutePanelRowKind::kInvalid:
            return "";
    }
    return "";
}

void MutePanel::refresh() {
    if (!valid_) return;
    panel_.height_m =
        static_cast<double>(row_count()) * kMutePanelRowHeightM;
}

bool MutePanel::handle_click(double u, double v) {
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
        case MutePanelRowKind::kMuted: {
            std::vector<std::string> ids;
            if (!muted_row_ids(&ids)) {
                last_error_ = roster_->last_error();
                return false;
            }
            const std::size_t index = static_cast<std::size_t>(row);
            if (index >= ids.size()) {
                last_error_ = "muted row no longer exists";
                return false;
            }
            // Unmuted elsewhere between the draw and the
            // click: unmute_one refuses rather than
            // inventing an unmute.
            return unmute_one(ids[index]);
        }
        case MutePanelRowKind::kUnmuteAll: {
            return unmute_everything();
        }
        case MutePanelRowKind::kClose: {
            visible_ = false;
            MutePanelEvent event;
            event.kind = MutePanelEventKind::kClosed;
            events_.push_back(event);
            return true;
        }
        case MutePanelRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool MutePanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

bool MutePanel::unmute_one(const std::string& agent_id) {
    std::string name;
    if (!row_name(agent_id, &name)) {
        last_error_ = "avatar is not muted";
        return false;
    }
    if (!roster_->unmute(agent_id)) {
        last_error_ = roster_->last_error();
        return false;
    }
    MutePanelEvent event;
    event.kind = MutePanelEventKind::kUnmuted;
    event.agent_id = agent_id;
    event.name = name;
    events_.push_back(event);
    return true;
}

bool MutePanel::unmute_everything() {
    // Unmute the whole set, including avatars past the
    // display cap. The count is the avatars actually
    // unmuted — a roster unmute can only fail for an id
    // that stopped being muted, which cannot happen for
    // ids read from the set a moment ago, but the count
    // stays honest either way.
    std::vector<std::string> ids;
    if (!roster_->muted_ids(&ids)) {
        last_error_ = roster_->last_error();
        return false;
    }
    if (ids.empty()) {
        last_error_ = "nothing muted";
        return false;
    }
    std::size_t unmuted = 0;
    for (const std::string& id : ids) {
        if (roster_->unmute(id)) ++unmuted;
    }
    if (unmuted == 0) {
        last_error_ = "nothing muted";
        return false;
    }
    MutePanelEvent event;
    event.kind = MutePanelEventKind::kUnmutedAll;
    event.count = unmuted;
    events_.push_back(event);
    return true;
}

bool MutePanel::unmute_avatar(const std::string& agent_id) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (agent_id.empty()) {
        last_error_ = "avatar is not muted";
        return false;
    }
    // A direct action, not a click: visibility gates
    // clicks, not the mute state, so a hidden panel still
    // unmutes — and an avatar past the display cap, who
    // has no row to click, unmutes the same way.
    return unmute_one(agent_id);
}

bool MutePanel::unmute_all() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    // A direct action, not a click: the same unmute as the
    // Unmute-all row, without the row — the whole set,
    // including avatars past the display cap, whether or
    // not the panel is visible.
    return unmute_everything();
}

std::string MutePanel::summary_line() const {
    if (!valid_) return "mute panel: invalid";
    std::vector<std::string> ids;
    if (!sorted_muted_ids(&ids)) return "mute panel: invalid";
    if (ids.empty()) return "Muted: none";
    std::string line = "Muted: ";
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) line += ", ";
        std::string name;
        if (!row_name(ids[i], &name)) continue;
        line += name;
        if (!roster_->has(ids[i])) line += " (left)";
    }
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), " (%zu)", ids.size());
    line += buffer;
    return line;
}

}  // namespace lpoculus
