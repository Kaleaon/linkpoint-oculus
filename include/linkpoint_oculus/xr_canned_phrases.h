// xr_canned_phrases.h — M10 canned chat phrases.
//
// The M10.3 logic half: quick replies on the M7.1 panel
// pattern (xr_settings_panel.h), so the wearer can answer
// without typing on the M6 keyboard — the follow-up the
// M9 communication queue left open. Eight fixed phrases
// ("Hello!", "Follow me", "Thank you", "BRB", "LOL", "Yes",
// "No", "Goodbye!") as rows, then a Close row. Since M16.3
// the wearer's own phrases join them: a CustomPhrasesStore
// (xr_custom_phrases.h) holds up to eight custom phrases,
// merged after the fixed eight in store order, then Close —
// so the panel grows from nine rows to at most seventeen.
// Clicking a phrase row does one of two things, chosen by the target:
//   * kDraft (the default) — the phrase drops into the M6
//     keyboard draft (VrKeyboard::insert_text), with a
//     single space separating it from whatever the wearer
//     already typed, so they can edit before sending. The
//     keyboard's cap still applies: a phrase that would
//     overflow the draft is refused and the draft is left
//     untouched.
//   * kSendDirect — the phrase posts straight into the M4
//     chat log as a local echo (from_self), the same local
//     echo the keyboard's submit_to_log() produces, so it
//     appears in the same history and the same mirror-window
//     list as remote chat, in order.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: sending a phrase to the grid waits on
// the lp_* chat surface in linkpoint-base, which does not
// exist yet (follow-up, not a blocker), and the shell
// invents no chat protocol. The keyboard and the log are
// the app's, held as non-owning pointers. All of it is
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
#include "linkpoint_oculus/xr_custom_phrases.h"
#include "linkpoint_oculus/xr_keyboard.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- The phrase table -------------------------------------------------
// Eight fixed quick replies, in display order.
int canned_phrase_count();

// The phrase at `index` (0..7), or nullptr for an index
// outside the table. The returned string lives for the
// process lifetime.
const char* canned_phrase_text(int index);

// --- Phrase target ----------------------------------------------------
// kDraft: a click drops the phrase into the keyboard draft.
// kSendDirect: a click posts the phrase to the chat log as
// a local echo.
enum class PhraseTarget : int {
    kDraft = 0,
    kSendDirect = 1,
};

// "to draft" / "direct send"; "" for anything else.
const char* phrase_target_name(PhraseTarget target);

// --- Row kinds --------------------------------------------------------
// kPhrase: rows 0..phrase_row_count()-1, one per phrase —
// the eight fixed phrases first, then the custom phrases
// in store order. kClose: the last row, hides the panel.
// kInvalid: no row there.
enum class CannedPhraseRowKind : int {
    kPhrase = 0,
    kClose = 1,
    kInvalid = -1,
};

// --- Panel events -----------------------------------------------------
// One event per click that did something, in order.
// kPhraseInserted / kPhraseSent carry the phrase that was
// inserted / sent; kClosed carries an empty text. at_s is
// the click's time (the log's stamp for a sent phrase).
enum class CannedPhraseEventKind : int {
    kPhraseInserted = 0,
    kPhraseSent = 1,
    kClosed = 2,
};

struct CannedPhraseEvent {
    CannedPhraseEventKind kind = CannedPhraseEventKind::kPhraseInserted;
    std::string text;
    double at_s = 0.0;
};

// --- Panel geometry ---------------------------------------------------
// Eight phrase rows + Close, before any custom phrases.
// One row is 0.1 m high; the panel is 0.9 m wide.
inline constexpr int kCannedPhraseRowCount = 9;
inline constexpr double kCannedPhraseRowHeightM = 0.1;
inline constexpr double kCannedPhraseWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings, teleport, and friends panels. The height is nine
// rows: eight phrases + Close. The caller may pass any
// valid UiPanel instead.
UiPanel default_canned_phrases_panel(int panel_id = 0);

// --- Canned phrases panel ---------------------------------------------
// Owns the panel geometry, the visibility flag, and the
// target; the keyboard and the log are the app's, held as
// non-owning pointers, and the identity (agent id / display
// name) is the wearer's, for the direct-send post. The
// custom-phrase store is the app's too, held as a non-owning
// pointer (null when no custom phrases are wired — the panel
// is then just the fixed eight + Close, exactly as M10.3
// built it). events() returns this click's events after
// handle_click() / handle_ui_event(); a refused click leaves
// the draft and the log alone and sets last_error. The panel
// is valid only when built on a valid UiPanel and at least
// one usable destination: a keyboard, or a log with a valid
// identity (non-empty, <= 128 chars each, the chat log's
// rule). An invalid panel refuses every click.
class CannedPhrasesPanel {
public:
    CannedPhrasesPanel(VrKeyboard* keyboard, ChatLog* log,
                       const std::string& agent_id,
                       const std::string& display_name,
                       const UiPanel& panel,
                       CustomPhrasesStore* custom_store = nullptr);
    CannedPhrasesPanel(VrKeyboard* keyboard, ChatLog* log,
                       const std::string& agent_id,
                       const std::string& display_name,
                       CustomPhrasesStore* custom_store = nullptr);
    explicit CannedPhrasesPanel(VrKeyboard* keyboard);

    // True when the panel was built on a valid panel and at
    // least one usable destination. False panels refuse
    // every click.
    bool is_valid() const { return valid_; }

