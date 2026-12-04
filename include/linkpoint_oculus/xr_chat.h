// xr_chat.h — M4 in-VR text chat / chat bubbles.
//
// The second M4 chunk, and the logic half of it: the shell-side
// chat state the core will feed. A ChatLog owns the nearby-chat
// history and turns a stream of chat messages into the bubbles
// the Filament leg draws over avatars' heads:
//   * history — messages in arrival order (oldest first), capped
//     at max_messages (the oldest drops when a new one arrives
//     past the cap) and pruned by retention_s; the caller clock
//     must never go backwards;
//   * local echo — a message the wearer sends is posted with
//     from_self set, so it appears in the same history and the
//     same mirror-window list as remote chat, in order;
//   * unread — the mirror window badge: unread_count() is the
//     number of messages posted since mark_read();
//   * bubbles — bubble_for() returns the sender's latest live
//     message (age <= bubble_lifetime_s) with its anchor above
//     the sender's feet and whether it is visible from the
//     wearer's head pose (in range and inside the bubble
//     half-FOV, the same geometry as the roster's name tags).
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: no lp_* chat surface exists in linkpoint-base yet
// — the log is the shell-side state the core calls will feed
// when that surface lands (follow-up, not a blocker), and the
// shell invents no chat protocol. In-VR text entry is explicitly
// NOT in M1 (SCOPE.md) and is not defined here either —
// post() takes finished text; where the text comes from (mirror
// window, a future VR keyboard) is the caller's business. All
// of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves the real chat feed.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
// now_s is a monotonic caller clock in seconds; it must never
// go backwards for a log that already holds a message.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace lpoculus {

// --- One chat message -------------------------------------------------
// agent_id is the sender's SL agent UUID as handed over by the
// core; the log does not invent or validate its format, only
// that it is non-empty (<= 128 chars). display_name is
// non-empty (<= 128 chars). text is non-empty, at most
// max_text_chars bytes (UTF-8; SL counts bytes). from_self
// marks the wearer's own message (local echo). posted_s is
// log-owned: callers pass it as 0 and read it back from
// messages(); the log stamps it from post()'s now_s.
struct ChatMessage {
    std::string agent_id;
    std::string display_name;
    std::string text;
    bool from_self = false;  // input: local echo when true
    double posted_s = 0.0;   // log-owned output
};

// agent_id non-empty (<= 128), display_name non-empty (<= 128),
// text non-empty (<= max_text_chars bytes).
bool valid_chat_message(const ChatMessage& message,
                        std::size_t max_text_chars);

// --- Chat tuning ------------------------------------------------------
struct ChatConfig {
    std::size_t max_messages = 100;         // history cap; oldest drops
    std::size_t max_text_chars = 1024;      // per-message text cap (bytes)
    double bubble_lifetime_s = 8.0;         // a bubble lives this long
    double bubble_max_distance_m = 32.0;    // bubbles past this are hidden
    double bubble_head_height_m = 0.35;     // bubble anchor above the feet
    double bubble_half_fov_rad = 0.9;       // bubble must be inside this
    double retention_s = 300.0;             // history older than this prunes
};

// max_messages in [1, 1000], max_text_chars in [1, 4096],
// bubble_lifetime_s in (0, 120], bubble distance in (0, 1000],
// head height in (0, 2], half-FOV in (0, pi/2),
// retention_s in (0, 86400].
bool valid_chat_config(const ChatConfig& cfg);

// --- One visible chat bubble ------------------------------------------
// The sender's latest live message, anchored above the sender's
// feet. visible is false when the anchor is out of range or
// outside the bubble half-FOV — the bubble still exists (the
// message is live), it is just not drawn from this head pose.
struct ChatBubble {
    std::string agent_id;
    std::string display_name;
    std::string text;
    double anchor[3] = {0.0, 0.0, 0.0};
    double age_s = 0.0;
    bool visible = false;
};

// --- Nearby-chat log --------------------------------------------------
// Owns the history, the unread count, and the bubble geometry.
// post() is called for every chat line the core reports and for
// the wearer's own sent lines (from_self set). prune() is
// called once per frame with the same clock. bubble_for() is
// called once per frame per avatar the roster reports.
class ChatLog {
public:
    explicit ChatLog(const ChatConfig& config = ChatConfig())
        : config_(config) {}

    // Append one message, stamped posted_s = now_s. Refuses an
    // invalid message, a bad config, now_s < 0 / non-finite, or
    // now_s earlier than the newest posted message — leaving the
    // log untouched and setting last_error. Past the cap the
    // oldest message drops (and the read watermark slides with
    // it, so the unread count stays honest).
    bool post(const ChatMessage& message, double now_s);

    // Drop every message whose now_s - posted_s exceeds
    // retention_s; returns how many were dropped. Refuses a bad
    // config or now_s < 0 / non-finite, or now_s earlier than
    // the newest posted message (returns 0, sets last_error).
    // The read watermark slides with the dropped prefix.
    std::size_t prune(double now_s);

    // The sender's latest message, or false when the sender has
    // posted nothing (still in the log). Never sets last_error
    // for a missing sender — that is a normal state, not an
    // error.
    bool latest_from(const std::string& agent_id,
                     ChatMessage* out) const;

    // The sender's live bubble: the latest message when its age
    // (now_s - posted_s) is within bubble_lifetime_s — the
    // boundary is inclusive, exactly-at-lifetime still shows.
    // anchor is the sender's position + bubble_head_height_m on
    // +Z; visible is the range + half-FOV test from the head
    // pose (head forward = q*(1,0,0), as in the roster's name
    // tags). Returns false with no error when the sender has no
    // live message. Refuses NULL / non-finite positions or
    // orientation, a bad config, or now_s < 0 / non-finite
    // (returns false, sets last_error).
    bool bubble_for(const std::string& agent_id,
                    const double sender_position[3],
                    const double head_position[3],
                    const double head_orientation[4], double now_s,
                    ChatBubble* out) const;

    // History, oldest first. The returned reference is valid
    // until the next mutating call.
    const std::vector<ChatMessage>& messages() const { return messages_; }
    std::size_t count() const { return messages_.size(); }
    void clear();

    // Unread badge: messages posted since the last mark_read().
    std::size_t unread_count() const {
        return messages_.size() - read_count_;
    }
    void mark_read() { read_count_ = messages_.size(); }

    const ChatConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    // Erases the first `n` messages, sliding the read watermark
    // with the dropped prefix so unread stays honest.
    void drop_front(std::size_t n);

    ChatConfig config_;
    mutable std::string last_error_;
    std::vector<ChatMessage> messages_;
    std::size_t read_count_ = 0;  // leading messages considered read
};

}  // namespace lpoculus
