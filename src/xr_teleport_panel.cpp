// xr_teleport_panel.cpp — M7 quick teleport panel (see
// xr_teleport_panel.h).
#include "linkpoint_oculus/xr_teleport_panel.h"

#include <cmath>

namespace lpoculus {

UiPanel default_teleport_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kTeleportPanelWidthM;
    // Two rows with an empty store (Home + Close); refresh()
    // grows it as landmarks are added.
    panel.height_m = 2.0 * kTeleportPanelRowHeightM;
    return panel;
}

const char* TeleportPanel::event_name(TeleportPanelEventKind kind) {
    switch (kind) {
        case TeleportPanelEventKind::kTeleported:
            return "teleported";
        case TeleportPanelEventKind::kClosed:
            return "closed";
        case TeleportPanelEventKind::kWentBack:
            return "went-back";
        case TeleportPanelEventKind::kWentForward:
            return "went-forward";
    }
    return "unknown";
}

const char* TeleportPanel::row_kind_name(TeleportPanelRowKind kind) {
    switch (kind) {
        case TeleportPanelRowKind::kHome:
            return "home";
        case TeleportPanelRowKind::kLandmark:
            return "landmark";
        case TeleportPanelRowKind::kClose:
            return "close";
        case TeleportPanelRowKind::kBack:
            return "back";
        case TeleportPanelRowKind::kForward:
            return "forward";
        case TeleportPanelRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

TeleportPanel::TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                             TeleportHistory* history,
                             const UiPanel& panel)
    : store_(store), rig_(rig), panel_(panel) {
    if (store_ == nullptr) {
        last_error_ = "landmark store must not be null";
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
    // A null or invalid history leaves the panel unwired:
    // the history's own validity never changes after
    // construction, so this decision stays correct for the
    // panel's life.
    history_ = (history != nullptr && history->is_valid()) ? history
                                                           : nullptr;
    valid_ = true;
    refresh();
}

TeleportPanel::TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                             TeleportHistory* history)
    : TeleportPanel(store, rig, history, default_teleport_panel()) {}

TeleportPanel::TeleportPanel(LandmarkStore* store, AvatarRig* rig,
                             const UiPanel& panel)
    : TeleportPanel(store, rig, nullptr, panel) {}

TeleportPanel::TeleportPanel(LandmarkStore* store, AvatarRig* rig)
    : TeleportPanel(store, rig, default_teleport_panel()) {}

void TeleportPanel::set_history(TeleportHistory* history) {
    history_ = (history != nullptr && history->is_valid()) ? history
                                                           : nullptr;
}

int TeleportPanel::row_count() const {
    if (!valid_) return 0;
    // Home + one row per landmark + Close, plus Back and
    // Forward when a history is wired. The store's count
    // fits in an int: it is capped at 4096 by its config.
    return 2 + static_cast<int>(store_->count()) + (history_ ? 2 : 0);
}

TeleportPanelRowKind TeleportPanel::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return TeleportPanelRowKind::kInvalid;
    }
    if (row == 0) return TeleportPanelRowKind::kHome;
    if (row == count - 1) return TeleportPanelRowKind::kClose;
    if (history_ != nullptr) {
        if (row == 1) return TeleportPanelRowKind::kBack;
        if (row == 2) return TeleportPanelRowKind::kForward;
    }
    return TeleportPanelRowKind::kLandmark;
}

int TeleportPanel::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings and logout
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

bool TeleportPanel::landmark_for_row(int row, Landmark* out) const {
    if (out == nullptr) return false;
    if (row_kind(row) != TeleportPanelRowKind::kLandmark) return false;
    // Landmark rows start after Home — or after Home, Back,
    // Forward when a history is wired — in the store's order
    // (name ascending, id breaks ties).
    const std::vector<Landmark> landmarks = store_->landmarks();
    const std::size_t index =
        static_cast<std::size_t>(row - landmark_row_offset());
    if (index >= landmarks.size()) return false;
    *out = landmarks[index];
    return true;
}

std::string TeleportPanel::row_label(int row) const {
    if (!valid_) return "";
    switch (row_kind(row)) {
        case TeleportPanelRowKind::kHome:
            return "Home";
        case TeleportPanelRowKind::kBack:
            return "Back";
        case TeleportPanelRowKind::kForward:
            return "Forward";
        case TeleportPanelRowKind::kClose:
            return "Close";
        case TeleportPanelRowKind::kLandmark: {
            Landmark landmark;
            if (!landmark_for_row(row, &landmark)) return "";
            return landmark.name;
        }
        case TeleportPanelRowKind::kInvalid:
            return "";
    }
    return "";
}

