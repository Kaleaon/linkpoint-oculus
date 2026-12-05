// xr_custom_phrases.h — the wearer's own canned phrases in
// linkpoint-oculus (M16.3, Dec 5, 2026).
//
// The M10.3 phrase table is fixed: eight quick replies, in
// display order, baked into the panel. A wearer who wants
// their own quick replies — "On my way", "Follow me, please",
// the group's in-joke — had nowhere to put them, and the
// M10.3 doc named this follow-up explicitly. This module is
// the store that holds them, on the M6.2
// ComfortSettingsStore pattern (the same one the M11.2
// name-tag store and the M16.1 mic store use):
//
//   * File: custom_phrases.txt, one "phrase=<text>" line per
//     custom phrase, in the order they were added, in the
//     per-user app-data dir:
//       Windows: %LOCALAPPDATA%\Linkpoint\custom_phrases.txt
//       Linux console build: ~/.local/share/linkpoint/custom_phrases.txt
//     (same parent as the comfort settings file). No secrets
//     ever live in it — a handful of quick replies.
//   * Default: a missing file starts on an empty list (not
//     an error). Malformed lines and unknown keys are
//     ignored; a bad value leaves the list alone and never
//     touches the other phrases. Every value is applied
//     through the add / rename gates, so the file can never
//     smuggle in a value the setters would refuse — an empty
//     phrase, one past the 128-byte cap, a duplicate, or a
//     ninth phrase when the list is full. A later duplicate
//     line for a phrase already loaded is ignored; the first
//     copy wins. Lines are read with a trailing carriage
//     return stripped, so a CRLF-edited file loads cleanly.
//   * Write-through: every successful add / rename / remove
//     saves immediately, so a crash right after adding a
//     phrase still leaves it on disk. A refused call returns
//     false, leaves the list untouched, and does not rewrite
//     the file.
//
// The rules a phrase must pass (the store is the gate, the
// file is data):
//   * Non-empty, at most 128 bytes (the chat log's identity
//     rule uses the same 128 — a quick reply is short, and
//     128 sits well under the keyboard's 1024-byte draft cap,
//     so a stored phrase can always be inserted).
//   * A single line: no '\n' or '\r' anywhere — one phrase
//     is one line in the file, so a newline in a phrase
//     would corrupt the list on the next load.
//   * Distinct: no phrase already in the list. (The panel
//     additionally refuses a phrase already in the fixed
//     eight — the store does not know the fixed table, and
//     the panel is the one place the two lists meet.)
//   * At most 8 custom phrases (kMaxCustomPhrases): the
//     fixed table holds eight, so eight custom phrases keep
//     the merged panel at 17 rows — the cap is the landing
//     decision, and it can be raised without changing the
//     file format.
//
// The store owns the list; the M10.3 panel (bound to the
// store since M16.3) and the app's add / rename / remove
// calls edit through it. Nothing here calls OpenXR, nothing
// renders, and nothing talks to the grid — persistence is
// the only job. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// it against a real user.
#pragma once

#include <string>
#include <vector>

namespace lpoculus {

// At most this many custom phrases; a phrase is at most
// this many bytes.
inline constexpr int kMaxCustomPhrases = 8;
inline constexpr std::size_t kMaxCustomPhraseBytes = 128;

// Owns the wearer's custom canned phrases and persists them
// to a plain-text file. `file_path` is where the phrases are
// persisted; "" means in-memory only (no file is read or
// written). A missing file starts on an empty list.
class CustomPhrasesStore {
public:
    explicit CustomPhrasesStore(std::string file_path = "");
    ~CustomPhrasesStore() = default;
    CustomPhrasesStore(const CustomPhrasesStore&) = delete;
    CustomPhrasesStore& operator=(const CustomPhrasesStore&) = delete;

    // The owned phrases, in order (read-only here; mutate
    // through the setters below so the change is persisted).
    const std::vector<std::string>& phrases() const { return phrases_; }
    int count() const { return static_cast<int>(phrases_.size()); }
    const std::string& file_path() const { return file_path_; }
    const std::string& last_error() const { return last_error_; }

    // The phrase at `index` (0..count()-1), or "" for an
    // index outside the list. Never fails.
    std::string phrase_at(int index) const;

    // Add a phrase at the end of the list. Refuses an empty
    // phrase, one past the byte cap, one containing a newline
    // or carriage return, a phrase already in the list, or an
    // add past the count cap — the list untouched, the file
    // not rewritten, last_error set. On success the file is
    // rewritten immediately (write-through).
    bool add_phrase(const std::string& text);
    // Rename the phrase at `index`. Refuses a bad index or a
    // new text the add would refuse (empty, too long, a
    // newline, a duplicate of another phrase in the list) —
    // the list untouched, last_error set. Renaming to the
    // text already held is a no-op success with no rewrite.
    // On a real change the file is rewritten immediately.
    bool rename_phrase(int index, const std::string& text);
    // Remove the phrase at `index`. Refuses a bad index —
    // the list untouched, last_error set. On success the file
    // is rewritten immediately.
    bool remove_phrase(int index);

    // Write the current phrases to the file now. Returns false
    // when there is no file path or the write failed; the
    // in-memory list is authoritative either way.
    bool save();

    // Default persistence path (see the header comment).
    static std::string default_custom_phrases_path();

private:
    void load();

    std::string file_path_;
    std::vector<std::string> phrases_;
    mutable std::string last_error_;
};

}  // namespace lpoculus
