// xr_search.h — M5 search / directory + landmarks.
//
// The M5.5 chunk, and the logic half of it: the shell-side search
// state the core will feed, and the wearer's landmark store.
//   * directory — the core hands the shell directory entries
//     (people, places, events) as a flat list; SearchDirectory
//     turns a query into a ranked result list the VR panel shows:
//     name matches rank above description-only matches, then
//     name ascending (id breaks ties). An empty or
//     whitespace-only query is refused — the directory is far too
//     big to "list everything", and a blank panel is not a
//     search. Results are a snapshot: entries added or removed
//     after a search do not change results() until the next
//     search, so the panel never shifts under the wearer's hand.
//   * landmarks — the wearer's named places. A landmark is a
//     name + region + position; teleport_target() hands the
//     AvatarRig the feet position to teleport to. Names are
//     unique within a store (the panel lists by name), ids are
//     unique too; renaming to a name another landmark holds is
//     refused.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: no lp_* search surface exists in linkpoint-base
// yet — the directory is the shell-side state the core calls
// will feed when that surface lands (follow-up, not a blocker),
// and the shell invents no search protocol. A search result is
// never executed here: teleporting to a place result waits on
// the core's teleport surface, and teleporting to a landmark
// only *records* the target — the rig move and the grid-side
// agent update are the core's job once that surface exists. All
// of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves it against live grid data.
// Ids are grid UUID strings as handed over by the core; this
// module only requires them non-empty (<= 128 chars), unique
// within a directory / store, and never invents or validates
// their format. Matching is ASCII case-insensitive substring
// (A-Z folded to a-z); SL names are ASCII in practice and the
// fold is documented, not assumed to be locale-correct.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- One directory entry ----------------------------------------------
// id is the grid id (UUID string, non-empty, <= 128 chars, unique
// within a SearchDirectory). name is the display name (non-empty,
// <= 128 chars). description is free text (<= 512 chars, may be
// empty). region is the region name for places and events
// (<= 128 chars, may be empty — people have none). position is
// the teleport target for a place, in SL world coordinates
// (x, y in [0, 256], z in [-4096, 4096], all finite); it is only
// meaningful when has_position is true — a place the core has
// not resolved a position for yet carries has_position false
// and is listed, not teleported to.
enum class DirectoryEntryKind : int32_t {
    kPerson = 0,
    kPlace = 1,
    kEvent = 2,
};

struct DirectoryEntry {
    std::string id;
    std::string name;
    DirectoryEntryKind kind = DirectoryEntryKind::kPerson;
    std::string description;
    std::string region;
    bool has_position = false;
    double position[3] = {0.0, 0.0, 0.0};
};

// id non-empty (<= 128 chars), name non-empty (<= 128 chars),
// kind a known DirectoryEntryKind, description <= 512 chars,
// region <= 128 chars, position finite and in range when
// has_position is true.
bool valid_directory_entry(const DirectoryEntry& entry);

// --- Search tuning ----------------------------------------------------
struct SearchConfig {
    std::size_t max_entries = 10000;    // directory cap
    std::size_t max_results = 50;       // results per search
    std::size_t max_query_chars = 128;  // query length cap (chars)
};

// max_entries in [1, 65536], max_results in [1, 500],
// max_query_chars in [1, 512].
bool valid_search_config(const SearchConfig& cfg);

// --- Directory search -------------------------------------------------
// Owns the entry list and the last search's results. Every
// mutating call that is refused leaves the entries, the results,
// and last_error's predecessor state untouched except for
// last_error itself.
class SearchDirectory {
public:
    explicit SearchDirectory(const SearchConfig& config = SearchConfig())
        : config_(config) {}

    // Add one entry. Refuses an invalid entry, a duplicate id,
    // or a directory already at max_entries.
    bool add_entry(const DirectoryEntry& entry);

    // Remove one entry by id. Refuses an unknown id. The last
    // search's results are a snapshot and are NOT changed by a
    // removal — run the search again for a fresh list.
    bool remove_entry(const std::string& id);

