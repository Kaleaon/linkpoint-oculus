// xr_keyboard.h — M6 in-VR text entry.
//
// The M6.6 logic half: the missing leg from M4 chat — a
// laser-pointer keyboard panel the wearer types on with the
// Touch trigger, feeding the chat log's local echo. This
// header is the half that IS provable on the Linux dev VM:
// the key map + the edit-buffer state machine. The Filament
// leg that draws the keyboard panel and maps the aim ray's
// panel uv to a (row, col) cell is the Windows-gated next
// chunk, and what the panel looks like is Joe's call when
// work reaches it.
//   * Layout — a fixed 5-row grid, one key per cell:
//       row 0: 1 2 3 4 5 6 7 8 9 0
//       row 1: q w e r t y u i o p
//       row 2: a s d f g h j k l
//       row 3: shift z x c v b n m backspace
//       row 4: space enter dismiss
//     Digits shift to ! @ # $ % ^ & * ( ), letters shift to
//     upper case. key_at() / row_key_count() let the panel
//     leg (and the harness) address a key by (row, col)
//     without knowing the map by heart.
//   * Shift — one-shot: pressing shift arms it, the next
//     character key types its shifted label and disarms it.
//     Pressing shift while armed disarms it. Space,
//     backspace, enter and dismiss do NOT consume shift —
//     only a character key does — so shift, space, letter
//     still types the capital.
//   * Buffer — the draft text, capped at max_chars
//     (default 1024, the ChatConfig max_text_chars, so a
//     submitted draft always fits the log). A character key
//     past the cap is refused: the buffer is untouched, the
//     shift stays armed, last_error is set. Backspace on an
//     empty buffer is a no-op success (nothing to delete,
//     no event) — that is a normal idle press, not an error.
//     insert_text() pastes literal text instead (the
//     canned-phrases path): verbatim, shift untouched, one
//     kCharTyped event per appended byte, the same cap
//     refusal when it would overflow.
//   * Submit / dismiss — the enter key submits: the draft
//     must be non-empty (an empty submit is refused, like
//     the log refusing empty text), the submitted text is
//     carried on the kSubmitted event and the buffer +
//     shift clear. The dismiss key clears the draft and the
//     shift and emits kDismissed; dismissing an empty draft
//     still succeeds. submit_to_log() posts the draft to a
//     ChatLog as a local echo (from_self) and clears it on
//     success — that is the keyboard's whole job — and
//     refuses (leaving the draft untouched) when the draft
//     is empty, the agent id / display name is invalid, or
//     the log refuses the post (bad clock, bad config).
//   * Events — every press_key() / submit() / dismiss() /
//     submit_to_log() call clears events() first and then
//     pushes that call's events, so events() always reads
//     as "what this call did". A refused call emits no
//     events and leaves the buffer and the shift untouched.
//     clear() is silent (no event) and always succeeds.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: no lp_* chat surface exists in
// linkpoint-base yet — the log post is the shell-side state
// the core calls will feed when that surface lands
// (follow-up, not a blocker), and the shell invents no
// chat protocol. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// the real keyboard panel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_chat.h"

