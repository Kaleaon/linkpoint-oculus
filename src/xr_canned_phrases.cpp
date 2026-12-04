// xr_canned_phrases.cpp — M10 canned chat phrases (see
// xr_canned_phrases.h).
#include "linkpoint_oculus/xr_canned_phrases.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The eight quick replies, in display order. All ASCII, so
// they always fit the keyboard's character set and the log's
// byte cap.
const char* kPhrases[] = {
    "Hello!", "Follow me", "Thank you", "BRB",
    "LOL",    "Yes",       "No",        "Goodbye!",
};
constexpr int kPhraseCount = 8;
// Close is the last row, after the eight phrases.
constexpr int kCloseRow = 8;
}  // namespace

int canned_phrase_count() { return kPhraseCount; }

const char* canned_phrase_text(int index) {
    if (index < 0 || index >= kPhraseCount) return nullptr;
    return kPhrases[index];
}

const char* phrase_target_name(PhraseTarget target) {
    switch (target) {
        case PhraseTarget::kDraft:
            return "to draft";
        case PhraseTarget::kSendDirect:
            return "direct send";
    }
    return "";
}

UiPanel default_canned_phrases_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kCannedPhraseWidthM;
    // Eight phrases + Close.
    panel.height_m = kCannedPhraseRowCount * kCannedPhraseRowHeightM;
    return panel;
}

const char* CannedPhrasesPanel::event_name(CannedPhraseEventKind kind) {
    switch (kind) {
        case CannedPhraseEventKind::kPhraseInserted:
            return "phrase-inserted";
        case CannedPhraseEventKind::kPhraseSent:
            return "phrase-sent";
        case CannedPhraseEventKind::kClosed:
            return "closed";
    }
    return "unknown";
}

const char* CannedPhrasesPanel::row_kind_name(CannedPhraseRowKind kind) {
    switch (kind) {
        case CannedPhraseRowKind::kPhrase:
            return "phrase";
        case CannedPhraseRowKind::kClose:
            return "close";
        case CannedPhraseRowKind::kInvalid:
            return "invalid";
    }
    return "unknown";
}

bool CannedPhrasesPanel::valid_identity(const std::string& agent_id,
                                        const std::string& display_name) {
    return !agent_id.empty() && agent_id.size() <= 128 &&
           !display_name.empty() && display_name.size() <= 128;
}

CannedPhrasesPanel::CannedPhrasesPanel(VrKeyboard* keyboard, ChatLog* log,
                                       const std::string& agent_id,
                                       const std::string& display_name,
                                       const UiPanel& panel)
    : keyboard_(keyboard),
      log_(log),
      agent_id_(agent_id),
      display_name_(display_name),
      panel_(panel) {
    // At least one usable destination: a keyboard for draft
    // inserts, or a log with a valid identity for direct
    // sends. A log with a bad identity is no destination at
    // all — the log would refuse every post.
    valid_ = valid_ui_panel(panel_) &&
             (keyboard_ != nullptr ||
              (log_ != nullptr && valid_identity(agent_id_, display_name_)));
}

CannedPhrasesPanel::CannedPhrasesPanel(VrKeyboard* keyboard, ChatLog* log,
                                       const std::string& agent_id,
                                       const std::string& display_name)
    : CannedPhrasesPanel(keyboard, log, agent_id, display_name,
                         default_canned_phrases_panel()) {}

CannedPhrasesPanel::CannedPhrasesPanel(VrKeyboard* keyboard)
    : CannedPhrasesPanel(keyboard, nullptr, "", "",
                         default_canned_phrases_panel()) {}

int CannedPhrasesPanel::row_count() const {
    return valid_ ? kCannedPhraseRowCount : 0;
}

CannedPhraseRowKind CannedPhrasesPanel::row_kind(int row) const {
    if (!valid_ || row < 0 || row >= kCannedPhraseRowCount) {
        return CannedPhraseRowKind::kInvalid;
    }
    if (row < kPhraseCount) {
        return CannedPhraseRowKind::kPhrase;
    }
    return CannedPhraseRowKind::kClose;
}

std::string CannedPhrasesPanel::phrase_for_row(int row) {
    const char* text = canned_phrase_text(row);
    return text == nullptr ? "" : text;
}

