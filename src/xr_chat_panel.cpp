// xr_chat_panel.cpp — M9 in-VR chat panel (see xr_chat_panel.h).
#include "linkpoint_oculus/xr_chat_panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lpoculus {

bool valid_chat_panel_config(const ChatPanelConfig& cfg) {
    return cfg.max_rows >= 1 && cfg.max_rows <= 100;
}

UiPanel default_chat_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kChatPanelWidthM;
    // Three rows with an empty log (Search + Type + Close);
    // refresh() grows it as messages arrive.
    panel.height_m = 3.0 * kChatPanelRowHeightM;
    return panel;
}

const char* ChatPanel::event_name(ChatPanelEventKind kind) {
    switch (kind) {
        case ChatPanelEventKind::kOpened:
            return "opened";
        case ChatPanelEventKind::kTypeRequested:
            return "type requested";
        case ChatPanelEventKind::kClosed:
            return "closed";
        case ChatPanelEventKind::kSearchRequested:
            return "search requested";
        case ChatPanelEventKind::kSearchSet:
            return "search set";
        case ChatPanelEventKind::kSearchCleared:
            return "search cleared";
    }
    return "unknown";
}

const char* ChatPanel::row_kind_name(ChatPanelRowKind kind) {
    switch (kind) {
        case ChatPanelRowKind::kMessage:
            return "message";
        case ChatPanelRowKind::kType:
            return "type";
        case ChatPanelRowKind::kClose:
            return "close";
        case ChatPanelRowKind::kSearch:
            return "search";
        case ChatPanelRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

ChatPanel::ChatPanel(ChatLog* log, VrKeyboard* keyboard,
                     const UiPanel& panel, const ChatPanelConfig& config)
    : ChatPanel(log, keyboard, nullptr, panel, config) {}

ChatPanel::ChatPanel(ChatLog* log, VrKeyboard* keyboard,
                     const ChatPanelConfig& config)
    : ChatPanel(log, keyboard, nullptr, default_chat_panel(), config) {}

ChatPanel::ChatPanel(ChatLog* log, VrKeyboard* keyboard,
                     ChatLogFilter* filter, const UiPanel& panel,
                     const ChatPanelConfig& config)
    : log_(log), keyboard_(keyboard), filter_(filter), panel_(panel),
      config_(config) {
    if (log_ == nullptr) {
        last_error_ = "log must not be null";
        return;
    }
    if (!valid_chat_panel_config(config_)) {
        last_error_ = "invalid chat panel config";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
    refresh();
}

ChatPanel::ChatPanel(ChatLog* log, VrKeyboard* keyboard,
                     ChatLogFilter* filter, const ChatPanelConfig& config)
    : ChatPanel(log, keyboard, filter, default_chat_panel(), config) {}

std::vector<ChatMessage> ChatPanel::listed_messages() const {
    std::vector<ChatMessage> listed;
    if (log_ == nullptr) return listed;
    // While a filter query is live, the rows are the filter's
    // matches: filtered() is newest first, so take the most
    // recent max_rows and reverse them back to arrival order
    // (oldest listed at the top, like the unfiltered list).
    // An absent or invalid filter, or no query set, falls
    // back to the log's most recent messages.
    if (filter_ != nullptr && filter_->is_valid() &&
        filter_->is_filtering()) {
        const std::vector<ChatMessage> matches = filter_->filtered();
        const std::size_t shown =
            std::min(matches.size(),
                     static_cast<std::size_t>(config_.max_rows));
        for (std::size_t i = 0; i < shown; ++i) {
            listed.push_back(matches[i]);
        }
        std::reverse(listed.begin(), listed.end());
        return listed;
    }
    const std::vector<ChatMessage>& messages = log_->messages();
    const std::size_t count = messages.size();
    const std::size_t shown =
        std::min(count, static_cast<std::size_t>(config_.max_rows));
    // The most recent `shown` messages, in arrival order —
    // the oldest listed message is at the top of the panel.
    for (std::size_t i = count - shown; i < count; ++i) {
        listed.push_back(messages[i]);
    }
    return listed;
}

std::string ChatPanel::truncate_label(const std::string& label) {
    if (label.size() <= kChatPanelLabelMaxChars) return label;
    return label.substr(0, kChatPanelLabelMaxChars - 3) + "...";
}

std::string ChatPanel::message_label(const ChatMessage& message) {
    const std::string prefix =
        message.from_self ? "You: " : message.display_name + ": ";
    return truncate_label(prefix + message.text);
}

int ChatPanel::row_count() const {
    if (!valid_) return 0;
    const std::size_t shown = listed_messages().size();
    // One row per listed message, plus Search, Type and Close.
    return static_cast<int>(shown) + 3;
}

ChatPanelRowKind ChatPanel::row_kind(int row) const {
    const int count = row_count();
    if (count == 0 || row < 0 || row >= count) {
        return ChatPanelRowKind::kInvalid;
    }
    if (row == count - 1) return ChatPanelRowKind::kClose;
    if (row == count - 2) return ChatPanelRowKind::kType;
    if (row == count - 3) return ChatPanelRowKind::kSearch;
    return ChatPanelRowKind::kMessage;
}

int ChatPanel::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout,
    // teleport, friends, and region panels. The +1e-9 is
    // load-bearing: 1.0 - 0.8 is 0.19999999999999996 in binary
    // floating point, so (1.0 - 0.8) * 5 lands just under 1.0
    // and would map a click exactly on the 4/5 boundary to
    // the row above it instead of the row below; the epsilon
    // (1e-10 m on the panel at most) puts exact decimal
    // boundaries back on their documented row.
    int row = static_cast<int>((1.0 - v) * count + 1e-9);
    if (row >= count) row = count - 1;
    return row;
}

std::string ChatPanel::row_label(int row) const {
    switch (row_kind(row)) {
        case ChatPanelRowKind::kMessage: {
            const std::vector<ChatMessage> listed = listed_messages();
            const std::size_t index = static_cast<std::size_t>(row);
            if (index >= listed.size()) return "";
            return message_label(listed[index]);
        }
        case ChatPanelRowKind::kSearch: {
            if (keyboard_ == nullptr) return "Search... (no keyboard)";
            if (filter_ == nullptr) return "Search... (no filter)";
            if (filter_->is_filtering()) {
                return truncate_label("Search: " + filter_->query());
            }
            return "Search...";
        }
        case ChatPanelRowKind::kType:
            return keyboard_ == nullptr ? "Type... (no keyboard)"
                                         : "Type...";
        case ChatPanelRowKind::kClose:
            return "Close";
        case ChatPanelRowKind::kInvalid:
            return "";
    }
    return "";
}

void ChatPanel::refresh() {
    if (!valid_) return;
    panel_.height_m =
        static_cast<double>(row_count()) * kChatPanelRowHeightM;
}

bool ChatPanel::show() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    // Opening the panel is seeing the messages: the unread
    // badge clears here, not on the next frame.
    visible_ = true;
    log_->mark_read();
    ChatPanelEvent event;
    event.kind = ChatPanelEventKind::kOpened;
    events_.push_back(event);
    return true;
}

bool ChatPanel::hide() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "panel is hidden";
        return false;
    }
    visible_ = false;
    ChatPanelEvent event;
    event.kind = ChatPanelEventKind::kClosed;
    events_.push_back(event);
    return true;
}

