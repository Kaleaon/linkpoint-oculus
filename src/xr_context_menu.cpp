// xr_context_menu.cpp — M8 object context menu (see
// xr_context_menu.h).
#include "linkpoint_oculus/xr_context_menu.h"

#include <cmath>

namespace lpoculus {

UiPanel default_context_menu_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kContextMenuWidthM;
    panel.height_m =
        static_cast<double>(kContextMenuRowCount) * kContextMenuRowHeightM;
    return panel;
}

const char* ObjectContextMenu::event_name(ContextMenuEventKind kind) {
    switch (kind) {
        case ContextMenuEventKind::kOpened:
            return "opened";
        case ContextMenuEventKind::kAction:
            return "action";
        case ContextMenuEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* ObjectContextMenu::row_kind_name(ContextMenuRowKind kind) {
    switch (kind) {
        case ContextMenuRowKind::kTouch:
            return "touch";
        case ContextMenuRowKind::kSit:
            return "sit";
        case ContextMenuRowKind::kPay:
            return "pay";
        case ContextMenuRowKind::kClose:
            return "close";
        case ContextMenuRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

const char* ObjectContextMenu::action_name(ContextAction action) {
    switch (action) {
        case ContextAction::kTouch:
            return "touch";
        case ContextAction::kSit:
            return "sit";
        case ContextAction::kPay:
            return "pay";
        case ContextAction::kInvalid:
            return "invalid";
    }
    return "unknown";
}

ObjectContextMenu::ObjectContextMenu(const UiPanel& panel) : panel_(panel) {
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
}

ObjectContextMenu::ObjectContextMenu()
    : ObjectContextMenu(default_context_menu_panel()) {}

int ObjectContextMenu::row_count() const {
    if (!valid_) return 0;
    return kContextMenuRowCount;
}

ContextMenuRowKind ObjectContextMenu::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return ContextMenuRowKind::kInvalid;
    }
    // Rows are fixed: 0 touch, 1 sit, 2 pay, 3 (last) Close.
    // The enum values are chosen to match the row indices, so
    // the cast is the mapping.
    if (row == count - 1) return ContextMenuRowKind::kClose;
    return static_cast<ContextMenuRowKind>(row);
}

ContextAction ObjectContextMenu::action_for_row(int row) const {
    switch (row_kind(row)) {
        case ContextMenuRowKind::kTouch:
            return ContextAction::kTouch;
        case ContextMenuRowKind::kSit:
            return ContextAction::kSit;
        case ContextMenuRowKind::kPay:
            return ContextAction::kPay;
        case ContextMenuRowKind::kClose:
        case ContextMenuRowKind::kInvalid:
            return ContextAction::kInvalid;
    }
    return ContextAction::kInvalid;
}

int ObjectContextMenu::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout,
    // teleport, friends, and region panels. The +1e-9 is
    // belt-and-braces here (with four rows every boundary is
    // exact in binary floating point), but all panels share
    // one formula, and this one is no exception.
    int row = static_cast<int>((1.0 - v) * count + 1e-9);
    if (row >= count) row = count - 1;
    return row;
}

std::string ObjectContextMenu::row_label(int row) const {
    if (!valid_) return "";
    switch (row_kind(row)) {
        case ContextMenuRowKind::kTouch:
            return std::string("Touch") +
                   (is_available(ContextAction::kTouch) ? ""
                                                        : " (unavailable)");
        case ContextMenuRowKind::kSit:
            return std::string("Sit here") +
                   (is_available(ContextAction::kSit) ? ""
                                                      : " (unavailable)");
        case ContextMenuRowKind::kPay:
            return std::string("Pay") +
                   (is_available(ContextAction::kPay) ? ""
                                                      : " (unavailable)");
        case ContextMenuRowKind::kClose:
            return "Close";
        case ContextMenuRowKind::kInvalid:
            return "";
    }
    return "";
}

bool ObjectContextMenu::open(const std::string& object_id) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid menu";
        return false;
    }
    if (object_id.empty()) {
        last_error_ = "object id must not be empty";
        return false;
    }
    // Availability is per object: a fresh open starts with
    // every action available, and the app narrows it with
    // set_available() once it knows what the object offers.
    // Without the reset, a "pay unavailable" from the last
    // object would leak into the next one.
    available_[0] = true;
    available_[1] = true;
    available_[2] = true;
    object_id_ = object_id;
    open_ = true;
    push_event(ContextMenuEventKind::kOpened, ContextAction::kTouch,
               object_id_);
    return true;
}