void TeleportPanel::refresh() {
    if (!valid_) return;
    panel_.height_m =
        static_cast<double>(row_count()) * kTeleportPanelRowHeightM;
}

bool TeleportPanel::set_home(const double feet[3], double yaw_degrees) {
    if (feet == nullptr) {
        last_error_ = "home feet must not be null";
        return false;
    }
    if (!std::isfinite(feet[0]) || !std::isfinite(feet[1]) ||
        !std::isfinite(feet[2]) || !std::isfinite(yaw_degrees)) {
        last_error_ = "home feet and yaw must be finite";
        return false;
    }
    home_feet_[0] = feet[0];
    home_feet_[1] = feet[1];
    home_feet_[2] = feet[2];
    home_yaw_degrees_ = yaw_degrees;
    return true;
}

bool TeleportPanel::teleport_to(const double feet[3], double yaw_degrees,
                                const std::string& name) {
    // AvatarRig::reset() is the rig's own repositioning call:
    // feet exactly as given (a landmark's z is kept — SL
    // landmarks can sit on an elevated platform), yaw as
    // given. It refuses non-finite input, leaving the rig
    // untouched.
    //
    // The departure is read before the move and recorded
    // only once the move has succeeded: a refused move
    // records nothing, so Back never returns the wearer to
    // a position they never left. record() itself cannot
    // fail here — the history is valid by construction and
    // the rig's feet and yaw are always finite — but a
    // failure would not undo the move, which is the primary
    // action; the history is best-effort wiring around it.
    const double departure[3] = {rig_->feet()[0], rig_->feet()[1],
                                 rig_->feet()[2]};
    const double departure_yaw = rig_->yaw_degrees();
    if (!rig_->reset(feet, yaw_degrees)) {
        last_error_ = rig_->last_error();
        events_.clear();
        return false;
    }
    if (history_ != nullptr) {
        history_->record(departure, departure_yaw);
    }
    TeleportPanelEvent event;
    event.kind = TeleportPanelEventKind::kTeleported;
    event.name = name;
    event.position[0] = feet[0];
    event.position[1] = feet[1];
    event.position[2] = feet[2];
    events_.push_back(event);
    return true;
}

bool TeleportPanel::history_step(bool go_forward) {
    // History navigation, not a new teleport: the history
    // moves the rig itself through AvatarRig::reset(), and
    // nothing is recorded — recording a Back would corrupt
    // the stacks (the next Back would undo it). An empty
    // stack is refused with the rig untouched.
    const bool moved =
        go_forward ? history_->forward() : history_->back();
    if (!moved) {
        last_error_ = history_->last_error();
        return false;
    }
    TeleportPanelEvent event;
    event.kind = go_forward ? TeleportPanelEventKind::kWentForward
                            : TeleportPanelEventKind::kWentBack;
    event.name = go_forward ? "Forward" : "Back";
    event.position[0] = rig_->feet()[0];
    event.position[1] = rig_->feet()[1];
    event.position[2] = rig_->feet()[2];
    events_.push_back(event);
    return true;
}

bool TeleportPanel::handle_click(double u, double v) {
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
        case TeleportPanelRowKind::kHome:
            return teleport_to(home_feet_, home_yaw_degrees_, "Home");
        case TeleportPanelRowKind::kBack:
            return history_step(false);
        case TeleportPanelRowKind::kForward:
            return history_step(true);
        case TeleportPanelRowKind::kLandmark: {
            Landmark landmark;
            if (!landmark_for_row(row, &landmark)) {
                last_error_ = "landmark row no longer exists";
                return false;
            }
            // A landmark teleport keeps the wearer's yaw;
            // only the feet move.
            return teleport_to(landmark.position, rig_->yaw_degrees(),
                               landmark.name);
        }
        case TeleportPanelRowKind::kClose: {
            visible_ = false;
            TeleportPanelEvent event;
            event.kind = TeleportPanelEventKind::kClosed;
            events_.push_back(event);
            return true;
        }
        case TeleportPanelRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool TeleportPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

}  // namespace lpoculus
