// xr_chat_toast.h — M12 new chat message -> toast.
//
// The M12.4 logic half: an incoming chat message (not the
// wearer's own echo) posts an M8.1 toast, so the wearer sees
// it without a panel open — the M4 unread badge already
// counts it, this makes it visible. `ChatToastNotifier`
// joins two pieces that already exist — the `ChatLog` (M4)
// and the `ToastQueue` (M8.1) — and adds the "what is new
// since the last poll" state neither of them owns.
//   * poll(now_s) drains every message the log holds past
//     the ones the notifier has already seen, in arrival
//     order, and posts one kInfo toast per incoming
//     (non-self) message. The wearer's own local echo never
//     toasts — the wearer wrote it, they know it arrived.
//   * The toast text is the sender + message, truncated
//     exactly like the M9.1 panel rows: the same
//     kChatPanelLabelMaxChars (80) rule — over-long labels
//     keep their first 77 characters and gain "...". The
//     truncation is re-implemented here rather than calling
//     ChatPanel::truncate_label because that helper is
//     private to the panel; the rule is identical, and the
//     harness checks the 80-character boundary against the
//     panel constant.
//   * Seen tracking is anchored on the log's posted_s
//     stamps, not on vector indices: the log refuses a
//     backwards clock, so posted_s never decreases down the
//     history. The notifier remembers the messages it saw
//     at the last-seen stamp, in arrival order, so a cap
//     drop between polls (the log's oldest message leaving)
//     can neither re-toast an old message nor swallow a
//     new one. An index would do both at the cap boundary:
//     one new message past a full log shifts every index
//     by one. The one case the notifier cannot tell apart
//     is a genuinely new message that is identical — same
//     sender, same text, same stamp — to one it already
//     saw: the two are indistinguishable, and the new copy
//     may be skipped as already seen.
//   * Dropped-unseen messages are reported, not hidden:
//     when a poll finds the log's oldest message newer
//     than the last one the notifier saw, messages were
//     dropped (cap / retention prune / clear) before the
//     notifier saw them, and missed_messages() latches
//     true until resync(). The notifier cannot count how
//     many were dropped — the log keeps no lifetime total
//     — so it reports the fact, not a number. In normal
//     use the app polls once per frame, so a drop between
//     polls needs more than max_messages arrivals in one
//     frame (or a 300 s stall); the flag exists so a busy
//     session's lost toast is visible instead of silent.
//   * resync() marks everything the log currently holds as
//     seen (and clears the missed flag), for when the app
//     attaches the notifier to a log that already holds
//     history — at startup, or after the app clears the
//     log — so old chat never toasts as if it just
//     arrived.
//   * A toast-post refusal stops the drain: the notifier
//     keeps its place at the refused message (it is not
//     marked seen), sets last_error from the queue's own
//     error, and returns false — the next poll retries
//     that message once the clock is fixed. Toasts posted
//     before the refusal in the same poll stay posted, and
//     events() lists them: events() is "what this call
//     did", so a failed poll keeps the events for the
//     toasts it did post. A refused poll never re-posts a
//     toast it already posted.
// The log and the queue are the app's, held as non-owning
// pointers — the caller keeps them alive for the
// notifier's lifetime. The notifier carries no clock of
// its own beyond the stamps it reads from the log; the
// queue enforces its own clock on every post. Nothing
// here calls OpenXR, nothing renders, and nothing talks
// to the grid: sending chat to the grid waits on the
// `lp_*` chat surface in linkpoint-base, which does not
// exist yet (follow-up, not a blocker), and the shell
// invents no chat protocol. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_chat.h"
#include "linkpoint_oculus/xr_chat_panel.h"
#include "linkpoint_oculus/xr_toast.h"

