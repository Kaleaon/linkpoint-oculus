// xr_keyboard_dispatch.cpp — M12 keyboard submit dispatch (M12.3).
#include "linkpoint_oculus/xr_keyboard_dispatch.h"

namespace lpoculus {

bool KeyboardDispatch::open_for_chat() {
    events_.clear();
    if (!valid_) {
        last_error_ = "KeyboardDispatch: invalid dispatch (no destination)";
        return false;
    }
    if (target_ != KeyboardSubmitTarget::kNone) {
        last_error_ = "KeyboardDispatch: submit target already open";
        return false;
    }
    if (log_ == nullptr) {
        last_error_ = "KeyboardDispatch: no chat log attached";
        return false;
    }
    target_ = KeyboardSubmitTarget::kChat;
    KeyboardDispatchEvent event;
    event.kind = KeyboardDispatchEventKind::kTargetOpened;
    event.text = "chat";
    events_.push_back(event);
    return true;
}

bool KeyboardDispatch::open_for_search() {
    events_.clear();
    if (!valid_) {
        last_error_ = "KeyboardDispatch: invalid dispatch (no destination)";
        return false;
    }
    if (target_ != KeyboardSubmitTarget::kNone) {
        last_error_ = "KeyboardDispatch: submit target already open";
        return false;
    }
    if (filter_ == nullptr) {
        last_error_ = "KeyboardDispatch: no chat filter attached";
        return false;
    }
    if (!filter_->is_valid()) {
        last_error_ = "KeyboardDispatch: chat filter invalid";
        return false;
    }
    target_ = KeyboardSubmitTarget::kSearch;
    KeyboardDispatchEvent event;
    event.kind = KeyboardDispatchEventKind::kTargetOpened;
    event.text = "search";
    events_.push_back(event);
    return true;
}

bool KeyboardDispatch::submit_text(const std::string& text,
                                   const std::string& agent_id,
                                   const std::string& display_name,
                                   double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "KeyboardDispatch: invalid dispatch (no destination)";
        return false;
    }
    if (target_ == KeyboardSubmitTarget::kNone) {
        last_error_ = "KeyboardDispatch: no submit target open";
        return false;
    }
    if (text.empty()) {
        last_error_ = "KeyboardDispatch: empty text";
        return false;
    }
    if (target_ == KeyboardSubmitTarget::kChat) {
        // The chat destination is guaranteed by open_for_chat
        // (it refused without a log), but check again rather
        // than trust the arm.
        if (log_ == nullptr) {
            last_error_ = "KeyboardDispatch: no chat log attached";
            return false;
        }
        ChatMessage message;
        message.agent_id = agent_id;
        message.display_name = display_name;
        message.text = text;
        message.from_self = true;
        if (!log_->post(message, now_s)) {
            // The log refused (clock, message rules): the
            // target stays armed so the app can retry with the
            // same text.
            last_error_ = log_->last_error();
            return false;
        }
        target_ = KeyboardSubmitTarget::kNone;
        KeyboardDispatchEvent event;
        event.kind = KeyboardDispatchEventKind::kSubmittedToChat;
        event.text = text;
        events_.push_back(event);
        return true;
    }
    // kSearch: the filter destination is guaranteed by
    // open_for_search, but check again rather than trust
    // the arm.
    if (filter_ == nullptr) {
        last_error_ = "KeyboardDispatch: no chat filter attached";
        return false;
    }
    if (!filter_->set_query(text)) {
        // The filter refused (over the query cap): the
        // previous query stays live and the target stays
        // armed so the app can retry with a shorter query.
        last_error_ = filter_->last_error();
        return false;
    }
    target_ = KeyboardSubmitTarget::kNone;
    KeyboardDispatchEvent event;
    event.kind = KeyboardDispatchEventKind::kSubmittedToSearch;
    event.text = text;
    events_.push_back(event);
    return true;
}

bool KeyboardDispatch::close() {
    events_.clear();
    if (!valid_) {
        last_error_ = "KeyboardDispatch: invalid dispatch (no destination)";
        return false;
    }
    if (target_ == KeyboardSubmitTarget::kNone) {
        // Nothing was open: a no-op success, no event.
        return true;
    }
    target_ = KeyboardSubmitTarget::kNone;
    KeyboardDispatchEvent event;
    event.kind = KeyboardDispatchEventKind::kTargetClosed;
    event.text = "";
    events_.push_back(event);
    return true;
}

const char* KeyboardDispatch::target_name(KeyboardSubmitTarget target) {
    switch (target) {
        case KeyboardSubmitTarget::kNone:
            return "none";
        case KeyboardSubmitTarget::kChat:
            return "chat";
        case KeyboardSubmitTarget::kSearch:
            return "search";
    }
    return "unknown";
}

const char* KeyboardDispatch::event_name(KeyboardDispatchEventKind kind) {
    switch (kind) {
        case KeyboardDispatchEventKind::kTargetOpened:
            return "target_opened";
        case KeyboardDispatchEventKind::kSubmittedToChat:
            return "submitted_to_chat";
        case KeyboardDispatchEventKind::kSubmittedToSearch:
            return "submitted_to_search";
        case KeyboardDispatchEventKind::kTargetClosed:
            return "target_closed";
    }
    return "unknown";
}

}  // namespace lpoculus
