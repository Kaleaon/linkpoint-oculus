// xr_inventory.h — M5 inventory in VR (browse / wear / rez).
//
// The M5.2 logic half: the shell-side inventory tree and the wear
// state machine the VR panel drives. The core hands the shell the
// wearer's inventory as a flat list of items (id, name, type,
// parent) — this module turns that list into the tree the panel
// browses and the wear / attach / rez requests the core executes:
//   * tree — add / remove / move items, children_of() (folders
//     first, then name order — the panel list), path_to() (the
//     breadcrumb), remove of a folder drops its whole subtree;
//   * navigation — open_folder / go_up / go_root over the tree,
//     visible_items() is the current folder's panel list;
//   * wear — clothing and body parts go on with wear(), objects
//     attach to a numbered point with attach() (attaching to an
//     occupied point detaches the occupant first, SL behaviour),
//     detach() takes either off, rez() requests an in-world copy
//     of an object.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: no lp_* inventory surface exists in linkpoint-base
// yet — the tree is the shell-side state the core calls will feed
// when that surface lands (follow-up, not a blocker), and the
// shell invents no inventory protocol. Wear / attach / rez only
// *record* the request as events; the grid-side effect is the
// core's job once the surface exists. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a Windows
// + Rift run proves it against live grid data.
// Ids are grid UUID strings as handed over by the core; this
// module only requires them non-empty (<= 128 chars), unique
// within a browser, and never invents or validates their format.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lpoculus {

// --- One inventory item -----------------------------------------------
// id is the grid inventory id (UUID string, non-empty, <= 128
// chars, unique within an InventoryBrowser). name is the display
// name (non-empty, <= 128 chars). parent_id is the containing
// folder's id; empty means a root-level item. type is the SL
// inventory type; only kFolder items may contain children, only
// kClothing / kBodyPart may be worn, only kObject may be
// attached or rezzed.
enum class InventoryItemType : int32_t {
    kFolder = 0,
    kObject = 1,
    kClothing = 2,
    kBodyPart = 3,
    kTexture = 4,
    kScript = 5,
    kNotecard = 6,
    kLandmark = 7,
    kGesture = 8,
    kSound = 9,
    kAnimation = 10,
    kCallingCard = 11,
    kOther = 12,
};

struct InventoryItem {
    std::string id;
    std::string name;
    InventoryItemType type = InventoryItemType::kOther;
    std::string parent_id;  // empty = root level
};

// id non-empty (<= 128 chars), name non-empty (<= 128 chars),
// type a known InventoryItemType, parent_id <= 128 chars.
// The parent need not exist yet — add_item checks that.
bool valid_inventory_item(const InventoryItem& item);

// --- Inventory tuning -------------------------------------------------
struct InventoryConfig {
    std::size_t max_items = 4096;  // shell-side cache cap
};

// max_items in [1, 65536].
bool valid_inventory_config(const InventoryConfig& cfg);

// Attachment points: SL's classic numbered points, 1 (chest)
// through 40. attach() refuses anything outside that range.
inline constexpr int kMinAttachPoint = 1;
inline constexpr int kMaxAttachPoint = 40;

// --- Browser events ---------------------------------------------------
// One call's events, in order. kItemMoved carries the previous
// parent id in previous_parent_id; kAttached carries the point
// in attach_point; both are empty / 0 for every other kind.
enum class InventoryEventKind : int32_t {
    kItemAdded = 0,
    kItemRemoved = 1,
    kItemMoved = 2,
    kFolderOpened = 3,
    kWorn = 4,
    kDetached = 5,
    kAttached = 6,
    kRezzed = 7,
};

struct InventoryEvent {
    InventoryEventKind kind = InventoryEventKind::kItemAdded;
    std::string item_id;
    std::string previous_parent_id;  // kItemMoved only
    int attach_point = 0;            // kAttached only
};

// --- Inventory browser ------------------------------------------------
// Owns the tree (a flat id -> item map; the tree is derived from
// parent_id), the current folder, and the worn / attached sets.
// Every mutating call clears events() first and then pushes that
// call's events, so events() always reads as "what this call
// did". A refused call leaves the tree, the navigation, and the
// worn / attached sets untouched and sets last_error.
class InventoryBrowser {
public:
    explicit InventoryBrowser(const InventoryConfig& config = InventoryConfig())
        : config_(config) {}

    // Add one item to the tree. Refuses an invalid item, a
    // duplicate id, a parent that does not exist or is not a
    // folder, or a tree already at max_items. Emits kItemAdded.
    bool add_item(const InventoryItem& item);

