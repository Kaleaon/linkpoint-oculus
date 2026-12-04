// xr_settings_panel.cpp — M7 in-VR settings panel (see
// xr_settings_panel.h).
#include "linkpoint_oculus/xr_settings_panel.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {

// The snap angles the panel cycles through, in order.
constexpr double kSnapAngles[] = {15.0, 30.0, 45.0, 90.0};
// The vignette strengths the panel cycles through, in order.
constexpr double kVignetteSteps[] = {0.0, 0.25, 0.5, 0.75, 1.0};

double next_snap_angle(double current_deg) {
    for (std::size_t i = 0; i < 4; ++i) {
        if (kSnapAngles[i] == current_deg) {
            return kSnapAngles[(i + 1) % 4];
        }
    }
    return 45.0;
}

double next_vignette(double current) {
    for (std::size_t i = 0; i < 5; ++i) {
        if (kVignetteSteps[i] == current) {
            return kVignetteSteps[(i + 1) % 5];
        }
    }
    return 0.0;
}

}  // namespace

UiPanel default_settings_panel(int panel_id) {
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
    panel.height_m = 0.7;
    return panel;
}

const char* SettingsPanel::event_name(SettingsPanelEventKind kind) {
    switch (kind) {
        case SettingsPanelEventKind::kSettingChanged:
            return "setting_changed";
        case SettingsPanelEventKind::kReset:
            return "reset";
    }
    return "unknown";
}

const char* SettingsPanel::row_name(SettingsPanelRow row) {
    switch (row) {
        case SettingsPanelRow::kTurnMode: return "turn_mode";
        case SettingsPanelRow::kSnapAngle: return "snap_angle";
        case SettingsPanelRow::kLocomotion: return "locomotion";
        case SettingsPanelRow::kPosture: return "posture";
        case SettingsPanelRow::kWalkSpeed: return "walk_speed";
        case SettingsPanelRow::kVignette: return "vignette";
        case SettingsPanelRow::kReset: return "reset";
    }
    return "unknown";
}

SettingsPanel::SettingsPanel(ComfortSettings* settings, const UiPanel& panel)
    : settings_(settings), panel_(panel) {
    if (settings_ == nullptr) {
        last_error_ = "settings must not be null";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
}

SettingsPanel::SettingsPanel(ComfortSettings* settings)
    : SettingsPanel(settings, default_settings_panel()) {}

int SettingsPanel::row_at(double v) {
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is
    // v in (6/7, 1], row 6 is v in [0, 1/7). A click
    // exactly on a boundary belongs to the row below it.
    // The +1e-9 is load-bearing: 1.0 - 1.0/7.0 is one ulp
    // below 6.0/7.0, so (1.0 - v) * 7 lands just under 1.0
    // and would map a click exactly on the 6/7 boundary to
    // the row above it instead of the row below; the
    // epsilon (1e-10 m on the panel at most) puts exact
    // decimal boundaries back on their documented row —
    // the same fix as the teleport and onboarding panels.
    int row = static_cast<int>((1.0 - v) * kSettingsPanelRowCount + 1e-9);
    if (row >= kSettingsPanelRowCount) row = kSettingsPanelRowCount - 1;
    return row;
}

std::string SettingsPanel::row_label(int row) const {
    if (!valid_ || row < 0 || row >= kSettingsPanelRowCount) return "";
    const ComfortSettingsValues& v = settings_->values();
    char buf[64];
    switch (static_cast<SettingsPanelRow>(row)) {
        case SettingsPanelRow::kTurnMode:
            return std::string("Turn mode: ") +
                   turn_mode_name(v.turn_mode);
        case SettingsPanelRow::kSnapAngle:
            std::snprintf(buf, sizeof(buf), "Snap angle: %.0f deg",
                          v.snap_turn_angle_deg);
            return buf;
        case SettingsPanelRow::kLocomotion:
            return std::string("Locomotion: ") +
                   locomotion_mode_name(v.locomotion_mode);
        case SettingsPanelRow::kPosture:
            return v.seated ? "Posture: seated" : "Posture: standing";
        case SettingsPanelRow::kWalkSpeed:
            std::snprintf(buf, sizeof(buf), "Walk speed: %.1f m/s",
                          v.walk_speed_m_s);
            return buf;
        case SettingsPanelRow::kVignette:
            std::snprintf(buf, sizeof(buf), "Vignette: %.2f",
                          v.vignette_strength);
            return buf;
        case SettingsPanelRow::kReset:
            return "Reset to defaults";
    }
    return "";
}

void SettingsPanel::forward_events() {
    events_.clear();
    for (const ComfortEvent& e : settings_->events()) {
        SettingsPanelEventKind kind =
            e.kind == ComfortEventKind::kReset
                ? SettingsPanelEventKind::kReset
                : SettingsPanelEventKind::kSettingChanged;
        events_.push_back(SettingsPanelEvent{kind, e.setting, e.value});
    }
}

bool SettingsPanel::apply_row(int row) {
    const ComfortSettingsValues& v = settings_->values();
    bool ok = false;
    switch (static_cast<SettingsPanelRow>(row)) {
        case SettingsPanelRow::kTurnMode:
            ok = settings_->set_turn_mode(
                v.turn_mode == TurnMode::kSnap ? TurnMode::kSmooth
                                               : TurnMode::kSnap);
            break;
        case SettingsPanelRow::kSnapAngle:
            ok = settings_->set_snap_turn_angle_deg(
                next_snap_angle(v.snap_turn_angle_deg));
            break;
        case SettingsPanelRow::kLocomotion:
            ok = settings_->set_locomotion_mode(
                v.locomotion_mode == LocomotionMode::kSmooth
                    ? LocomotionMode::kTeleport
                    : LocomotionMode::kSmooth);
            break;
        case SettingsPanelRow::kPosture:
            ok = settings_->set_seated(!v.seated);
            break;
        case SettingsPanelRow::kWalkSpeed: {
            double next = v.walk_speed_m_s + 0.5;
            if (next > 6.0) next = 0.5;
            ok = settings_->set_walk_speed_m_s(next);
            break;
        }
        case SettingsPanelRow::kVignette:
            ok = settings_->set_vignette_strength(
                next_vignette(v.vignette_strength));
            break;
        case SettingsPanelRow::kReset:
            settings_->reset();
            ok = true;
            break;
    }
    if (!ok) {
        last_error_ = settings_->last_error();
        events_.clear();
        return false;
    }
    forward_events();
    return true;
}

bool SettingsPanel::handle_click(double u, double v) {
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

bool SettingsPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

}  // namespace lpoculus