namespace lpoculus {

// --- One keyboard key ---------------------------------------------------
// kind says what the key does; label is what the panel draws
// (unshifted); shifted_label is what a character key types
// while shift is armed (empty for non-character keys — space,
// backspace, enter and dismiss have no shifted form).
enum class KeyboardKeyKind : int {
    kChar = 0,       // types label, or shifted_label while armed
    kShift = 1,      // arms / disarms the one-shot shift
    kBackspace = 2,  // deletes the last buffer character
    kSpace = 3,      // types one space (never consumes shift)
    kEnter = 4,      // submits the draft
    kDismiss = 5,    // clears the draft
};

struct KeyboardKey {
    KeyboardKeyKind kind = KeyboardKeyKind::kChar;
    std::string label;
    std::string shifted_label;
};

// The fixed layout: 5 rows. Row key counts, in order:
// 10, 10, 9, 9, 3.
int keyboard_row_count();

// Keys in the given row, or 0 for a row outside [0, 5).
int keyboard_row_key_count(int row);

// The key at (row, col), or false for a cell outside the
// layout (row outside [0, 5), col outside the row's count).
// Never sets last_error — an out-of-layout cell is a normal
// lookup miss, not an error.
bool keyboard_key_at(int row, int col, KeyboardKey* out);

// --- Keyboard tuning ----------------------------------------------------
struct KeyboardConfig {
    std::size_t max_chars = 1024;  // draft cap, in bytes (ASCII keys)
};

// max_chars in [1, 4096].
bool valid_keyboard_config(const KeyboardConfig& cfg);

// --- Keyboard events ----------------------------------------------------
// One call's events, in order. kCharTyped carries the appended
// character (one ASCII byte, shifted when shift was armed).
// kBackspace carries an empty text. kShiftChanged carries
// "armed" or "cleared". kSubmitted carries the submitted
// draft. kDismissed carries an empty text.
enum class KeyboardEventKind : int {
    kCharTyped = 0,
    kBackspace = 1,
    kShiftChanged = 2,
    kSubmitted = 3,
    kDismissed = 4,
};

struct KeyboardEvent {
    KeyboardEventKind kind = KeyboardEventKind::kCharTyped;
    std::string text;
};

// --- In-VR keyboard -----------------------------------------------------
// Owns the draft buffer, the one-shot shift, and the events of
// the last call. press_key() is the laser-pointer path (the
// panel leg maps the aim ray's uv to a cell); submit() /
// dismiss() are the same paths the mirror window can drive
// without the panel.
class VrKeyboard {
public:
    explicit VrKeyboard(const KeyboardConfig& config = KeyboardConfig())
        : config_(config) {}

    // Press the key at (row, col). Refuses a cell outside the
    // layout or a bad config (last_error set, the buffer and
    // the shift untouched, no events). A character key past
    // the draft cap is refused the same way — and the shift
    // stays armed, since nothing was typed. Backspace on an
    // empty buffer succeeds with no event. Enter on an empty
    // draft is refused (an empty submit is refused, like the
    // log refusing empty text). On success exactly one event
    // is emitted, except backspace-on-empty (none) and a
    // shift press (one kShiftChanged).
    bool press_key(int row, int col);

    // Submit the draft: refuses an empty draft or a bad
    // config (last_error set, the buffer untouched, no
    // event). On success emits one kSubmitted carrying the
    // draft, then clears the buffer and the shift.
    bool submit();

    // Dismiss the draft: clears the buffer and the shift and
    // emits one kDismissed. Always succeeds, even on an
    // empty draft. Refuses only a bad config (last_error
    // set, no event).
    bool dismiss();

    // Insert literal text at the end of the draft (a paste,
    // not a key press): the text goes in verbatim — the
    // one-shot shift is neither consumed nor applied, so a
    // phrase keeps the case it was written in. Refuses empty
    // text, a bad config, or text that would take the draft
    // past the cap (last_error set, the buffer and the shift
    // untouched, no events). On success emits one
    // kCharTyped event per appended byte, in order, so the
    // event stream reads the same as typing the text.
    bool insert_text(const std::string& text);

    // Post the draft to a chat log as a local echo
    // (from_self) and clear it on success — the keyboard's
    // whole job. Refuses an empty draft, an invalid agent id
    // / display name, or a log that refuses the post (bad
    // clock, bad config): the draft is left untouched and
    // last_error is set (from the log's own error when the
    // log refused). On success emits one kSubmitted
    // carrying the draft, then clears the buffer and the
    // shift. agent_id / display_name follow the chat log's
    // rules (non-empty, <= 128 chars); now_s follows the
    // log's clock rules (finite, >= 0, never backwards).
    bool submit_to_log(ChatLog& log, const std::string& agent_id,
                       const std::string& display_name, double now_s);

    // Clear the draft and the shift. Silent (no event),
    // always succeeds.
    void clear();

    // The current draft.
    const std::string& text() const { return text_; }
    bool empty() const { return text_.empty(); }
    std::size_t size() const { return text_.size(); }
    // True while the one-shot shift is armed.
    bool shift_armed() const { return shift_armed_; }

    const KeyboardConfig& config() const { return config_; }
    const std::vector<KeyboardEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(KeyboardEventKind kind);
    static const char* key_kind_name(KeyboardKeyKind kind);

private:
    // The shared submit path for press_key(enter) and
    // submit(): validates, emits kSubmitted, clears.
    // Assumes events() was already cleared by the caller.
    bool submit_inner();

    KeyboardConfig config_;
    mutable std::string last_error_;
    std::string text_;
    bool shift_armed_ = false;
    std::vector<KeyboardEvent> events_;
};

}  // namespace lpoculus