int CannedPhrasesPanel::row_at(double v) const {
    if (!valid_ || !std::isfinite(v) || v < 0.0 || v > 1.0) {
        return -1;
    }
    // A click exactly on a row boundary belongs to the row
    // below it (the higher index) — the same convention as
    // the settings, logout, teleport, friends, region, chat,
    // details, mute, scope, and gesture picker panels. The
    // +1e-9 is load-bearing: 1.0 - 0.8 is 0.19999999999999996
    // in binary floating point, so (1.0 - v) * count lands
    // just under the integer on an exact decimal boundary.
    int row = static_cast<int>((1.0 - v) * kCannedPhraseRowCount + 1e-9);
    if (row >= kCannedPhraseRowCount) {
        row = kCannedPhraseRowCount - 1;
    }
    return row;
}

std::string CannedPhrasesPanel::row_label(int row) const {
    if (!valid_ || row < 0 || row >= kCannedPhraseRowCount) {
        return "";
    }
    if (row == kCloseRow) {
        return "Close";
    }
    return phrase_for_row(row);
}

bool CannedPhrasesPanel::set_target(PhraseTarget target) {
    if (target != PhraseTarget::kDraft &&
        target != PhraseTarget::kSendDirect) {
        last_error_ = "invalid phrase target";
        return false;
    }
    target_ = target;
    return true;
}

bool CannedPhrasesPanel::handle_click(double u, double v, double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid canned phrases panel";
        return false;
    }
    if (!visible_) {
        last_error_ = "canned phrases panel is hidden";
        return false;
    }
    if (!std::isfinite(u) || !std::isfinite(v)) {
        last_error_ = "click coordinates must be finite";
        return false;
    }
    if (v < 0.0 || v > 1.0) {
        last_error_ = "click is outside the panel";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    const int row = row_at(v);
    if (row < 0) {
        last_error_ = "click is outside the panel";
        return false;
    }
    if (row == kCloseRow) {
        visible_ = false;
        events_.push_back(CannedPhraseEvent{
            CannedPhraseEventKind::kClosed, "", now_s});
        return true;
    }
    const std::string phrase = phrase_for_row(row);
    if (target_ == PhraseTarget::kDraft) {
        if (keyboard_ == nullptr) {
            last_error_ = "no keyboard for draft insert";
            return false;
        }
        // A space separates the phrase from text the wearer
        // already typed, so "meet me" + "Follow me" reads as
        // two words, not one. No separator on an empty draft
        // or after a trailing space the wearer typed.
        std::string insert = phrase;
        if (!keyboard_->text().empty() &&
            keyboard_->text().back() != ' ') {
            insert = " " + phrase;
        }
        if (!keyboard_->insert_text(insert)) {
            last_error_ = keyboard_->last_error();
            return false;
        }
        events_.push_back(CannedPhraseEvent{
            CannedPhraseEventKind::kPhraseInserted, phrase, now_s});
        return true;
    }
    // kSendDirect.
    if (log_ == nullptr) {
        last_error_ = "no chat log for direct send";
        return false;
    }
    if (!valid_identity(agent_id_, display_name_)) {
        last_error_ = "invalid sender identity";
        return false;
    }
    ChatMessage message;
    message.agent_id = agent_id_;
    message.display_name = display_name_;
    message.text = phrase;
    message.from_self = true;
    if (!log_->post(message, now_s)) {
        last_error_ = log_->last_error();
        return false;
    }
    events_.push_back(CannedPhraseEvent{
        CannedPhraseEventKind::kPhraseSent, phrase, now_s});
    return true;
}

bool CannedPhrasesPanel::handle_ui_event(const UiEvent& event,
                                         double now_s) {
    if (event.kind != UiEventKind::kClick ||
        event.panel_id != panel_.id) {
        return false;
    }
    return handle_click(event.u, event.v, now_s);
}

std::string CannedPhrasesPanel::summary_line() const {
    if (!valid_) {
        return "canned phrases panel: invalid";
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer),
                  "Canned phrases: %d phrases (%s)", kPhraseCount,
                  phrase_target_name(target_));
    return std::string(buffer);
}

}  // namespace lpoculus
