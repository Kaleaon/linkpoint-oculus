// xr_chat_filter.h — M10 chat log search / filter.
//
// The M10.5 logic half: a filter view over the M4 ChatLog, so
// the wearer can find a message in a busy nearby-chat history
// without taking the headset off. It holds the log as a
// non-owning pointer (the log is the app's, like the chat
// panel's) and answers one question — which of the log's
// messages match the current query — newest first, so the most
// recent match is the one the wearer sees first:
//   * matching — the query is a case-insensitive substring
//     (ASCII fold, A-Z to a-z, the same fold as the M5.5
//     directory search) over the sender's display name plus
//     the message text, joined as "Name text" — the M9.1 chat
//     panel's row label without its colon, so a filter hit is
//     always a row the wearer recognises. A query that
//     matches the name alone, the text alone, or spans the
//     join ("alice hello") all hit; a local echo matches on
//     its stored display name, not on the "You:" label the
//     panel paints for it.
//   * empty query clears the filter — every message matches,
//     newest first, which is exactly the unfiltered log. There
//     is no "list everything" refusal here (unlike the M5.5
//     directory search): the log is capped at 100 messages by
//     the M4 config, so showing all of it is a panel, not a
//     flood. Any other query is matched literally — a
//     the join always carries the separator space.
//   * live, not snapshotted — filtered() re-reads the log on
//     every call, like the chat panel re-reads its rows, so a
//     message that arrives or prunes away after the query was
//     set shows up or drops out without the app re-running
//     the search. The filter keeps no copy of the messages.
//   * the unread badge is untouched — the filter never calls
//     mark_read() and never touches the log's read watermark,
//     so filtering cannot clear (or fake) the badge; a message
//     that arrives while a filter is set still increments the
//     unread count exactly as it would unfiltered.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the log is the app's, the filter only
// reads it. Sending chat to the grid waits on the lp_* chat
// surface in linkpoint-base, which does not exist yet
// (follow-up, not a blocker), and the shell invents no chat
// protocol. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
// against a real headset. The Filament leg that draws the
// filtered rows and the in-VR text entry for the query itself
// (the M6 keyboard, wired to a Search row on the chat panel)
// are the Windows-gated / not-yet-designed next chunks.
// Coordinates do not appear here at all: this is text over a
// log, not geometry.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_chat.h"

namespace lpoculus {

// --- Filter tuning ----------------------------------------------------
struct ChatFilterConfig {
    std::size_t max_query_chars = 128;  // query length cap (chars)
};

// max_query_chars in [1, 512].
bool valid_chat_filter_config(const ChatFilterConfig& cfg);

// --- Chat log filter --------------------------------------------------
// Owns the current query; the log is the app's, held as a
// non-owning pointer. filtered() returns the matching
// messages newest first. A refused call leaves the query
// untouched and sets last_error. The filter is valid only
// when built on a non-null log and a valid config; an
// invalid filter refuses every call.
class ChatLogFilter {
public:
    ChatLogFilter(ChatLog* log,
                  const ChatFilterConfig& config = ChatFilterConfig());

    // True when the filter was built on a live log and a valid
    // config. False filters refuse every call.
    bool is_valid() const { return valid_; }

    // Set the query. An empty query clears the filter (every
    // message matches). Refuses a query past max_query_chars
    // or an invalid filter, leaving the previous query
    // untouched.
    bool set_query(const std::string& query);
    // Clear the filter: the same as set_query("").
    bool clear();
    // The current query, "" when no filter is set.
    const std::string& query() const { return query_; }
    // True when a non-empty query is set.
    bool is_filtering() const { return !query_.empty(); }

    // The matching messages, newest first, read live from the
    // log on every call. With no filter set this is the whole
    // log, newest first. Empty when the log is empty or
    // nothing matches. Returns an empty list for an invalid
    // filter (and sets last_error).
    std::vector<ChatMessage> filtered() const;
    // How many messages match the current query (0 when the
    // log is empty or nothing matches; the log's size when
    // no filter is set). 0 for an invalid filter.
    std::size_t match_count() const;
    // How many messages the log holds, filtered or not. 0 for
    // an invalid filter.
    std::size_t total_count() const;

    // One line for the mirror window: "chat filter: 3 of 12
    // matching 'bob'" while filtering, "chat filter: no
    // filter (12 messages)" when the filter is clear, and
    // "chat filter: invalid" for an invalid filter.
    std::string summary_line() const;

    ChatLog* log() const { return log_; }
    const ChatFilterConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    // True when the message matches the current query: the
    // folded query occurs in the folded "Name: text" join.
    // With no filter set every message matches.
    bool matches(const ChatMessage& message) const;
    // Lowercase ASCII A-Z only; everything else passes
    // through — the same fold as the M5.5 directory search.
    static std::string fold_ascii(const std::string& text);

    ChatLog* log_ = nullptr;
    ChatFilterConfig config_;
    bool valid_ = false;
    std::string query_;
    mutable std::string last_error_;
};

}  // namespace lpoculus
