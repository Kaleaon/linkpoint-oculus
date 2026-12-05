// xr_keyboard_dispatch.h — M12 keyboard submit dispatch.
//
// The M12.3 logic half: the object that knows whether the M6
// keyboard is answering a chat draft or a search query — M11.4
// said "the app always knows which one the wearer was
// answering", and this is the object that knows. One submit
// target per keyboard opening:
//   * open_for_chat() arms the chat target (the M9.1 Type row);
//     open_for_search() arms the search target (the M11.4
//     Search row). Opening while a target is already armed is
//     refused — the armed target is the opening's purpose, and
//     a second opening has to wait for a submit or a close.
//   * submit_text() routes the submitted text to exactly one
//     destination and disarms: a chat draft posts to the chat
//     log as a local echo, a search query sets the chat
//     filter's query. Never both, never neither — a submit
//     with no target armed is refused, and a successful submit
//     reaches one destination only (the chat submit never
//     touches the filter, the search submit never touches
//     the log).
//   * close() disarms without routing, for when the keyboard
//     was dismissed or the panel closed by another path (the
//     panel manager closing the keyboard panel, the wearer
//     pressing dismiss): the target is forgotten, nothing is
//     posted or filtered.
// The dispatch never reads the keyboard's draft itself and
// never drives the keyboard: the keyboard's enter key already
// submits and clears the draft, carrying the text on its
// kSubmitted event, and the mirror window drives submit() the
// same way — the app hands that event text to submit_text().
// So the dispatch holds no keyboard pointer: it routes
// submitted text, and the keyboard is the app's, not the
// dispatch's. The log and the filter are the app's too, held
// as non-owning pointers — the caller keeps them alive for
// the dispatch's lifetime.
//   * Chat — the message is posted exactly as
//     VrKeyboard::submit_to_log posts it: agent_id /
//     display_name as given, from_self set, posted_s stamped
//     by the log from now_s. The log enforces its own clock
//     (finite, >= 0, never backwards) and message rules
//     (agent / display non-empty and <= 128 chars, text
//     non-empty and within the log's cap); a refusal leaves
//     the target armed, so the app can retry with the same
//     text — the text is the app's to keep, the dispatch
//     never holds a copy past the call.
//   * Search — the query is set on the filter verbatim; an
//     over-cap query is refused by the filter and the previous
//     query stays live. An empty text is refused for both
//     targets: the keyboard refuses an empty submit, and an
//     empty draft can never clear the filter by itself —
//     clear_search() on the panel is the app path for that.
//   * Validity — valid when built with at least one
//     destination (a log, a filter, or both); a dispatch with
//     neither can open nothing, so every call refuses.
//     open_for_chat() refuses without a log, open_for_search()
//     refuses without a filter or with an invalid filter.
// The dispatch carries no clock of its own — it holds no
// time-dependent state, the log enforces its own clock on
// chat submits, and search has no clock. Every mutating call
// clears events() first and then pushes that call's events,
// so events() always reads as "what this call did"; a refused
// call emits no events. Nothing here calls OpenXR, nothing
// renders, and nothing talks to the grid: sending chat to the
// grid waits on the lp_* chat surface in linkpoint-base,
// which does not exist yet (follow-up, not a blocker), and
// the shell invents no chat protocol. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_chat.h"
#include "linkpoint_oculus/xr_chat_filter.h"

