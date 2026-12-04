// xr_help_panel.cpp — M10 in-VR help / controls reference
// panel (see xr_help_panel.h).
#include "linkpoint_oculus/xr_help_panel.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The five bindings, in display order. Row 1 is the default
// turn label; a panel built on live comfort settings renders
// that row from the settings instead.
const char* kBindings[] = {
    "Left stick — Move (forward / strafe)",
    "Right stick — Snap turn (45°)",
    "Squeeze + trigger (aim at ground) — Teleport",
    "Trigger — Click / select",
    "Squeeze + trigger (aim at object) — Object menu",
};
constexpr int kBindingCount = 5;
}  // namespace

int help_binding_count() { return kBindingCount; }

const char* help_binding_label(int index) {
    if (index < 0 || index >= kBindingCount) return nullptr;
    return kBindings[index];
}

UiPanel default_help_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kHelpPanelWidthM;
    // Five bindings + Close.
    panel.height_m = kHelpPanelRowCount * kHelpPanelRowHeightM;
    return panel;
}

const char* HelpPanel::event_name(HelpPanelEventKind kind) {
    switch (kind) {
        case HelpPanelEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* HelpPanel::row_kind_name(HelpPanelRowKind kind) {
    switch (kind) {
        case HelpPanelRowKind::kBinding:
            return "binding";
        case HelpPanelRowKind::kClose:
            return "close";
        case HelpPanelRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

HelpPanel::HelpPanel(const ComfortSettings* comfort,
                     const UiPanel& panel)
    : comfort_(comfort), panel_(panel) {
    // Read-only: the only thing that can be invalid is the
    // geometry. A null comfort pointer is fine — the turn
    // row shows the default.
    valid_ = valid_ui_panel(panel_);
}

HelpPanel::HelpPanel(const ComfortSettings* comfort)
    : HelpPanel(comfort, default_help_panel()) {}

HelpPanel::HelpPanel() : HelpPanel(nullptr, default_help_panel()) {}

int HelpPanel::row_count() const {
    return valid_ ? kHelpPanelRowCount : 0;
}

HelpPanelRowKind HelpPanel::row_kind(int row) const {
    if (!valid_ || row < 0 || row >= kHelpPanelRowCount) {
        return HelpPanelRowKind::kInvalid;
    }
    if (row == kHelpPanelCloseRow) {
        return HelpPanelRowKind::kClose;
    }
    return HelpPanelRowKind::kBinding;
}

int HelpPanel::row_at(double v) const {
    if (!valid_ || !std::isfinite(v) || v < 0.0 || v > 1.0) {
        return -1;
    }
    // A click exactly on a row boundary belongs to the row
    // below it (the higher index) — the same convention as
    // the settings, logout, teleport, friends, region, chat,
    // details, mute, scope, gesture picker, and canned
    // phrases panels. The +1e-9 is load-bearing: 1.0 - 0.8
    // is 0.19999999999999996 in binary floating point, so
    // (1.0 - v) * count lands just under the integer on an
    // exact decimal boundary.
    int row = static_cast<int>((1.0 - v) * kHelpPanelRowCount + 1e-9);
    if (row >= kHelpPanelRowCount) {
        row = kHelpPanelRowCount - 1;
    }
    return row;
}

std::string HelpPanel::turn_label() const {
    // No settings: the default. Otherwise the live turn
    // mode: the configured snap angle while snap turning,
    // "Smooth turn" while smooth (turn_step_deg is 0 then).
    // The snap angle is exactly 15 / 30 / 45 / 90, so the
    // int cast is exact.
    if (comfort_ == nullptr) {
        return kBindings[kHelpPanelTurnRow];
    }
    const double step = comfort_->turn_step_deg();
    if (step <= 0.0) {
        return "Right stick — Smooth turn";
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer),
                  "Right stick — Snap turn (%d°)",
                  static_cast<int>(step));
    return std::string(buffer);
}

std::string HelpPanel::row_label(int row) const {
    if (!valid_ || row < 0 || row >= kHelpPanelRowCount) {
        return "";
    }
    if (row == kHelpPanelCloseRow) {
        return "Close";
    }
    if (row == kHelpPanelTurnRow) {
        return turn_label();
    }
    const char* text = help_binding_label(row);
    return text == nullptr ? "" : text;
}

bool HelpPanel::handle_click(double u, double v, double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid help panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "help panel is hidden";
        return false;
    }
    if (!std::isfinite(u) || !std::isfinite(v)) {
        last_error_ = "click coordinates must be finite";
        return false;
    }
    if (v < 0.0 || v > 1.0) {
        last_error_ = "click is outside the panel";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    const int row = row_at(v);
    if (row < 0) {
        last_error_ = "click is outside the panel";
        return false;
    }
    if (row == kHelpPanelCloseRow) {
        visible_ = false;
        events_.push_back(
            HelpPanelEvent{HelpPanelEventKind::kClosed, "", now_s});
        return true;
    }
    // A binding row: read-only. A click here is a no-op
    // success with no event — the panel is a reference,
    // not a control.
    return true;
}

bool HelpPanel::handle_ui_event(const UiEvent& event, double now_s) {
    if (event.kind != UiEventKind::kClick ||
        event.panel_id != panel_.id) {
        return false;
    }
    return handle_click(event.u, event.v, now_s);
}

std::string HelpPanel::summary_line() const {
    if (!valid_) {
        return "help panel: invalid";
    }
    char buffer[96];
    if (comfort_ == nullptr || comfort_->turn_step_deg() > 0.0) {
        const int angle =
            comfort_ == nullptr
                ? 45
                : static_cast<int>(comfort_->turn_step_deg());
        std::snprintf(buffer, sizeof(buffer),
                      "Help: %d controls (snap turn %d°)",
                      kBindingCount, angle);
    } else {
        std::snprintf(buffer, sizeof(buffer),
                      "Help: %d controls (smooth turn)", kBindingCount);
    }
    return std::string(buffer);
}

}  // namespace lpoculus