    // Remove one item. A folder drops its whole subtree; anything
    // worn or attached inside the removed set is unworn /
    // detached silently (the removal event covers it). When the
    // current folder is removed, navigation falls back to the
    // root. Refuses an unknown id. Emits kItemRemoved for the
    // named id only.
    bool remove_item(const std::string& id);

    // Move one item under another folder (empty new_parent_id =
    // root level). Refuses an unknown id, an unknown or
    // non-folder new parent, moving an item into itself, or
    // moving a folder into one of its own descendants. Moving a
    // folder moves its whole subtree with it. Emits kItemMoved
    // with the previous parent id. Moving to the parent it
    // already has is a no-op success with no event.
    bool move_item(const std::string& id, const std::string& new_parent_id);

    // The children of a folder (empty parent_id = root level),
    // folders first, then by name ascending (id breaks ties).
    // Refuses an unknown parent or a parent that is not a
    // folder; on refusal returns false and leaves `out` alone.
    bool children_of(const std::string& parent_id,
                     std::vector<InventoryItem>* out) const;

    // The breadcrumb: names from the root down to the item,
    // inclusive. Refuses an unknown id; on refusal returns false
    // and leaves `out` alone.
    bool path_to(const std::string& id, std::vector<std::string>* out) const;

    // --- Navigation ---------------------------------------------------
    // Open a folder (the panel shows its children). Refuses an
    // unknown id or a non-folder. Emits kFolderOpened.
    bool open_folder(const std::string& id);
    // Up one level; at the root this is a no-op success with no
    // event. Otherwise emits kFolderOpened for the parent (empty
    // item_id when the parent is the root).
    bool go_up();
    // Back to the root; at the root this is a no-op success with
    // no event. Otherwise emits kFolderOpened with an empty
    // item_id.
    bool go_root();
    const std::string& current_folder() const { return current_folder_; }
    // The current folder's children — the VR panel list. Never
    // fails: the current folder is always a real folder or root.
    std::vector<InventoryItem> visible_items() const;

    // --- Wear / attach / rez ------------------------------------------
    // Wear clothing or a body part. Refuses an unknown id, a
    // non-wearable type, or an item already worn. Emits kWorn.
    bool wear(const std::string& id);
    // Take off a worn wearable or an attached object. Refuses an
    // unknown id or an item that is neither worn nor attached.
    // Emits kDetached.
    bool detach(const std::string& id);
    // Attach an object to a numbered point (1..40). Refuses an
    // unknown id, a non-object type, or a point outside
    // [kMinAttachPoint, kMaxAttachPoint]. Attaching to an
    // occupied point detaches the occupant first (kDetached for
    // the occupant, then kAttached). Attaching an already
    // attached object to a different point moves it (kDetached
    // for the old point, then kAttached); the same point is a
    // refusal. Emits kAttached (plus the kDetached above).
    bool attach(const std::string& id, int point);
    // Request an in-world copy of an object. Refuses an unknown
    // id or a non-object type. Records nothing beyond the event:
    // the inventory item stays, the core executes the rez once
    // the lp_* surface exists. Emits kRezzed.
    bool rez(const std::string& id);

    // --- Reads ---------------------------------------------------------
    bool has_item(const std::string& id) const;
    bool item(const std::string& id, InventoryItem* out) const;
    std::size_t count() const { return items_.size(); }
    bool is_worn(const std::string& id) const;
    bool is_attached(const std::string& id) const;
    // The point an object is attached to, or 0 when not attached.
    int attach_point_of(const std::string& id) const;
    // Worn ids in wear order; attached ids ordered by point.
    std::vector<std::string> worn_items() const { return worn_; }
    std::vector<std::string> attached_items() const;

    const std::vector<InventoryEvent>& events() const { return events_; }
    const InventoryConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(InventoryEventKind kind);
    static const char* item_type_name(InventoryItemType type);

private:
    // All ids in the subtree rooted at `id`, `id` first.
    void collect_subtree(const std::string& id,
                         std::vector<std::string>* out) const;
    // True when `maybe_descendant` is `id` itself or sits under it.
    bool is_self_or_descendant(const std::string& id,
                               const std::string& maybe_descendant) const;

    InventoryConfig config_;
    mutable std::string last_error_;
    std::map<std::string, InventoryItem> items_;
    std::vector<InventoryEvent> events_;

    std::string current_folder_;  // empty = root
    std::vector<std::string> worn_;            // wear order
    std::map<int, std::string> attached_;      // point -> id
};

}  // namespace lpoculus
