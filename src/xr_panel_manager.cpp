// xr_panel_manager.cpp — M11 panel manager.
//
// One open panel at a time: open() closes the panel that
// is already open and opens the requested one; close()
// closes whatever is open; current() is the open panel,
// reconciled against the panels' own flags so a panel that
// hid itself (its own Close row) is never reported open.
// See xr_panel_manager.h for the contract.
#include "linkpoint_oculus/xr_panel_manager.h"

namespace lpoculus {

const char* PanelManager::panel_name(PanelId id) {
    switch (id) {
        case PanelId::kNone: return "none";
        case PanelId::kSettings: return "Settings";
        case PanelId::kTeleport: return "Teleport";
        case PanelId::kChat: return "Chat";
        case PanelId::kFriends: return "Friends";
        case PanelId::kHelp: return "Help";
        case PanelId::kMute: return "Mute";
        case PanelId::kGesturePicker: return "Gesture picker";
        case PanelId::kCannedPhrases: return "Canned phrases";
        case PanelId::kRegion: return "Region";
        case PanelId::kNameTag: return "Name tags";
        case PanelId::kChatScope: return "Chat scope";
        case PanelId::kAvatarDetails: return "Avatar details";
        case PanelId::kOnboarding: return "Onboarding";
    }
    return "unknown";
}

const char* PanelManager::event_name(PanelManagerEventKind kind) {
    switch (kind) {
        case PanelManagerEventKind::kOpened: return "opened";
        case PanelManagerEventKind::kClosed: return "closed";
    }
    return "unknown";
}

const PanelSlot* PanelManager::find(PanelId id) const {
    for (const PanelSlot& slot : slots_) {
        if (slot.id == id) {
            return &slot;
        }
    }
    return nullptr;
}

PanelSlot* PanelManager::find(PanelId id) {
    for (PanelSlot& slot : slots_) {
        if (slot.id == id) {
            return &slot;
        }
    }
    return nullptr;
}

void PanelManager::reconcile() const {
    if (current_ == PanelId::kNone) {
        return;
    }
    const PanelSlot* slot = find(current_);
    if (slot == nullptr || slot->is_visible == nullptr ||
        !slot->is_visible()) {
        current_ = PanelId::kNone;
    }
}

void PanelManager::hide_current() {
    if (current_ == PanelId::kNone) {
        return;
    }
    PanelSlot* slot = find(current_);
    if (slot == nullptr || slot->hide == nullptr ||
        slot->is_visible == nullptr) {
        return;
    }
    if (!slot->is_visible()) {
        return;
    }
    slot->hide();
    PanelManagerEvent event;
    event.kind = PanelManagerEventKind::kClosed;
    event.id = current_;
    events_.push_back(event);
}

bool PanelManager::register_slot(PanelId id, std::function<void()> show,
                                 std::function<void()> hide,
                                 std::function<bool()> is_visible) {
    if (id == PanelId::kNone) {
        last_error_ = "register_slot: kNone is not a panel";
        return false;
    }
    if (find(id) != nullptr) {
        last_error_ = "register_slot: panel already registered";
        return false;
    }
    if (show == nullptr || hide == nullptr || is_visible == nullptr) {
        last_error_ = "register_slot: null callback";
        return false;
    }
    PanelSlot slot;
    slot.id = id;
    slot.name = panel_name(id);
    slot.show = show;
    slot.hide = hide;
    slot.is_visible = is_visible;
    slots_.push_back(slot);
    // Registration establishes the invariant: nothing is
    // open until the app opens it. A panel that was showing
    // is hidden now, not when something else opens.
    hide();
    return true;
}

bool PanelManager::open(PanelId id) {
    events_.clear();
    reconcile();
    if (id == PanelId::kNone) {
        last_error_ = "open: kNone is not a panel";
        return false;
    }
    PanelSlot* slot = find(id);
    if (slot == nullptr) {
        last_error_ = "open: panel not registered";
        return false;
    }
    if (id == current_) {
        return true;
    }
    hide_current();
    slot->show();
    current_ = id;
    PanelManagerEvent event;
    event.kind = PanelManagerEventKind::kOpened;
    event.id = id;
    events_.push_back(event);
    return true;
}

bool PanelManager::close() {
    events_.clear();
    reconcile();
    if (current_ == PanelId::kNone) {
        last_error_ = "close: no panel open";
        return false;
    }
    hide_current();
    current_ = PanelId::kNone;
    return true;
}

bool PanelManager::close_panel(PanelId id) {
    if (current() != id) {
        last_error_ = "close_panel: panel is not open";
        return false;
    }
    return close();
}

PanelId PanelManager::current() const {
    reconcile();
    return current_;
}

}  // namespace lpoculus
