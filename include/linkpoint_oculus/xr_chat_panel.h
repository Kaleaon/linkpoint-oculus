// xr_chat_panel.h — M9 in-VR chat panel.
//
// The M9.1 logic half: the M4 ChatLog as clickable rows on the
// M7.1 panel pattern (xr_settings_panel.h), so the wearer can
// read nearby chat and reply without taking the headset off.
// It wires the chat log to the M6 VrKeyboard (xr_keyboard.h)
// through one UiPanel (xr_ui.h): one row per recent message,
// plus a Search row, a Type row and a Close row at the bottom.
//   * Rows, top to bottom, read live from the log every time
//     they are needed: rows 0..N-1 are the log's most recent
//     messages in arrival order (oldest first at the top —
//     the newest message sits just above the Search row), at
//     most max_rows of them, then the Search row, then the
//     Type row, then the Close row. The panel height follows
//     the live row count (0.1 m per row) — refresh()
//     recomputes it, the frame loop calls it once per frame (chat
//     arrives every frame), and the constructor calls it
//     once, so the geometry never silently disagrees with
//     the rows the panel shows. Row labels and clicks always
//     read the live log, so a message that pruned away after
//     the panel opened simply stops being a row.
//   * M11.4 search (the M10.5 follow-up): the panel holds an
//     optional ChatLogFilter (xr_chat_filter.h) as a
//     non-owning pointer, like the keyboard. While a filter
//     query is live, the message rows are the filter's
//     matches (newest first from the filter, re-ordered to
//     arrival order here, capped at max_rows like the
//     unfiltered list) instead of the log's most recent
//     messages. Clicking the Search row emits
//     kSearchRequested: the app opens the keyboard panel,
//     the wearer types the query there and submits, and the
//     app hands the submitted text back with
//     apply_search_query() — the panel never types itself
//     and never reads the keyboard's draft on its own, so
//     the same keyboard serves both the Type row (a chat
//     draft) and the Search row (a filter query) and the
//     app always knows which one the wearer was answering.
//     An empty query clears the filter (kSearchCleared);
//     a query that is too long for the filter is refused
//     and the previous query stays live. clear_search()
//     is the app's in-VR / mirror-window clear path (the
//     keyboard refuses an empty submit, so an empty draft
//     can never clear the filter by itself). The unread
//     badge is untouched by all of this — the filter never
//     calls mark_read() — so filtering cannot clear (or
//     fake) the badge.
//   * Row labels carry what the wearer needs at a glance:
//     "Name: text" for a remote message, "You: text" for a
//     local echo, truncated to 80 characters with "..."
//     when longer. The Search row reads "Search..." — or
//     "Search: <query>" while a filter is live, "Search...
//     (no keyboard)" without a keyboard, "Search... (no
//     filter)" without a filter — the Type row reads
//     "Type..." — or "Type... (no keyboard)" when the panel
//     was built without a keyboard — and the Close row
//     reads "Close".
//   * Clicking the Search row emits kSearchRequested (the
//     app opens the keyboard panel); clicking the Type row
//     emits kTypeRequested (the app opens the keyboard
//     panel). The wearer types there and submits;
//     submit_to_log() posts the draft to this same log as a
//     local echo, and the next refresh() shows it as the
//     newest row. Clicking a message row is refused —
//     messages are read-only, like the region panel's rows.
//     Clicking Close hides the panel.
//   * Opening the panel marks the log read: show() calls
//     log.mark_read(), so the unread badge clears the
//     moment the wearer sees the messages — the same
//     contract as opening a chat window on the flat viewer.
//     unread_badge() reads the live log ("3 unread", or ""
//     when nothing is unread) for the mirror window and for
//     whatever in-headset badge the Filament leg draws.
//     draft_line() reads the keyboard's live draft ("Draft:
//     hello", or "" when there is no keyboard or no draft)
//     so the panel can show what is being typed.
//     filter_line() reads the filter's live summary line
//     for the mirror window ("chat filter: 2 of 12
//     matching 'bob'", or "" with no filter attached).
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the log, the keyboard and the filter
// are the app's, held as non-owning pointers. Sending chat to the grid
// waits on the lp_* chat surface in linkpoint-base, which
// does not exist yet (follow-up, not a blocker), and the
// shell invents no chat protocol. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the panel and where it floats in
// the world are Windows-gated; where the panel lives is
// Joe's call when work reaches it. Coordinates follow the
// xr_math seam: SL world, z-up, metres. The panel faces
// its local +X, u along +Y, v along +Z, like every UiPanel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_chat.h"
#include "linkpoint_oculus/xr_chat_filter.h"
#include "linkpoint_oculus/xr_keyboard.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Row kinds --------------------------------------------------------
// kMessage: rows 0..N-1, one per recent chat message, oldest
// first. kSearch: the row that opens the keyboard for a filter
// query. kType: the row that opens the keyboard. kClose: the
// last row, hides the panel. kInvalid: no row there.
enum class ChatPanelRowKind : int {
    kMessage = 0,
    kType = 1,
    kClose = 2,
    kSearch = 3,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per call that did something, in order.
// kOpened / kClosed carry no message; kTypeRequested /
// kSearchRequested carry no message either — the app opens
// the keyboard panel. kSearchSet / kSearchCleared carry no
// message — the query is readable from the filter.
enum class ChatPanelEventKind : int {
    kOpened = 0,
    kTypeRequested = 1,
    kClosed = 2,
    kSearchRequested = 3,
    kSearchSet = 4,
    kSearchCleared = 5,
};

struct ChatPanelEvent {
    ChatPanelEventKind kind = ChatPanelEventKind::kOpened;
};

// --- Panel tuning -----------------------------------------------------
struct ChatPanelConfig {
    std::size_t max_rows = 10;  // messages listed, most recent first
};

// max_rows in [1, 100].
bool valid_chat_panel_config(const ChatPanelConfig& cfg);

// --- Panel geometry ---------------------------------------------------
// One row is 0.1 m high; the panel is 0.9 m wide. The height
// is row_count() * kChatPanelRowHeightM, recomputed by
// refresh() from the live log.
inline constexpr double kChatPanelRowHeightM = 0.1;
inline constexpr double kChatPanelWidthM = 0.9;
// A row label is truncated to this many characters, "..."
// included, when the message is longer.
inline constexpr std::size_t kChatPanelLabelMaxChars = 80;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings and teleport panels. The height is filled in by
// refresh() from the live row count (3 rows with an empty
// log: Search + Type + Close). The caller may pass any valid UiPanel
// instead.
UiPanel default_chat_panel(int panel_id = 0);

// --- In-VR chat panel -------------------------------------------------
// Owns the panel geometry and the visibility flag; the log, the
// keyboard and the filter are the app's, held as non-owning
// pointers (the keyboard may be null — the Type row is then
// refused — and the filter may be null — the Search row is
// then refused, and the rows are always the unfiltered log).
// events() returns this call's events after show() / hide() /
// handle_click() / handle_ui_event() / apply_search_query() /
// clear_search(); a refused call leaves the panel alone and
// sets last_error. The panel is valid only when built on a
// non-null log, a valid config, and a valid UiPanel; an
// invalid panel refuses every call.
class ChatPanel {
public:
    ChatPanel(ChatLog* log, VrKeyboard* keyboard, const UiPanel& panel,
              const ChatPanelConfig& config = ChatPanelConfig());
    ChatPanel(ChatLog* log, VrKeyboard* keyboard,
              const ChatPanelConfig& config = ChatPanelConfig());
    // With a filter: the Search row is live and the message
    // rows follow the filter while a query is set. A null
    // filter is the same as the constructors above.
    ChatPanel(ChatLog* log, VrKeyboard* keyboard, ChatLogFilter* filter,
              const UiPanel& panel,
              const ChatPanelConfig& config = ChatPanelConfig());
    ChatPanel(ChatLog* log, VrKeyboard* keyboard, ChatLogFilter* filter,
              const ChatPanelConfig& config = ChatPanelConfig());

