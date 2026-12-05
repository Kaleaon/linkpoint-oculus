// xr_custom_phrases.cpp — the wearer's own canned phrases
// (see xr_custom_phrases.h). Platform-independent; the file
// store is plain text, one "phrase=<text>" line per custom
// phrase, in the ComfortSettingsStore style.
#include "linkpoint_oculus/xr_custom_phrases.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace lpoculus {

namespace {

// The one gate every phrase passes, in the store and on
// load: non-empty, within the byte cap, a single line, and
// not already in the list. `skip_index` is the entry the
// rename is replacing, which never counts as its own
// duplicate (-1 for an add).
bool phrase_is_usable(const std::string& text,
                      const std::vector<std::string>& phrases,
                      int skip_index, std::string* error) {
    if (text.empty()) {
        if (error) *error = "phrase is empty";
        return false;
    }
    if (text.size() > kMaxCustomPhraseBytes) {
        if (error) *error = "phrase is too long";
        return false;
    }
    if (text.find('\n') != std::string::npos ||
        text.find('\r') != std::string::npos) {
        if (error) *error = "phrase must be a single line";
        return false;
    }
    for (int i = 0; i < static_cast<int>(phrases.size()); ++i) {
        if (i != skip_index && phrases[static_cast<std::size_t>(i)] == text) {
            if (error) *error = "phrase is already a custom phrase";
            return false;
        }
    }
    return true;
}

}  // namespace

CustomPhrasesStore::CustomPhrasesStore(std::string file_path)
    : file_path_(std::move(file_path)) {
    load();
}

std::string CustomPhrasesStore::phrase_at(int index) const {
    if (index < 0 || index >= count()) return "";
    return phrases_[static_cast<std::size_t>(index)];
}

bool CustomPhrasesStore::add_phrase(const std::string& text) {
    if (!phrase_is_usable(text, phrases_, -1, &last_error_)) return false;
    if (count() >= kMaxCustomPhrases) {
        last_error_ = "custom phrase list is full";
        return false;
    }
    phrases_.push_back(text);
    save();  // write-through: a crash right after adding a
             // phrase must still leave it on disk
    return true;
}

bool CustomPhrasesStore::rename_phrase(int index,
                                       const std::string& text) {
    if (index < 0 || index >= count()) {
        last_error_ = "invalid custom phrase index";
        return false;
    }
    // Renaming to the text already held changes nothing —
    // a no-op success with no rewrite.
    if (phrases_[static_cast<std::size_t>(index)] == text) return true;
    if (!phrase_is_usable(text, phrases_, index, &last_error_)) {
        return false;
    }
    phrases_[static_cast<std::size_t>(index)] = text;
    save();
    return true;
}

bool CustomPhrasesStore::remove_phrase(int index) {
    if (index < 0 || index >= count()) {
        last_error_ = "invalid custom phrase index";
        return false;
    }
    phrases_.erase(phrases_.begin() + index);
    save();
    return true;
}

bool CustomPhrasesStore::save() {
    if (file_path_.empty()) return false;  // in-memory only
    const std::filesystem::path path(file_path_);
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;  // a failed write keeps the in-memory state
    for (const std::string& phrase : phrases_) {
        out << "phrase=" << phrase << "\n";
    }
    return static_cast<bool>(out);
}

std::string CustomPhrasesStore::default_custom_phrases_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "custom_phrases.txt")
            .string();
    }
    return "custom_phrases.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "custom_phrases.txt")
            .string();
    }
    return "custom_phrases.txt";
#endif
}

void CustomPhrasesStore::load() {
    if (file_path_.empty()) return;
    std::ifstream in(file_path_);
    if (!in) return;  // missing file starts on an empty list — not an error
    std::string line;
    while (std::getline(in, line)) {
        // A CRLF-edited file leaves a '\r' at the end of
        // every line; strip it before splitting, or it
        // becomes part of the phrase.
        if (!line.empty() && line.back() == '\r') line.pop_back();
        // Only "phrase=<text>" lines count. The split is on
        // the first '=', so a phrase containing '=' loads
        // whole ("phrase=a=b" is the phrase "a=b").
        if (line.rfind("phrase=", 0) != 0) continue;  // malformed / unknown
        const std::string value = line.substr(7);
        // Every value passes the same gate the setters use,
        // without the save (load must not rewrite the file
        // it is still reading). A refused line leaves the
        // list as it was — the default on first load, or the
        // earlier valid lines when a phrase repeats.
        if (count() >= kMaxCustomPhrases) continue;
        std::string error;
        if (!phrase_is_usable(value, phrases_, -1, &error)) continue;
        phrases_.push_back(value);
    }
}

}  // namespace lpoculus