    // The custom phrases wired to this panel (0 when no
    // store is wired).
    int custom_phrase_count() const {
        return custom_store_ != nullptr ? custom_store_->count() : 0;
    }
    // The phrase rows: eight fixed + the custom phrases.
    int phrase_row_count() const {
        return valid_ ? canned_phrase_count() + custom_phrase_count()
                      : 0;
    }

    // The row count: phrase rows + Close (9 with no custom
    // phrases, up to 17). 0 when the panel is invalid.
    int row_count() const;

    // The kind of a row: kPhrase for a phrase row, kClose
    // for the last row, kInvalid out of range.
    CannedPhraseRowKind row_kind(int row) const;

    // The phrase of a phrase row (the table entry for rows
    // 0..7), "" for any other row. Never fails.
    static std::string phrase_for_row(int row);

    // The phrase of a phrase row in the merged view: the
    // fixed table for rows 0..7, the store's phrases in
    // order after them, "" for the Close row or any other
    // row. Never fails.
    std::string phrase_at_row(int row) const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, teleport, friends,
    // region, chat, details, mute, scope, and gesture
    // picker panels, with the same +1e-9 epsilon.
    int row_at(double v) const;

    // The label for a row, "" for an out-of-range row. The
    // phrase itself for a phrase row; "Close" for the last row.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count
    // (the M7.5 teleport panel's refresh): the height is
    // row_count() rows of 0.1 m, so adding or removing a
    // custom phrase grows or shrinks the panel. Called by
    // the constructor when a store is wired, and by a
    // successful add / remove below.
    void refresh();

    // The target a phrase click goes to: the keyboard draft,
    // or straight to the chat log as a local echo.
    PhraseTarget target() const { return target_; }
    // Switch targets. Refuses anything that is not kDraft
    // or kSendDirect (last_error set, the target untouched).
    // Switching never moves text: a half-typed draft stays
    // in the keyboard, a sent phrase stays in the log.
    bool set_target(PhraseTarget target);

    // Add a custom phrase through the wired store (M16.3):
    // a direct action, not a row click — it works whether
    // or not the panel is visible, the way the M15.4 unmutes
    // do. Refuses with no store wired, or when the store
    // refuses (empty, too long, a newline, a duplicate, or
    // the list full) — and additionally when the phrase is
    // already one of the fixed eight, so the merged panel
    // never shows the same reply twice. On success the
    // panel grows by one row (refresh) and the phrase is
    // persisted write-through by the store.
    bool add_custom_phrase(const std::string& text);
    // Rename a custom phrase by its custom index
    // (0..custom_phrase_count()-1). A direct action, not a
    // row click. Refuses with no store wired, a bad index,
    // or a new text the add would refuse (including a
    // phrase already in the fixed eight). A rename never
    // changes the row count, so no refresh runs.
    bool rename_custom_phrase(int index, const std::string& text);
    // Remove a custom phrase by its custom index. A direct
    // action, not a row click. Refuses with no store wired
    // or a bad index. On success the panel shrinks by one
    // row (refresh) and the removal is persisted
    // write-through by the store.
    bool remove_custom_phrase(int index);

    // Apply the click at (u, v) at now_s: u is ignored (the
    // whole row is the button), v picks the row, now_s is
    // the log's clock for a direct send (and must be finite
    // for a draft insert too, so the signature stays
    // uniform). A phrase row inserts the phrase into the
    // draft (a space separating it from existing text) or
    // posts it to the log as a local echo, and emits
    // kPhraseInserted / kPhraseSent carrying the phrase; the
    // Close row hides the panel and emits kClosed. Refuses
    // a hidden or invalid panel, a non-finite u/v/now_s, a v
    // outside [0, 1], a click whose target has no
    // destination (no keyboard for a draft insert, no log
    // or bad identity for a direct send), a phrase the
    // keyboard refuses (past the draft cap), or a post the
    // log refuses (a backwards clock); a refused click
    // leaves the draft and the log alone. Returns true when
    // a row's action ran.
    bool handle_click(double u, double v, double now_s);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event and the click's now_s, ignores anything that is
    // not a click on this panel's id, and applies the click's
    // u/v. Returns true when a click ran.
    bool handle_ui_event(const UiEvent& event, double now_s);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    // One line for the mirror window: "Canned phrases: 8
    // phrases (to draft)" / "(direct send)", or "Canned
    // phrases: 8 phrases + 2 custom (to draft)" when custom
    // phrases are wired, or "canned phrases panel: invalid"
    // when the panel is invalid.
    std::string summary_line() const;

    const UiPanel& panel() const { return panel_; }
    VrKeyboard* keyboard() const { return keyboard_; }
    ChatLog* log() const { return log_; }
    CustomPhrasesStore* custom_store() const { return custom_store_; }
    const std::vector<CannedPhraseEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(CannedPhraseEventKind kind);
    static const char* row_kind_name(CannedPhraseRowKind kind);

private:
    // agent_id / display_name non-empty, <= 128 chars each —
    // the chat log's rule.
    static bool valid_identity(const std::string& agent_id,
                               const std::string& display_name);

    VrKeyboard* keyboard_ = nullptr;
    ChatLog* log_ = nullptr;
    CustomPhrasesStore* custom_store_ = nullptr;
    std::string agent_id_;
    std::string display_name_;
    UiPanel panel_{};
    PhraseTarget target_ = PhraseTarget::kDraft;
    bool valid_ = false;
    bool visible_ = true;
    mutable std::string last_error_;
    std::vector<CannedPhraseEvent> events_;
};

}  // namespace lpoculus