bool ObjectContextMenu::close() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid menu";
        return false;
    }
    if (!open_) {
        last_error_ = "menu is not open";
        return false;
    }
    const std::string id = object_id_;
    object_id_.clear();
    open_ = false;
    push_event(ContextMenuEventKind::kClosed, ContextAction::kTouch, id);
    return true;
}

bool ObjectContextMenu::set_available(ContextAction action, bool available) {
    if (!valid_) {
        last_error_ = "invalid menu";
        return false;
    }
    const int index = static_cast<int>(action);
    if (index < 0 || index > 2) {
        last_error_ = "unknown action";
        return false;
    }
    available_[index] = available;
    return true;
}

bool ObjectContextMenu::is_available(ContextAction action) const {
    if (!valid_) return false;
    const int index = static_cast<int>(action);
    if (index < 0 || index > 2) return false;
    return available_[index];
}

std::string ObjectContextMenu::summary_line() const {
    if (!valid_ || !open_) return "menu: closed";
    std::string line = "menu: " + object_id_ + " (";
    bool first = true;
    // List only the actions the object actually offers, in
    // row order; "(no actions)" when none is available.
    const ContextAction actions[3] = {ContextAction::kTouch,
                                      ContextAction::kSit,
                                      ContextAction::kPay};
    for (const ContextAction action : actions) {
        if (!is_available(action)) continue;
        if (!first) line += ", ";
        line += action_name(action);
        first = false;
    }
    if (first) line += "no actions";
    line += ")";
    return line;
}

void ObjectContextMenu::push_event(ContextMenuEventKind kind,
                                   ContextAction action,
                                   const std::string& object_id) {
    ContextMenuEvent event;
    event.kind = kind;
    event.action = action;
    event.object_id = object_id;
    events_.push_back(event);
}

bool ObjectContextMenu::handle_click(double u, double v) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid menu";
        return false;
    }
    if (!open_) {
        last_error_ = "menu is not open";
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
        case ContextMenuRowKind::kClose: {
            const std::string id = object_id_;
            object_id_.clear();
            open_ = false;
            push_event(ContextMenuEventKind::kClosed,
                       ContextAction::kTouch, id);
            return true;
        }
        case ContextMenuRowKind::kTouch:
        case ContextMenuRowKind::kSit:
        case ContextMenuRowKind::kPay: {
            const ContextAction action = action_for_row(row);
            if (!is_available(action)) {
                // An unavailable action is shown, not hidden —
                // the wearer can see it exists but the object
                // does not offer it. The click is refused, no
                // event, and the menu stays open.
                last_error_ = "action is not available for this object";
                return false;
            }
            // Choosing closes the menu, SL-style: the action
            // first, then the close, so an event-driven app
            // sees both facts in order.
            const std::string id = object_id_;
            object_id_.clear();
            open_ = false;
            push_event(ContextMenuEventKind::kAction, action, id);
            push_event(ContextMenuEventKind::kClosed,
                       ContextAction::kTouch, id);
            return true;
        }
        case ContextMenuRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool ObjectContextMenu::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid menu";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

bool ObjectContextMenu::handle_pick_event(const PickEvent& event) {
    if (!valid_) {
        last_error_ = "invalid menu";
        return false;
    }
    if (event.kind != PickEventKind::kContext) return false;
    return open(event.object_id);
}

}  // namespace lpoculus
