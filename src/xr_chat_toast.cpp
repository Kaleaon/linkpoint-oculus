// xr_chat_toast.cpp — M12 new chat message -> toast.
//
// See xr_chat_toast.h for the contract. The drain is anchored
// on the log's posted_s stamps (never on vector indices):
// the log refuses a backwards clock, so posted_s never
// decreases down the history, and a cap drop between polls
// can neither re-toast an old message nor swallow a new one.
#include "linkpoint_oculus/xr_chat_toast.h"

#include <cmath>

namespace lpoculus {

std::string ChatToastNotifier::toast_text(const ChatMessage& message) {
    const std::string label = message.display_name + ": " + message.text;
    if (label.size() <= kChatPanelLabelMaxChars) return label;
    return label.substr(0, kChatPanelLabelMaxChars - 3) + "...";
}

const char* ChatToastNotifier::event_name(ChatToastEventKind kind) {
    switch (kind) {
        case ChatToastEventKind::kToastPosted:
            return "toast_posted";
    }
    return "unknown";
}

bool ChatToastNotifier::same_message(const ChatMessage& a,
                                     const ChatMessage& b) {
    return a.agent_id == b.agent_id &&
           a.display_name == b.display_name && a.text == b.text &&
           a.from_self == b.from_self && a.posted_s == b.posted_s;
}

void ChatToastNotifier::note_seen(const ChatMessage& message) {
    if (message.posted_s == last_seen_posted_s_) {
        last_stamp_seen_.push_back(message);
    } else {
        last_seen_posted_s_ = message.posted_s;
        last_stamp_seen_.clear();
        last_stamp_seen_.push_back(message);
    }
    ++seen_count_;
}

bool ChatToastNotifier::poll(double now_s) {
    events_.clear();
    if (!valid_ || log_ == nullptr || toasts_ == nullptr) {
        last_error_ = "chat toast notifier has no log or no toast queue";
        return false;
    }
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "chat toast poll needs a finite now_s >= 0";
        return false;
    }

    const std::vector<ChatMessage>& messages = log_->messages();
    // Messages dropped before the notifier saw them: the
    // oldest message the log still holds is newer than the
    // last one the notifier saw. The count is unknowable
    // (the log keeps no lifetime total), so the fact is
    // latched, not a number.
    if (!messages.empty() && last_seen_posted_s_ >= 0.0 &&
        messages.front().posted_s > last_seen_posted_s_) {
        missed_messages_ = true;
    }

    // How many leading messages at the last-seen stamp are
    // survivors the notifier already saw: a cap drop can
    // only remove the oldest of the remembered list, so the
    // survivors are a suffix of it — find the longest
    // prefix of this stamp's group in the log that equals a
    // suffix of the remembered list. Everything after that
    // prefix at the same stamp is new.
    std::size_t skip_at_stamp = 0;
    if (last_seen_posted_s_ >= 0.0 && !last_stamp_seen_.empty()) {
        // The group at the last-seen stamp starts after every
        // message older than the watermark (stamps never
        // decrease down the history) and runs to the end of
        // the stamps equal to it.
        std::size_t group_start = messages.size();
        std::size_t group_size = 0;
        for (std::size_t i = 0; i < messages.size(); ++i) {
            if (messages[i].posted_s == last_seen_posted_s_) {
                if (group_size == 0) group_start = i;
                ++group_size;
            }
        }
        const std::size_t remembered = last_stamp_seen_.size();
        std::size_t best = 0;
        const std::size_t max_try =
            group_size < remembered ? group_size : remembered;
        for (std::size_t k = max_try; k > 0; --k) {
            bool match = true;
            for (std::size_t i = 0; i < k; ++i) {
                if (!same_message(messages[group_start + i],
                                  last_stamp_seen_[remembered - k + i])) {
                    match = false;
                    break;
                }
            }
            if (match) {
                best = k;
                break;
            }
        }
        skip_at_stamp = best;
    }

    std::size_t skipped_at_stamp = 0;
    for (const ChatMessage& message : messages) {
        if (message.posted_s < last_seen_posted_s_) {
            // Cannot happen: the log refuses a backwards clock,
            // so no message can predate the watermark. Treat
            // it as seen so a violated invariant never toasts
            // twice, and leave the state alone.
            continue;
        }
        if (message.posted_s == last_seen_posted_s_) {
            if (skipped_at_stamp < skip_at_stamp) {
                ++skipped_at_stamp;
                continue;  // already seen at this stamp
            }
            // A new message at the same stamp: fall through
            // to toast it (or skip it as self) below.
        }
        if (!message.from_self) {
            const std::string text = toast_text(message);
            if (!toasts_->post(ToastKind::kInfo, text, now_s)) {
                // Stop the drain at the refused message: it
                // stays unseen, so the next poll retries it,
                // and the toasts posted before it in this
                // poll stay posted.
                last_error_ = toasts_->last_error();
                return false;
            }
            events_.push_back(
                ChatToastEvent{ChatToastEventKind::kToastPosted, text});
        }
        // New message, toasted or self-skipped: advance the
        // watermark past it.
        note_seen(message);
    }
    return true;
}

bool ChatToastNotifier::resync() {
    events_.clear();
    if (!valid_ || log_ == nullptr) {
        last_error_ = "chat toast notifier has no log";
        return false;
    }
    const std::vector<ChatMessage>& messages = log_->messages();
    seen_count_ = messages.size();
    missed_messages_ = false;
    last_stamp_seen_.clear();
    if (messages.empty()) {
        last_seen_posted_s_ = -1.0;
        return true;
    }
    last_seen_posted_s_ = messages.back().posted_s;
    for (const ChatMessage& message : messages) {
        if (message.posted_s == last_seen_posted_s_) {
            last_stamp_seen_.push_back(message);
        }
    }
    return true;
}

}  // namespace lpoculus