    // Run a search over all kinds. Refuses an empty or
    // whitespace-only query, a query past max_query_chars, or a
    // bad config — leaving results() exactly as the previous
    // search left them. On success results() holds the ranked
    // matches, capped at max_results (name matches first, then
    // description-only matches; name ascending, id breaks ties
    // within each rank).
    bool search(const std::string& query);

    // The same search restricted to one kind.
    bool search_kind(const std::string& query, DirectoryEntryKind kind);

    // The last successful search's results, in rank order. Empty
    // before the first search, or when the last search matched
    // nothing.
    const std::vector<DirectoryEntry>& results() const { return results_; }

    bool has_entry(const std::string& id) const;
    bool entry(const std::string& id, DirectoryEntry* out) const;
    std::size_t count() const { return entries_.size(); }

    const SearchConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* entry_kind_name(DirectoryEntryKind kind);

private:
    // Shared search body; kind == nullptr searches all kinds.
    bool search_kind_impl(const std::string& query,
                          const DirectoryEntryKind* kind);
    // ASCII case-insensitive substring: true when `needle`
    // (already lowercased, non-empty) occurs in `haystack`.
    static bool contains_folded(const std::string& haystack,
                                const std::string& needle);
    // Lowercase ASCII A-Z only; everything else passes through.
    static std::string fold_ascii(const std::string& text);

    SearchConfig config_;
    mutable std::string last_error_;
    std::vector<DirectoryEntry> entries_;
    std::vector<DirectoryEntry> results_;
};

// --- One landmark -----------------------------------------------------
// id is the grid landmark id (UUID string, non-empty, <= 128
// chars, unique within a LandmarkStore). name is the display
// name (non-empty, <= 128 chars, unique within a store — the
// panel lists by name). region is the region name (non-empty,
// <= 128 chars). position is the teleport target in SL world
// coordinates (x, y in [0, 256], z in [-4096, 4096], all
// finite) — the feet position the rig teleports to.
struct Landmark {
    std::string id;
    std::string name;
    std::string region;
    double position[3] = {0.0, 0.0, 0.0};
};

// id non-empty (<= 128), name non-empty (<= 128), region
// non-empty (<= 128), position finite and in range.
bool valid_landmark(const Landmark& landmark);

// --- Landmark tuning --------------------------------------------------
struct LandmarkConfig {
    std::size_t max_landmarks = 256;  // store cap
};

// max_landmarks in [1, 4096].
bool valid_landmark_config(const LandmarkConfig& cfg);

// --- Landmark store ---------------------------------------------------
// Owns the wearer's landmarks, listed by name ascending (id
// breaks ties) for the VR panel. A refused call leaves the
// store untouched and sets last_error.
class LandmarkStore {
public:
    explicit LandmarkStore(const LandmarkConfig& config = LandmarkConfig())
        : config_(config) {}

    // Add one landmark. Refuses an invalid landmark, a
    // duplicate id, a duplicate name, or a store already at
    // max_landmarks.
    bool add_landmark(const Landmark& landmark);

    // Remove one landmark by id. Refuses an unknown id.
    bool remove_landmark(const std::string& id);

    // Rename one landmark. Refuses an unknown id, an empty or
    // over-long new name, or a name another landmark already
    // holds. Renaming to the name it already has is a no-op
    // success.
    bool rename_landmark(const std::string& id, const std::string& new_name);

    // The landmark by id, or false when unknown (no error set —
    // a missing landmark is a normal lookup miss).
    bool landmark(const std::string& id, Landmark* out) const;
    // The landmark by name, or false when no landmark holds it.
    bool landmark_named(const std::string& name, Landmark* out) const;

    // All landmarks, name ascending (id breaks ties).
    std::vector<Landmark> landmarks() const;

    // The teleport target for a landmark: its position, the feet
    // position the AvatarRig teleports to. Refuses an unknown
    // id (returns false, sets last_error) and leaves `out`
    // alone.
    bool teleport_target(const std::string& id, double out[3]) const;

    bool has_landmark(const std::string& id) const;
    std::size_t count() const { return landmarks_.size(); }

    const LandmarkConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    LandmarkConfig config_;
    mutable std::string last_error_;
    std::vector<Landmark> landmarks_;
};

}  // namespace lpoculus
