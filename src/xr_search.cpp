// xr_search.cpp — M5 search / directory + landmarks.
//
// The M5.5 logic half: directory search ranking and the
// landmark store. No OpenXR calls, no rendering, no grid
// traffic. UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET and
// UNVERIFIED-AGAINST-REAL-DLL until a Windows + Rift run proves
// it against live grid data.
#include "linkpoint_oculus/xr_search.h"

#include <algorithm>
#include <cmath>

namespace lpoculus {

namespace {

// SL region coordinates: a region is 256 x 256 m. z is the
// height above the region origin; [-4096, 4096] covers every
// buildable height with room.
constexpr double kRegionMax = 256.0;
constexpr double kMinZ = -4096.0;
constexpr double kMaxZ = 4096.0;

bool valid_position(const double position[3]) {
    if (position == nullptr) return false;
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(position[i])) return false;
    }
    return position[0] >= 0.0 && position[0] <= kRegionMax &&
           position[1] >= 0.0 && position[1] <= kRegionMax &&
           position[2] >= kMinZ && position[2] <= kMaxZ;
}

bool all_whitespace(const std::string& text) {
    for (char c : text) {
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') return false;
    }
    return true;
}

}  // namespace

bool valid_directory_entry(const DirectoryEntry& entry) {
    if (entry.id.empty() || entry.id.size() > 128) return false;
    if (entry.name.empty() || entry.name.size() > 128) return false;
    switch (entry.kind) {
        case DirectoryEntryKind::kPerson:
        case DirectoryEntryKind::kPlace:
        case DirectoryEntryKind::kEvent:
            break;
        default:
            return false;
    }
    if (entry.description.size() > 512) return false;
    if (entry.region.size() > 128) return false;
    if (entry.has_position && !valid_position(entry.position)) return false;
    return true;
}

bool valid_search_config(const SearchConfig& cfg) {
    return cfg.max_entries >= 1 && cfg.max_entries <= 65536 &&
           cfg.max_results >= 1 && cfg.max_results <= 500 &&
           cfg.max_query_chars >= 1 && cfg.max_query_chars <= 512;
}

const char* SearchDirectory::entry_kind_name(DirectoryEntryKind kind) {
    switch (kind) {
        case DirectoryEntryKind::kPerson:
            return "person";
        case DirectoryEntryKind::kPlace:
            return "place";
        case DirectoryEntryKind::kEvent:
            return "event";
        default:
            return "unknown";
    }
}

std::string SearchDirectory::fold_ascii(const std::string& text) {
    std::string folded = text;
    for (char& c : folded) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return folded;
}

bool SearchDirectory::contains_folded(const std::string& haystack,
                                      const std::string& needle) {
    // needle arrives already folded and non-empty; fold the
    // haystack once per call.
    return fold_ascii(haystack).find(needle) != std::string::npos;
}

bool SearchDirectory::add_entry(const DirectoryEntry& entry) {
    if (!valid_search_config(config_)) {
        last_error_ = "bad search config";
        return false;
    }
    if (!valid_directory_entry(entry)) {
        last_error_ = "invalid directory entry";
        return false;
    }
    if (has_entry(entry.id)) {
        last_error_ = "duplicate entry id";
        return false;
    }
    if (entries_.size() >= config_.max_entries) {
        last_error_ = "directory full";
        return false;
    }
    entries_.push_back(entry);
    return true;
}

bool SearchDirectory::remove_entry(const std::string& id) {
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->id == id) {
            entries_.erase(it);
            return true;
        }
    }
    last_error_ = "unknown entry id";
    return false;
}

bool SearchDirectory::search(const std::string& query) {
    return search_kind_impl(query, nullptr);
}

bool SearchDirectory::search_kind(const std::string& query,
                                  DirectoryEntryKind kind) {
    return search_kind_impl(query, &kind);
}

bool SearchDirectory::search_kind_impl(const std::string& query,
                                       const DirectoryEntryKind* kind) {
    if (!valid_search_config(config_)) {
        last_error_ = "bad search config";
        return false;
    }
    if (query.empty() || query.size() > config_.max_query_chars) {
        last_error_ = "invalid query length";
        return false;
    }
    if (all_whitespace(query)) {
        last_error_ = "empty query";
        return false;
    }
    // Rank 0: the folded query occurs in the name. Rank 1: it
    // occurs only in the description. Within a rank, name
    // ascending (id breaks ties). The query is folded once;
    // contains_folded folds each haystack as it checks it.
    const std::string needle = fold_ascii(query);
    std::vector<std::pair<int, DirectoryEntry>> ranked;
    for (const DirectoryEntry& entry : entries_) {
        if (kind != nullptr && entry.kind != *kind) continue;
        const bool in_name = contains_folded(entry.name, needle);
        const bool in_description =
            !entry.description.empty() &&
            contains_folded(entry.description, needle);
        if (!in_name && !in_description) continue;
        ranked.push_back({in_name ? 0 : 1, entry});
    }
    std::sort(ranked.begin(), ranked.end(),
              [](const std::pair<int, DirectoryEntry>& a,
                 const std::pair<int, DirectoryEntry>& b) {
                  if (a.first != b.first) return a.first < b.first;
                  if (a.second.name != b.second.name) {
                      return a.second.name < b.second.name;
                  }
                  return a.second.id < b.second.id;
              });
    results_.clear();
    for (const auto& pair : ranked) {
        if (results_.size() >= config_.max_results) break;
        results_.push_back(pair.second);
    }
    return true;
}