bool ChatPanel::handle_click(double u, double v) {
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
        case ChatPanelRowKind::kMessage:
            // Messages are read-only — a click on one does
            // nothing, like the region panel's rows.
            last_error_ = "message rows are not clickable";
            return false;
        case ChatPanelRowKind::kSearch: {
            if (keyboard_ == nullptr) {
                last_error_ = "no keyboard attached";
                return false;
            }
            if (filter_ == nullptr) {
                last_error_ = "no filter attached";
                return false;
            }
            if (!filter_->is_valid()) {
                last_error_ = "filter invalid";
                return false;
            }
            ChatPanelEvent event;
            event.kind = ChatPanelEventKind::kSearchRequested;
            events_.push_back(event);
            return true;
        }
        case ChatPanelRowKind::kType: {
            if (keyboard_ == nullptr) {
                last_error_ = "no keyboard attached";
                return false;
            }
            ChatPanelEvent event;
            event.kind = ChatPanelEventKind::kTypeRequested;
            events_.push_back(event);
            return true;
        }
        case ChatPanelRowKind::kClose: {
            visible_ = false;
            ChatPanelEvent event;
            event.kind = ChatPanelEventKind::kClosed;
            events_.push_back(event);
            return true;
        }
        case ChatPanelRowKind::kInvalid:
            last_error_ = "click v outside the panel";
            return false;
    }
    last_error_ = "click v outside the panel";
    return false;
}

bool ChatPanel::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

std::string ChatPanel::unread_badge() const {
    if (!valid_ || log_ == nullptr) return "";
    const std::size_t unread = log_->unread_count();
    if (unread == 0) return "";
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%zu unread", unread);
    return buf;
}

std::string ChatPanel::draft_line() const {
    if (!valid_ || keyboard_ == nullptr) return "";
    if (keyboard_->empty()) return "";
    return truncate_label("Draft: " + keyboard_->text());
}

std::string ChatPanel::filter_line() const {
    if (!valid_ || filter_ == nullptr) return "";
    return filter_->summary_line();
}

std::string ChatPanel::summary_line() const {
    if (!valid_ || log_ == nullptr) return "chat: invalid";
    char buf[64];
    std::snprintf(buf, sizeof(buf), "chat: %zu messages (%zu unread)",
                  log_->count(), log_->unread_count());
    return buf;
}

bool ChatPanel::apply_search_query(const std::string& query) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid panel";
        return false;
    }
    if (filter_ == nullptr) {
        last_error_ = "no filter attached";
        return false;
    }
    if (!filter_->set_query(query)) {
        last_error_ = filter_->last_error();
        return false;
    }
    ChatPanelEvent event;
    event.kind = query.empty() ? ChatPanelEventKind::kSearchCleared
                               : ChatPanelEventKind::kSearchSet;
    events_.push_back(event);
    return true;
}

bool ChatPanel::clear_search() { return apply_search_query(""); }

std::string ChatPanel::search_query() const {
    if (filter_ == nullptr) return "";
    return filter_->query();
}

bool ChatPanel::is_filtering() const {
    return filter_ != nullptr && filter_->is_valid() &&
           filter_->is_filtering();
}

}  // namespace lpoculus
