// xr_nametag.cpp — M10 name-tag display options (see xr_nametag.h).
#include "linkpoint_oculus/xr_nametag.h"

#include <cmath>

namespace lpoculus {

bool valid_nametag_values(const NameTagOptionsValues& values) {
    if (!std::isfinite(values.max_distance_m) ||
        values.max_distance_m <= 0.0 ||
        values.max_distance_m > 1000.0) {
        return false;
    }
    return true;
}

NameTagOptionsValues default_nametag_values() {
    return NameTagOptionsValues{};
}

const char* NameTagOptions::event_name(NameTagEventKind kind) {
    switch (kind) {
        case NameTagEventKind::kSettingChanged: return "setting_changed";
        case NameTagEventKind::kReset: return "reset";
    }
    return "unknown";
}

bool NameTagOptions::set_show_tags(bool show) {
    events_.clear();
    values_.show_tags = show;
    events_.push_back(NameTagEvent{NameTagEventKind::kSettingChanged,
                                  "show_tags", show ? 1.0 : 0.0});
    return true;
}

bool NameTagOptions::set_max_distance_m(double distance_m) {
    events_.clear();
    if (!std::isfinite(distance_m) || distance_m <= 0.0 ||
        distance_m > 1000.0) {
        last_error_ = "tag distance must be 0 to 1000 m";
        return false;
    }
    values_.max_distance_m = distance_m;
    events_.push_back(NameTagEvent{NameTagEventKind::kSettingChanged,
                                  "max_distance_m", distance_m});
    return true;
}

bool NameTagOptions::set_speaking_highlight(bool highlight) {
    events_.clear();
    values_.speaking_highlight = highlight;
    events_.push_back(NameTagEvent{NameTagEventKind::kSettingChanged,
                                  "speaking_highlight",
                                  highlight ? 1.0 : 0.0});
    return true;
}

void NameTagOptions::reset() {
    events_.clear();
    values_ = default_nametag_values();
    events_.push_back(NameTagEvent{NameTagEventKind::kReset, "", 0.0});
}

bool NameTagOptions::is_default() const {
    const NameTagOptionsValues def = default_nametag_values();
    return values_.show_tags == def.show_tags &&
           values_.max_distance_m == def.max_distance_m &&
           values_.speaking_highlight == def.speaking_highlight;
}

bool NameTagOptions::tag_state_for(const SocialRoster& roster,
                                   const std::string& agent_id,
                                   const double head_position[3],
                                   const double head_orientation[4],
                                   NameTagState* out) const {
    if (!out) {
        last_error_ = "out must not be null";
        return false;
    }
    // Hidden tags hide everything: no visibility check, no
    // highlight — and no roster error to report, because the
    // decision was made before the roster was consulted.
    if (!values_.show_tags) {
        *out = NameTagState{};
        return true;
    }
    bool in_range = false;
    if (!roster.nametag_visible_at(agent_id, head_position,
                                   head_orientation,
                                   values_.max_distance_m, &in_range)) {
        last_error_ = roster.last_error();
        return false;
    }
    NameTagState state;
    state.visible = in_range;
    if (state.visible && values_.speaking_highlight) {
        AvatarPresence presence;
        if (roster.get(agent_id, &presence)) {
            state.highlighted = presence.speaking;
        }
    }
    *out = state;
    return true;
}

}  // namespace lpoculus
