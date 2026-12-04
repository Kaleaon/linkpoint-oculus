// xr_region_panel.cpp — M8 region info panel (see
// xr_region_panel.h).
#include "linkpoint_oculus/xr_region_panel.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

UiPanel default_region_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kRegionPanelWidthM;
    panel.height_m =
        static_cast<double>(kRegionPanelRowCount) * kRegionPanelRowHeightM;
    return panel;
}

const char* RegionInfoPanel::event_name(RegionPanelEventKind kind) {
    switch (kind) {
        case RegionPanelEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* RegionInfoPanel::row_kind_name(RegionPanelRowKind kind) {
    switch (kind) {
        case RegionPanelRowKind::kRegion:
            return "region";
        case RegionPanelRowKind::kParcel:
            return "parcel";
        case RegionPanelRowKind::kOwner:
            return "owner";
        case RegionPanelRowKind::kPosition:
            return "position";
        case RegionPanelRowKind::kFacing:
            return "facing";
        case RegionPanelRowKind::kClose:
            return "close";
        case RegionPanelRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

RegionInfoPanel::RegionInfoPanel(AvatarRig* rig, const UiPanel& panel)
    : rig_(rig), panel_(panel) {
    if (rig_ == nullptr) {
        last_error_ = "rig must not be null";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
}

RegionInfoPanel::RegionInfoPanel(AvatarRig* rig)
    : RegionInfoPanel(rig, default_region_panel()) {}

int RegionInfoPanel::row_count() const {
    if (!valid_) return 0;
    return kRegionPanelRowCount;
}

RegionPanelRowKind RegionInfoPanel::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return RegionPanelRowKind::kInvalid;
    }
    // Rows are fixed: 0 region, 1 parcel, 2 owner, 3 position,
    // 4 facing, 5 (last) Close. The enum values are chosen to
    // match the row indices, so the cast is the mapping.
    if (row == count - 1) return RegionPanelRowKind::kClose;
    return static_cast<RegionPanelRowKind>(row);
}

int RegionInfoPanel::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout,
    // teleport, and friends panels. The +1e-9 is load-bearing:
    // 1.0 - 5.0/6.0 is 0.16666666666666663 in binary floating
    // point, so (1.0 - 5.0/6.0) * 6 lands just under 1.0 and
    // would map a click exactly on the 5/6 boundary to the
    // row above it instead of the row below; the epsilon
    // (1e-10 m on the panel at most) puts exact decimal
    // boundaries back on their documented row.
    int row = static_cast<int>((1.0 - v) * count + 1e-9);
    if (row >= count) row = count - 1;
    return row;
}

std::string RegionInfoPanel::row_label(int row) const {
    if (!valid_) return "";
    char buffer[512];
    switch (row_kind(row)) {
        case RegionPanelRowKind::kRegion:
            return "Region: " +
                   (info_.region_name.empty() ? std::string("—")
                                              : info_.region_name);
        case RegionPanelRowKind::kParcel:
            return "Parcel: " +
                   (info_.parcel_name.empty() ? std::string("—")
                                              : info_.parcel_name);
        case RegionPanelRowKind::kOwner:
            return "Owner: " +
                   (info_.parcel_owner.empty() ? std::string("—")
                                               : info_.parcel_owner);
        case RegionPanelRowKind::kPosition: {
            const double* feet = rig_->feet();
            std::snprintf(buffer, sizeof(buffer), "Position: (%.1f, %.1f, %.1f)",
                          feet[0], feet[1], feet[2]);
            return std::string(buffer);
        }
        case RegionPanelRowKind::kFacing: {
            std::snprintf(buffer, sizeof(buffer), "Facing: %.1f deg",
                          rig_->yaw_degrees());
            return std::string(buffer);
        }
        case RegionPanelRowKind::kClose:
            return "Close";
        case RegionPanelRowKind::kInvalid:
            return "";
    }
    return "";
}

bool RegionInfoPanel::set_region_info(const RegionInfo& info) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    info_ = info;
    return true;
}

void RegionInfoPanel::clear() { info_ = RegionInfo(); }

std::string RegionInfoPanel::summary_line() const {
    if (!valid_) return "region: no data";
    if (!info_.has_data()) return "region: no data";
    const double* feet = rig_->feet();
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "region: %s — %s (%.1f, %.1f, %.1f)",
                  info_.region_name.c_str(),
                  info_.parcel_name.empty() ? "—" : info_.parcel_name.c_str(),
                  feet[0], feet[1], feet[2]);
    return std::string(buffer);
}

bool RegionInfoPanel::handle_click(double u, double v) {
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
        case RegionPanelRowKind::kClose: {
            visible_ = false;
            RegionPanelEvent event;
            event.kind = RegionPanelEventKind::kClosed;
            events_.push_back(event);
            return true;
        }
        case RegionPanelRowKind::kRegion:
        case RegionPanelRowKind::kParcel:
        case RegionPanelRowKind::kOwner:
        case RegionPanelRowKind::kPosition:
        case RegionPanelRowKind::kFacing:
            // The info rows are read-only: there is nothing
            // to do, and the click must not move the rig or
            // hide the panel.
            last_error_ = "region info is read-only";
            return false;
        case RegionPanelRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool RegionInfoPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

}  // namespace lpoculus