    // Attach or detach the filter at runtime. Detaching (null)
    // returns the rows to the unfiltered log at once; the
    // filter's own query is untouched, so re-attaching it
    // restores the same filtered view. Attaching an invalid
    // filter is allowed — the rows fall back to the log and
    // the Search row is refused until the filter is valid.
    void set_filter(ChatLogFilter* filter) { filter_ = filter; }

    // True when the panel was built on a live log, a valid
    // config, and a valid panel. False panels refuse every
    // call. A null keyboard does NOT make the panel invalid
    // — the Type row is refused instead.
    bool is_valid() const { return valid_; }

    // The live row count: one per listed message plus the
    // Search, Type and Close rows (3 with an empty log). 0 when
    // the panel is invalid.
    int row_count() const;

    // The kind of a row: kMessage for rows 0..N-1, kSearch
    // for the third-to-last row, kType for the second-to-last
    // row, kClose for the last row, kInvalid out of range.
    ChatPanelRowKind row_kind(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // and region panels, with the same +1e-9 epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row.
    // "Name: text" for a message row ("You: text" for a
    // local echo), truncated to 80 characters with "..."
    // when longer; "Search..." for the Search row ("Search:
    // <query>" while a filter is live, "Search... (no
    // keyboard)" without a keyboard, "Search... (no filter)"
    // without a filter); "Type..." for the Type row ("Type...
    // (no keyboard)" without a keyboard); "Close" for the
    // last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (row_count() * 0.1 m). The frame loop calls this once per
    // frame (chat arrives every frame); the constructor
    // calls it once. Row labels and clicks read the live
    // log regardless, so only the geometry can go stale —
    // and only until the next refresh().
    void refresh();

    // Show the panel and mark the log read (the wearer sees
    // the messages, so the unread badge clears). Emits
    // kOpened. Refuses an invalid panel; showing an already
    // visible panel still marks read and still emits kOpened
    // (the wearer asked to see the chat again).
    bool show();
    // Hide the panel. Emits kClosed. Refuses a hidden or
    // invalid panel, leaving it alone.
    bool hide();

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. A message row is
    // refused (messages are read-only); the Search row emits
    // kSearchRequested (refused without a keyboard, without
    // a filter, or with an invalid filter); the Type row emits
    // kTypeRequested (refused without a keyboard); the Close
    // row hides the panel and emits kClosed. Refuses a
    // hidden or invalid panel, a non-finite u/v, or a v
    // outside [0, 1]; a refused click leaves the panel
    // alone. Returns true when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // The unread badge for the mirror window / in-headset
    // badge: "" when nothing is unread, otherwise "N unread".
    std::string unread_badge() const;
    // The keyboard's live draft for the mirror window: ""
    // when there is no keyboard or no draft, otherwise
    // "Draft: <text>" (truncated like a row label).
    std::string draft_line() const;
    // The filter's live summary line for the mirror window:
    // "" when there is no filter attached, otherwise the
    // filter's own line ("chat filter: 2 of 12 matching
    // 'bob'", "chat filter: no filter (12 messages)",
    // "chat filter: invalid").
    std::string filter_line() const;
    // One line for the mirror window: "chat: N messages
    // (M unread)".
    std::string summary_line() const;

    // The query the wearer typed for the Search row, handed
    // back by the app after the keyboard submit: an empty
    // query clears the filter. Emits kSearchSet for a
    // non-empty query, kSearchCleared for an empty one.
    // Refuses an invalid panel, no filter attached, an
    // invalid filter, or a query past the filter's cap —
    // leaving the previous query untouched and setting
    // last_error (from the filter's own error when the
    // filter refused).
    bool apply_search_query(const std::string& query);
    // Clear the filter: the same as apply_search_query("").
    // Emits kSearchCleared. Refuses with no filter attached
    // or an invalid filter.
    bool clear_search();
    // The filter's current query, "" when no filter is
    // attached (or the filter holds no query).
    std::string search_query() const;
    // True when a filter is attached, valid, and holding a
    // non-empty query — the message rows are filtered.
    bool is_filtering() const;

    const UiPanel& panel() const { return panel_; }
    ChatLog* log() const { return log_; }
    VrKeyboard* keyboard() const { return keyboard_; }
    ChatLogFilter* filter() const { return filter_; }
    const ChatPanelConfig& config() const { return config_; }
    const std::vector<ChatPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(ChatPanelEventKind kind);
    static const char* row_kind_name(ChatPanelRowKind kind);

private:
    // The messages this panel lists: the log's most recent
    // max_rows messages, in arrival order (oldest first) —
    // or, while a filter query is live, the filter's most
    // recent max_rows matches, in arrival order. Never more
    // than max_rows, never a copy the panel keeps — re-read
    // live on every call.
    std::vector<ChatMessage> listed_messages() const;
    // The label for one message, truncated to
    // kChatPanelLabelMaxChars with "..." when longer.
    static std::string message_label(const ChatMessage& message);
    // Truncate a label to kChatPanelLabelMaxChars with "...".
    static std::string truncate_label(const std::string& label);

    ChatLog* log_ = nullptr;
    VrKeyboard* keyboard_ = nullptr;
    ChatLogFilter* filter_ = nullptr;
    UiPanel panel_{};
    ChatPanelConfig config_;
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<ChatPanelEvent> events_;
};

}  // namespace lpoculus