bool SearchDirectory::has_entry(const std::string& id) const {
    for (const DirectoryEntry& entry : entries_) {
        if (entry.id == id) return true;
    }
    return false;
}

bool SearchDirectory::entry(const std::string& id,
                            DirectoryEntry* out) const {
    if (out == nullptr) return false;
    for (const DirectoryEntry& entry : entries_) {
        if (entry.id == id) {
            *out = entry;
            return true;
        }
    }
    return false;
}

bool valid_landmark(const Landmark& landmark) {
    if (landmark.id.empty() || landmark.id.size() > 128) return false;
    if (landmark.name.empty() || landmark.name.size() > 128) return false;
    if (landmark.region.empty() || landmark.region.size() > 128) return false;
    return valid_position(landmark.position);
}

bool valid_landmark_config(const LandmarkConfig& cfg) {
    return cfg.max_landmarks >= 1 && cfg.max_landmarks <= 4096;
}

bool LandmarkStore::add_landmark(const Landmark& landmark) {
    if (!valid_landmark_config(config_)) {
        last_error_ = "bad landmark config";
        return false;
    }
    if (!valid_landmark(landmark)) {
        last_error_ = "invalid landmark";
        return false;
    }
    if (has_landmark(landmark.id)) {
        last_error_ = "duplicate landmark id";
        return false;
    }
    for (const Landmark& held : landmarks_) {
        if (held.name == landmark.name) {
            last_error_ = "duplicate landmark name";
            return false;
        }
    }
    if (landmarks_.size() >= config_.max_landmarks) {
        last_error_ = "landmark store full";
        return false;
    }
    landmarks_.push_back(landmark);
    return true;
}

bool LandmarkStore::remove_landmark(const std::string& id) {
    for (auto it = landmarks_.begin(); it != landmarks_.end(); ++it) {
        if (it->id == id) {
            landmarks_.erase(it);
            return true;
        }
    }
    last_error_ = "unknown landmark id";
    return false;
}

bool LandmarkStore::rename_landmark(const std::string& id,
                                    const std::string& new_name) {
    if (new_name.empty() || new_name.size() > 128) {
        last_error_ = "invalid landmark name";
        return false;
    }
    Landmark* target = nullptr;
    for (Landmark& held : landmarks_) {
        if (held.id == id) target = &held;
    }
    if (target == nullptr) {
        last_error_ = "unknown landmark id";
        return false;
    }
    if (target->name == new_name) return true;  // no-op success
    for (const Landmark& held : landmarks_) {
        if (held.name == new_name) {
            last_error_ = "duplicate landmark name";
            return false;
        }
    }
    target->name = new_name;
    return true;
}

bool LandmarkStore::landmark(const std::string& id, Landmark* out) const {
    if (out == nullptr) return false;
    for (const Landmark& held : landmarks_) {
        if (held.id == id) {
            *out = held;
            return true;
        }
    }
    return false;
}

bool LandmarkStore::landmark_named(const std::string& name,
                                   Landmark* out) const {
    if (out == nullptr) return false;
    for (const Landmark& held : landmarks_) {
        if (held.name == name) {
            *out = held;
            return true;
        }
    }
    return false;
}

std::vector<Landmark> LandmarkStore::landmarks() const {
    std::vector<Landmark> sorted = landmarks_;
    std::sort(sorted.begin(), sorted.end(),
              [](const Landmark& a, const Landmark& b) {
                  if (a.name != b.name) return a.name < b.name;
                  return a.id < b.id;
              });
    return sorted;
}

bool LandmarkStore::teleport_target(const std::string& id,
                                    double out[3]) const {
    if (out == nullptr) {
        last_error_ = "null output";
        return false;
    }
    Landmark found;
    if (!landmark(id, &found)) {
        last_error_ = "unknown landmark id";
        return false;
    }
    out[0] = found.position[0];
    out[1] = found.position[1];
    out[2] = found.position[2];
    return true;
}

bool LandmarkStore::has_landmark(const std::string& id) const {
    for (const Landmark& held : landmarks_) {
        if (held.id == id) return true;
    }
    return false;
}

}  // namespace lpoculus