namespace lpoculus {

// --- Notifier events --------------------------------------------------
// One event per toast posted, in order. kToastPosted carries
// the toast text (the truncated "Name: message" label).
enum class ChatToastEventKind : int {
    kToastPosted = 0,
};

struct ChatToastEvent {
    ChatToastEventKind kind = ChatToastEventKind::kToastPosted;
    std::string text;
};

// --- New chat message -> toast ----------------------------------------
// Owns the "seen" state over the chat log and the toast queue
// the caller hands it. The log and the queue are optional
// individually (null means that side is unwired) but at
// least one must be present — a notifier with neither is
// invalid and refuses every call; a poll needs both.
class ChatToastNotifier {
public:
    ChatToastNotifier(ChatLog* log, ToastQueue* toasts)
        : log_(log),
          toasts_(toasts),
          valid_(log != nullptr && toasts != nullptr) {}

    // True when the notifier was built with both a log and a
    // toast queue. False notifiers refuse every mutating
    // call.
    bool is_valid() const { return valid_; }

    // Drain every message past the ones already seen and post
    // one kInfo toast per incoming (non-self) message, in
    // arrival order, the text truncated like a chat-panel
    // row. The wearer's own echo is marked seen without a
    // toast. Refuses on an invalid notifier, a null log or
    // queue, or a non-finite / negative now_s — leaving the
    // seen state untouched and setting last_error. A
    // toast-post refusal (the queue's clock rules) stops the
    // drain at the refused message: that message stays
    // unseen, so the next poll retries it, and the toasts
    // posted before it in this poll stay posted. On success
    // emits one kToastPosted event per toast posted, in
    // order; a poll with no new incoming messages emits
    // nothing and still returns true.
    bool poll(double now_s);

    // Mark everything the log currently holds as seen (and
    // clear the missed flag), without posting a toast — for
    // when the app attaches to a log that already holds
    // history, or after the app clears the log. Refuses
    // only on an invalid notifier; a resync on a log that
    // holds nothing succeeds with no event.
    bool resync();

    // The destinations this notifier drains into (non-owning;
    // null where unwired).
    ChatLog* log() const { return log_; }
    ToastQueue* toasts() const { return toasts_; }

    // How many messages the notifier has observed (seen,
    // toasted or skipped as self). Grows monotonically
    // except across resync(), which sets it to the log's
    // current count.
    std::size_t seen_count() const { return seen_count_; }
    // True once a poll has observed that messages were
    // dropped from the log before the notifier saw them
    // (cap / retention prune / clear between polls).
    // Latched until resync().
    bool missed_messages() const { return missed_messages_; }

    // This call's events, in order — what poll() posted.
    // A refused poll keeps the events for the toasts it did
    // post before the refusal.
    const std::vector<ChatToastEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    // The toast text for one message, truncated exactly like
    // a chat-panel row label: "Name: text", kept whole up
    // to kChatPanelLabelMaxChars, longer labels cut to that
    // length with "..." replacing the last three characters.
    static std::string toast_text(const ChatMessage& message);
    static const char* event_name(ChatToastEventKind kind);

private:
    // Two messages are the same chat line when every field
    // the log owns matches (posted_s included).
    static bool same_message(const ChatMessage& a, const ChatMessage& b);
    // Advance the watermark past one newly observed message
    // (toasted, or skipped as self).
    void note_seen(const ChatMessage& message);

    ChatLog* log_ = nullptr;
    ToastQueue* toasts_ = nullptr;
    bool valid_ = false;
    // posted_s of the last message observed (-1 while
    // nothing has been seen yet), and the messages observed
    // at that stamp, in arrival order. A cap drop can only
    // remove the oldest of these, so the survivors are
    // always a suffix of this list — poll() skips exactly
    // that suffix, and anything after it at the same stamp
    // is new.
    double last_seen_posted_s_ = -1.0;
    std::vector<ChatMessage> last_stamp_seen_;
    std::size_t seen_count_ = 0;
    bool missed_messages_ = false;
    std::vector<ChatToastEvent> events_;
    mutable std::string last_error_;
};

}  // namespace lpoculus
