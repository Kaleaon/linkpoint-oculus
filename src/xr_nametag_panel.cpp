// xr_nametag_panel.cpp — M10 name-tag options panel (see
// xr_nametag_panel.h).
#include "linkpoint_oculus/xr_nametag_panel.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {

// The tag distances the panel cycles through, in order.
constexpr double kTagDistances[] = {8.0, 16.0, 32.0, 64.0};

double next_tag_distance(double current_m) {
    for (std::size_t i = 0; i < 4; ++i) {
        if (kTagDistances[i] == current_m) {
            return kTagDistances[(i + 1) % 4];
        }
    }
    return 32.0;
}

}  // namespace

UiPanel default_nametag_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = 0.9;
    panel.height_m = 0.4;
    return panel;
}

const char* NameTagPanel::event_name(NameTagPanelEventKind kind) {
    switch (kind) {
        case NameTagPanelEventKind::kSettingChanged:
            return "setting_changed";
        case NameTagPanelEventKind::kReset: return "reset";
    }
    return "unknown";
}

const char* NameTagPanel::row_name(NameTagPanelRow row) {
    switch (row) {
        case NameTagPanelRow::kShowTags: return "show_tags";
        case NameTagPanelRow::kDistance: return "distance";
        case NameTagPanelRow::kHighlight: return "highlight";
        case NameTagPanelRow::kReset: return "reset";
    }
    return "unknown";
}

NameTagPanel::NameTagPanel(NameTagOptionsStore* store,
                           const UiPanel& panel)
    : store_(store), panel_(panel) {
    if (store_ == nullptr) {
        last_error_ = "store must not be null";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
}

NameTagPanel::NameTagPanel(NameTagOptionsStore* store)
    : NameTagPanel(store, default_nametag_panel()) {}

int NameTagPanel::row_at(double v) {
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is
    // v in (3/4, 1], row 3 is v in [0, 1/4). A click
    // exactly on a boundary belongs to the row below it.
    // The +1e-9 is load-bearing (see the M7.1 settings
    // panel): a decimal boundary can land one ulp below
    // its exact value, and the epsilon puts exact decimal
    // boundaries back on their documented row — 1e-10 m on
    // the panel at most.
    int row = static_cast<int>((1.0 - v) * kNameTagPanelRowCount + 1e-9);
    if (row >= kNameTagPanelRowCount) row = kNameTagPanelRowCount - 1;
    return row;
}

std::string NameTagPanel::row_label(int row) const {
    if (!valid_ || row < 0 || row >= kNameTagPanelRowCount) return "";
    const NameTagOptionsValues& v = store_->options().values();
    char buf[64];
    switch (static_cast<NameTagPanelRow>(row)) {
        case NameTagPanelRow::kShowTags:
            return v.show_tags ? "Name tags: shown" : "Name tags: hidden";
        case NameTagPanelRow::kDistance:
            std::snprintf(buf, sizeof(buf), "Tag distance: %.0f m",
                          v.max_distance_m);
            return buf;
        case NameTagPanelRow::kHighlight:
            return v.speaking_highlight ? "Speaking highlight: on"
                                        : "Speaking highlight: off";
        case NameTagPanelRow::kReset:
            return "Reset to defaults";
    }
    return "";
}

void NameTagPanel::forward_events() {
    events_.clear();
    for (const NameTagEvent& e : store_->options().events()) {
        NameTagPanelEventKind kind =
            e.kind == NameTagEventKind::kReset
                ? NameTagPanelEventKind::kReset
                : NameTagPanelEventKind::kSettingChanged;
        events_.push_back(NameTagPanelEvent{kind, e.setting, e.value});
    }
}

bool NameTagPanel::apply_row(int row) {
    // Every mutation goes through the store's setters, so
    // the click is persisted write-through exactly like
    // an app call — the store's setters are the only write
    // path, and the options' events they emit are what
    // forward_events() copies.
    const NameTagOptionsValues& v = store_->options().values();
    bool ok = false;
    switch (static_cast<NameTagPanelRow>(row)) {
        case NameTagPanelRow::kShowTags:
            ok = store_->set_show_tags(!v.show_tags);
            break;
        case NameTagPanelRow::kDistance:
            ok = store_->set_max_distance_m(
                next_tag_distance(v.max_distance_m));
            break;
        case NameTagPanelRow::kHighlight:
            ok = store_->set_speaking_highlight(
                !v.speaking_highlight);
            break;
        case NameTagPanelRow::kReset:
            store_->reset();
            ok = true;
            break;
    }
    if (!ok) {
        last_error_ = store_->options().last_error();
        events_.clear();
        return false;
    }
    forward_events();
    return true;
}

bool NameTagPanel::handle_click(double u, double v) {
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
    int row = row_at(v);
    if (row < 0) {
        last_error_ = "click v outside the panel";
        return false;
    }
    return apply_row(row);
}

bool NameTagPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

}  // namespace lpoculus
