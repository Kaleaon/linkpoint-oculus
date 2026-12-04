// xr_chat_filter.cpp — M10 chat log search / filter.
//
// The M10.5 logic half: a filter view over the M4 ChatLog.
// No OpenXR calls, no rendering, no grid traffic.
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET and
// UNVERIFIED-AGAINST-REAL-DLL until a Windows + Rift run
// proves it against live grid data.
#include "linkpoint_oculus/xr_chat_filter.h"

#include <algorithm>

namespace lpoculus {

bool valid_chat_filter_config(const ChatFilterConfig& cfg) {
    return cfg.max_query_chars >= 1 && cfg.max_query_chars <= 512;
}

ChatLogFilter::ChatLogFilter(ChatLog* log, const ChatFilterConfig& config)
    : log_(log), config_(config) {
    valid_ = (log_ != nullptr) && valid_chat_filter_config(config_);
}

bool ChatLogFilter::set_query(const std::string& query) {
    if (!valid_) {
        last_error_ = "invalid chat filter";
        return false;
    }
    if (query.size() > config_.max_query_chars) {
        last_error_ = "query too long";
        return false;
    }
    query_ = query;
    return true;
}

bool ChatLogFilter::clear() { return set_query(""); }

std::string ChatLogFilter::fold_ascii(const std::string& text) {
    std::string folded = text;
    for (char& c : folded) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return folded;
}

bool ChatLogFilter::matches(const ChatMessage& message) const {
    if (query_.empty()) return true;
    // The join the M9.1 chat panel shows as a row label,
    // without its colon, so a query spanning the join
    // ("alice hello") hits too.
    const std::string joined = message.display_name + " " + message.text;
    return fold_ascii(joined).find(fold_ascii(query_)) !=
           std::string::npos;
}

std::vector<ChatMessage> ChatLogFilter::filtered() const {
    std::vector<ChatMessage> out;
    if (!valid_) {
        last_error_ = "invalid chat filter";
        return out;
    }
    // Newest first: walk the log (oldest first) backwards.
    const std::vector<ChatMessage>& messages = log_->messages();
    for (auto it = messages.rbegin(); it != messages.rend(); ++it) {
        if (matches(*it)) out.push_back(*it);
    }
    return out;
}

std::size_t ChatLogFilter::match_count() const {
    if (!valid_) {
        last_error_ = "invalid chat filter";
        return 0;
    }
    std::size_t count = 0;
    for (const ChatMessage& message : log_->messages()) {
        if (matches(message)) ++count;
    }
    return count;
}

std::size_t ChatLogFilter::total_count() const {
    if (!valid_) {
        last_error_ = "invalid chat filter";
        return 0;
    }
    return log_->count();
}

std::string ChatLogFilter::summary_line() const {
    if (!valid_) return "chat filter: invalid";
    const std::size_t total = log_->count();
    if (query_.empty()) {
        return "chat filter: no filter (" + std::to_string(total) +
               (total == 1 ? " message)" : " messages)");
    }
    return "chat filter: " + std::to_string(match_count()) + " of " +
           std::to_string(total) + " matching '" + query_ + "'";
}

}  // namespace lpoculus
