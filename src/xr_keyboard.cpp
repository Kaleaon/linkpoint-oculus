// xr_keyboard.cpp — M6 in-VR text entry (logic half).
//
// The fixed key map lives in a table; press_key() dispatches
// on the key kind. See the header for the contract.
#include "linkpoint_oculus/xr_keyboard.h"

#include <cmath>

namespace lpoculus {
namespace {

// One layout row: the keys in order. A character key is
// written as {kind, label, shifted}; a special key as
// {kind, label} with an empty shifted label.
const KeyboardKey kRows[][10] = {
    // Row 0: digits (shifted: ! @ # $ % ^ & * ( )).
    {{KeyboardKeyKind::kChar, "1", "!"},
     {KeyboardKeyKind::kChar, "2", "@"},
     {KeyboardKeyKind::kChar, "3", "#"},
     {KeyboardKeyKind::kChar, "4", "$"},
     {KeyboardKeyKind::kChar, "5", "%"},
     {KeyboardKeyKind::kChar, "6", "^"},
     {KeyboardKeyKind::kChar, "7", "&"},
     {KeyboardKeyKind::kChar, "8", "*"},
     {KeyboardKeyKind::kChar, "9", "("},
     {KeyboardKeyKind::kChar, "0", ")"}},
    // Row 1: qwertyuiop.
    {{KeyboardKeyKind::kChar, "q", "Q"},
     {KeyboardKeyKind::kChar, "w", "W"},
     {KeyboardKeyKind::kChar, "e", "E"},
     {KeyboardKeyKind::kChar, "r", "R"},
     {KeyboardKeyKind::kChar, "t", "T"},
     {KeyboardKeyKind::kChar, "y", "Y"},
     {KeyboardKeyKind::kChar, "u", "U"},
     {KeyboardKeyKind::kChar, "i", "I"},
     {KeyboardKeyKind::kChar, "o", "O"},
     {KeyboardKeyKind::kChar, "p", "P"}},
    // Row 2: asdfghjkl.
    {{KeyboardKeyKind::kChar, "a", "A"},
     {KeyboardKeyKind::kChar, "s", "S"},
     {KeyboardKeyKind::kChar, "d", "D"},
     {KeyboardKeyKind::kChar, "f", "F"},
     {KeyboardKeyKind::kChar, "g", "G"},
     {KeyboardKeyKind::kChar, "h", "H"},
     {KeyboardKeyKind::kChar, "j", "J"},
     {KeyboardKeyKind::kChar, "k", "K"},
     {KeyboardKeyKind::kChar, "l", "L"},
     {}},
    // Row 3: shift + zxcvbnm + backspace.
    {{KeyboardKeyKind::kShift, "shift", ""},
     {KeyboardKeyKind::kChar, "z", "Z"},
     {KeyboardKeyKind::kChar, "x", "X"},
     {KeyboardKeyKind::kChar, "c", "C"},
     {KeyboardKeyKind::kChar, "v", "V"},
     {KeyboardKeyKind::kChar, "b", "B"},
     {KeyboardKeyKind::kChar, "n", "N"},
     {KeyboardKeyKind::kChar, "m", "M"},
     {KeyboardKeyKind::kBackspace, "backspace", ""},
     {}},
    // Row 4: space + enter + dismiss.
    {{KeyboardKeyKind::kSpace, "space", ""},
     {KeyboardKeyKind::kEnter, "enter", ""},
     {KeyboardKeyKind::kDismiss, "dismiss", ""},
     {},
     {},
     {},
     {},
     {},
     {},
     {}},
};

const int kRowKeyCounts[] = {10, 10, 9, 9, 3};

}  // namespace

int keyboard_row_count() { return 5; }

int keyboard_row_key_count(int row) {
    if (row < 0 || row >= keyboard_row_count()) return 0;
    return kRowKeyCounts[row];
}

bool keyboard_key_at(int row, int col, KeyboardKey* out) {
    if (out == nullptr) return false;
    if (row < 0 || row >= keyboard_row_count()) return false;
    if (col < 0 || col >= kRowKeyCounts[row]) return false;
    *out = kRows[row][col];
    return true;
}

bool valid_keyboard_config(const KeyboardConfig& cfg) {
    return cfg.max_chars >= 1 && cfg.max_chars <= 4096;
}

const char* VrKeyboard::event_name(KeyboardEventKind kind) {
    switch (kind) {
        case KeyboardEventKind::kCharTyped: return "char_typed";
        case KeyboardEventKind::kBackspace: return "backspace";
        case KeyboardEventKind::kShiftChanged: return "shift_changed";
        case KeyboardEventKind::kSubmitted: return "submitted";
        case KeyboardEventKind::kDismissed: return "dismissed";
    }
    return "unknown";
}

const char* VrKeyboard::key_kind_name(KeyboardKeyKind kind) {
    switch (kind) {
        case KeyboardKeyKind::kChar: return "char";
        case KeyboardKeyKind::kShift: return "shift";
        case KeyboardKeyKind::kBackspace: return "backspace";
        case KeyboardKeyKind::kSpace: return "space";
        case KeyboardKeyKind::kEnter: return "enter";
        case KeyboardKeyKind::kDismiss: return "dismiss";
    }
    return "unknown";
}

bool VrKeyboard::press_key(int row, int col) {
    events_.clear();
    if (!valid_keyboard_config(config_)) {
        last_error_ = "invalid keyboard config";
        return false;
    }
    KeyboardKey key;
    if (!keyboard_key_at(row, col, &key)) {
        last_error_ = "key cell outside the layout";
        return false;
    }
    switch (key.kind) {
        case KeyboardKeyKind::kChar: {
            const std::string& typed =
                shift_armed_ && !key.shifted_label.empty()
                    ? key.shifted_label
                    : key.label;
            if (text_.size() + typed.size() > config_.max_chars) {
                last_error_ = "draft past the character cap";
                return false;
            }
            text_ += typed;
            shift_armed_ = false;
            KeyboardEvent event;
            event.kind = KeyboardEventKind::kCharTyped;
            event.text = typed;
            events_.push_back(event);
            return true;
        }
        case KeyboardKeyKind::kShift: {
            shift_armed_ = !shift_armed_;
            KeyboardEvent event;
            event.kind = KeyboardEventKind::kShiftChanged;
            event.text = shift_armed_ ? "armed" : "cleared";
            events_.push_back(event);
            return true;
        }
        case KeyboardKeyKind::kBackspace: {
            if (text_.empty()) return true;  // no-op, no event
            text_.pop_back();
            KeyboardEvent event;
            event.kind = KeyboardEventKind::kBackspace;
            events_.push_back(event);
            return true;
        }
        case KeyboardKeyKind::kSpace: {
            if (text_.size() + 1 > config_.max_chars) {
                last_error_ = "draft past the character cap";
                return false;
            }
            text_ += ' ';
            KeyboardEvent event;
            event.kind = KeyboardEventKind::kCharTyped;
            event.text = " ";
            events_.push_back(event);
            return true;
        }
        case KeyboardKeyKind::kEnter:
            return submit_inner();
        case KeyboardKeyKind::kDismiss: {
            text_.clear();
            shift_armed_ = false;
            KeyboardEvent event;
            event.kind = KeyboardEventKind::kDismissed;
            events_.push_back(event);
            return true;
        }
    }
    last_error_ = "unknown key kind";
    return false;
}

bool VrKeyboard::submit_inner() {
    if (text_.empty()) {
        last_error_ = "nothing to submit";
        return false;
    }
    KeyboardEvent event;
    event.kind = KeyboardEventKind::kSubmitted;
    event.text = text_;
    events_.push_back(event);
    text_.clear();
    shift_armed_ = false;
    return true;
}

bool VrKeyboard::submit() {
    events_.clear();
    if (!valid_keyboard_config(config_)) {
        last_error_ = "invalid keyboard config";
        return false;
    }
    return submit_inner();
}

bool VrKeyboard::dismiss() {
    events_.clear();
    if (!valid_keyboard_config(config_)) {
        last_error_ = "invalid keyboard config";
        return false;
    }
    text_.clear();
    shift_armed_ = false;
    KeyboardEvent event;
    event.kind = KeyboardEventKind::kDismissed;
    events_.push_back(event);
    return true;
}

bool VrKeyboard::insert_text(const std::string& text) {
    events_.clear();
    if (!valid_keyboard_config(config_)) {
        last_error_ = "invalid keyboard config";
        return false;
    }
    if (text.empty()) {
        last_error_ = "nothing to insert";
        return false;
    }
    if (text_.size() + text.size() > config_.max_chars) {
        last_error_ = "draft past the character cap";
        return false;
    }
    text_ += text;
    for (char c : text) {
        KeyboardEvent event;
        event.kind = KeyboardEventKind::kCharTyped;
        event.text = std::string(1, c);
        events_.push_back(event);
    }
    return true;
}

bool VrKeyboard::submit_to_log(ChatLog& log, const std::string& agent_id,
                               const std::string& display_name,
                               double now_s) {
    events_.clear();
    if (!valid_keyboard_config(config_)) {
        last_error_ = "invalid keyboard config";
        return false;
    }
    if (text_.empty()) {
        last_error_ = "nothing to submit";
        return false;
    }
    ChatMessage message;
    message.agent_id = agent_id;
    message.display_name = display_name;
    message.text = text_;
    message.from_self = true;
    if (!log.post(message, now_s)) {
        last_error_ = log.last_error();
        return false;
    }
    KeyboardEvent event;
    event.kind = KeyboardEventKind::kSubmitted;
    event.text = text_;
    events_.push_back(event);
    text_.clear();
    shift_armed_ = false;
    return true;
}

void VrKeyboard::clear() {
    text_.clear();
    shift_armed_ = false;
}

}  // namespace lpoculus