namespace lpoculus {

// --- Submit target ----------------------------------------------------
// Which purpose the current keyboard opening serves. kNone
// means no opening is armed.
enum class KeyboardSubmitTarget : int {
    kNone = 0,    // no target armed
    kChat = 1,    // a chat draft (the Type row)
    kSearch = 2,  // a filter query (the Search row)
};

// --- Dispatch events --------------------------------------------------
// One event per call, in order. kTargetOpened carries "chat"
// or "search". kSubmittedToChat carries the posted draft.
// kSubmittedToSearch carries the applied query. kTargetClosed
// carries an empty text.
enum class KeyboardDispatchEventKind : int {
    kTargetOpened = 0,
    kSubmittedToChat = 1,
    kSubmittedToSearch = 2,
    kTargetClosed = 3,
};

struct KeyboardDispatchEvent {
    KeyboardDispatchEventKind kind =
        KeyboardDispatchEventKind::kTargetOpened;
    std::string text;
};

// --- Keyboard submit dispatch -----------------------------------------
// Owns the submit target for the current keyboard opening over
// the chat log and the chat filter the caller hands it. The
// log and the filter are optional individually (null means
// that destination is unwired) but at least one must be
// present — a dispatch with neither destination is invalid
// and refuses every call.
class KeyboardDispatch {
public:
    KeyboardDispatch(ChatLog* log, ChatLogFilter* filter = nullptr)
        : log_(log),
          filter_(filter),
          valid_(log != nullptr || filter != nullptr) {}

    // True when the dispatch was built with at least one
    // destination. False dispatches refuse every mutating
    // call.
    bool is_valid() const { return valid_; }

    // The armed submit target, kNone when no opening is
    // armed.
    KeyboardSubmitTarget target() const { return target_; }
    // True while a target is armed.
    bool is_open() const {
        return target_ != KeyboardSubmitTarget::kNone;
    }

    // Arm the chat target for this keyboard opening (the
    // Type row). Refuses on an invalid dispatch, a target
    // already armed, or no chat log attached — the target
    // untouched, last_error set, no event. On success emits
    // one kTargetOpened carrying "chat".
    bool open_for_chat();

    // Arm the search target for this keyboard opening (the
    // Search row). Refuses on an invalid dispatch, a target
    // already armed, no chat filter attached, or an invalid
    // filter — the target untouched, last_error set, no
    // event. On success emits one kTargetOpened carrying
    // "search".
    bool open_for_search();

    // Route the submitted text to the armed target and
    // disarm: a chat draft posts to the log as a local echo
    // (from_self), a search query sets the filter's query.
    // Refuses on an invalid dispatch, no target armed, or
    // empty text — the destinations untouched, last_error
    // set, no event. A destination refusal (the log's clock
    // or message rules, the filter's query cap) also leaves
    // the target armed and last_error set from the
    // destination's own error, so the app can retry with the
    // same text. On success emits one kSubmittedToChat /
    // kSubmittedToSearch carrying the text, and the target
    // clears — one submit per opening; the next draft needs
    // a fresh open_for_*.
    bool submit_text(const std::string& text,
                     const std::string& agent_id,
                     const std::string& display_name, double now_s);

    // Disarm without routing, for when the keyboard was
    // dismissed or the panel closed by another path: the
    // target is forgotten, nothing is posted or filtered.
    // Refuses only on an invalid dispatch. A close with no
    // target armed succeeds with no event (nothing was
    // open); a close that disarms a target emits one
    // kTargetClosed.
    bool close();

    // The destinations this dispatch routes to (non-owning;
    // null where unwired).
    ChatLog* log() const { return log_; }
    ChatLogFilter* filter() const { return filter_; }

    // This call's events, in order — what open_for_* /
    // submit_text / close did. A refused call leaves this
    // empty.
    const std::vector<KeyboardDispatchEvent>& events() const {
        return events_;
    }
    const std::string& last_error() const { return last_error_; }

    static const char* target_name(KeyboardSubmitTarget target);
    static const char* event_name(KeyboardDispatchEventKind kind);

private:
    ChatLog* log_ = nullptr;
    ChatLogFilter* filter_ = nullptr;
    bool valid_ = false;
    KeyboardSubmitTarget target_ = KeyboardSubmitTarget::kNone;
    std::vector<KeyboardDispatchEvent> events_;
    mutable std::string last_error_;
};

}  // namespace lpoculus
