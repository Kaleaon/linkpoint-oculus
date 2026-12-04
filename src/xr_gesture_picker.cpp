// xr_gesture_picker.cpp — M10 gesture picker panel (see xr_gesture_picker.h).
#include "linkpoint_oculus/xr_gesture_picker.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The Stop row sits after the eight gesture rows; Close is
// the last row.
constexpr int kGestureRowCount = 8;
constexpr int kStopRow = 8;
constexpr int kCloseRow = 9;

// "Wave" from "wave": the display name capitalises the
// table's lowercase identifier. The buffer is the caller's
// (the longest name is "dance", 5 letters + NUL).
void capitalised_name(GestureKind kind, char* buffer, std::size_t size) {
    const char* name = gesture_name(kind);
    if (name == nullptr || name[0] == '\0' || size == 0) {
        if (size > 0) {
            buffer[0] = '\0';
        }
        return;
    }
    std::size_t i = 0;
    for (; name[i] != '\0' && i + 1 < size; ++i) {
        buffer[i] = (i == 0 && name[i] >= 'a' && name[i] <= 'z')
                        ? static_cast<char>(name[i] - 'a' + 'A')
                        : name[i];
    }
    buffer[i] = '\0';
}
}  // namespace

UiPanel default_gesture_picker_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kGesturePickerWidthM;
    // Eight gesture rows + Stop + Close.
    panel.height_m = kGesturePickerRowCount * kGesturePickerRowHeightM;
    return panel;
}

const char* GesturePickerPanel::event_name(GesturePickerEventKind kind) {
    switch (kind) {
        case GesturePickerEventKind::kGestureStarted:
            return "gesture-started";
        case GesturePickerEventKind::kGestureStopped:
            return "gesture-stopped";
        case GesturePickerEventKind::kGestureFinished:
            return "gesture-finished";
        case GesturePickerEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* GesturePickerPanel::row_kind_name(GesturePickerRowKind kind) {
    switch (kind) {
        case GesturePickerRowKind::kGesture:
            return "gesture";
        case GesturePickerRowKind::kStop:
            return "stop";
        case GesturePickerRowKind::kClose:
            return "close";
        case GesturePickerRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

GesturePickerPanel::GesturePickerPanel(GesturePlayer* player,
                                       const UiPanel& panel)
    : player_(player), panel_(panel) {
    valid_ = player_ != nullptr && valid_ui_panel(panel_);
}

GesturePickerPanel::GesturePickerPanel(GesturePlayer* player)
    : GesturePickerPanel(player, default_gesture_picker_panel()) {}

int GesturePickerPanel::row_count() const {
    return valid_ ? kGesturePickerRowCount : 0;
}

GesturePickerRowKind GesturePickerPanel::row_kind(int row) const {
    if (!valid_ || row < 0 || row >= kGesturePickerRowCount) {
        return GesturePickerRowKind::kInvalid;
    }
    if (row < kGestureRowCount) {
        return GesturePickerRowKind::kGesture;
    }
    if (row == kStopRow) {
        return GesturePickerRowKind::kStop;
    }
    return GesturePickerRowKind::kClose;
}

GestureKind GesturePickerPanel::gesture_for_row(int row) {
    if (row < 0 || row >= kGestureRowCount) {
        return GestureKind::kInvalid;
    }
    const std::vector<GestureKind> kinds = all_gestures();
    if (row >= static_cast<int>(kinds.size())) {
        return GestureKind::kInvalid;
    }
    return kinds[static_cast<std::size_t>(row)];
}

int GesturePickerPanel::row_at(double v) const {
    if (!valid_ || !std::isfinite(v) || v < 0.0 || v > 1.0) {
        return -1;
    }
    // A click exactly on a row boundary belongs to the row
    // below it (the higher index) — the same convention as
    // the settings, logout, teleport, friends, region, chat,
    // details, mute, and scope panels. The +1e-9 is
    // load-bearing: 1.0 - 0.8 is 0.19999999999999996 in binary
    // floating point, so (1.0 - v) * count lands just under
    // the integer on an exact decimal boundary.
    int row = static_cast<int>((1.0 - v) * kGesturePickerRowCount + 1e-9);
    if (row >= kGesturePickerRowCount) {
        row = kGesturePickerRowCount - 1;
    }
    return row;
}

std::string GesturePickerPanel::row_label(int row) const {
    if (!valid_ || row < 0 || row >= kGesturePickerRowCount) {
        return "";
    }
    if (row == kStopRow) {
        return "Stop gesture";
    }
    if (row == kCloseRow) {
        return "Close";
    }
    const GestureKind kind = gesture_for_row(row);
    GestureInfo info;
    if (!gesture_info(kind, &info)) {
        return "";
    }
    char name[16];
    capitalised_name(kind, name, sizeof(name));
    char buffer[64];
    if (info.looping) {
        std::snprintf(buffer, sizeof(buffer), "%s (looping)", name);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%s (%.1f s)", name,
                      info.default_duration_s);
    }
    std::string label(buffer);
    if (player_ != nullptr && player_->is_playing() &&
        player_->current_kind() == kind) {
        label += " [playing]";
    }
    return label;
}

bool GesturePickerPanel::tick(double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid gesture picker panel";
        return false;
    }
    if (!player_->tick(now_s)) {
        last_error_ = player_->last_error();
        return false;
    }
    // A one-shot gesture that ended on this tick surfaces
    // here, at the exact end time the player reports.
    for (const GestureEvent& event : player_->events()) {
        if (event.kind == GestureEventKind::kFinished) {
            events_.push_back(GesturePickerEvent{
                GesturePickerEventKind::kGestureFinished, event.gesture,
                event.at_s});
        }
    }
    return true;
}

GestureKind GesturePickerPanel::current_kind() const {
    if (!valid_ || player_ == nullptr) {
        return GestureKind::kInvalid;
    }
    return player_->current_kind();
}

bool GesturePickerPanel::is_playing() const {
    return valid_ && player_ != nullptr && player_->is_playing();
}

bool GesturePickerPanel::handle_click(double u, double v, double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid gesture picker panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "gesture picker panel is hidden";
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
    if (row == kCloseRow) {
        const GestureKind playing = player_->current_kind();
        visible_ = false;
        events_.push_back(GesturePickerEvent{
            GesturePickerEventKind::kClosed, playing, now_s});
        return true;
    }
    if (row == kStopRow) {
        if (!player_->is_playing()) {
            // Stopping while idle is a no-op success with no
            // event, like clicking the current scope.
            return true;
        }
        const GestureKind stopped = player_->current_kind();
        if (!player_->stop(now_s)) {
            last_error_ = player_->last_error();
            return false;
        }
        events_.push_back(GesturePickerEvent{
            GesturePickerEventKind::kGestureStopped, stopped, now_s});
        return true;
    }
    const GestureKind kind = gesture_for_row(row);
    if (!player_->start(kind, now_s)) {
        last_error_ = player_->last_error();
        return false;
    }
    events_.push_back(GesturePickerEvent{
        GesturePickerEventKind::kGestureStarted, kind, now_s});
    return true;
}

bool GesturePickerPanel::handle_ui_event(const UiEvent& event,
                                         double now_s) {
    if (event.kind != UiEventKind::kClick ||
        event.panel_id != panel_.id) {
        return false;
    }
    return handle_click(event.u, event.v, now_s);
}

std::string GesturePickerPanel::summary_line(double now_s) const {
    if (!valid_) {
        return "gesture panel: invalid";
    }
    return player_->summary_line(now_s);
}

}  // namespace lpoculus
