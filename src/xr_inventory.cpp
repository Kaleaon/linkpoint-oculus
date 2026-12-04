// xr_inventory.cpp — M5 inventory in VR: tree + wear state machine.
// See xr_inventory.h. No OpenXR calls, no rendering, no grid
// traffic: the tree is fed by the core's inventory feed (which
// does not exist yet) and wear / attach / rez only record the
// request as events for the core to execute.
#include "linkpoint_oculus/xr_inventory.h"

#include <algorithm>

namespace lpoculus {

bool valid_inventory_item(const InventoryItem& item) {
    if (item.id.empty() || item.id.size() > 128) return false;
    if (item.name.empty() || item.name.size() > 128) return false;
    if (item.parent_id.size() > 128) return false;
    switch (item.type) {
        case InventoryItemType::kFolder:
        case InventoryItemType::kObject:
        case InventoryItemType::kClothing:
        case InventoryItemType::kBodyPart:
        case InventoryItemType::kTexture:
        case InventoryItemType::kScript:
        case InventoryItemType::kNotecard:
        case InventoryItemType::kLandmark:
        case InventoryItemType::kGesture:
        case InventoryItemType::kSound:
        case InventoryItemType::kAnimation:
        case InventoryItemType::kCallingCard:
        case InventoryItemType::kOther:
            return true;
        default:
            return false;
    }
}

bool valid_inventory_config(const InventoryConfig& cfg) {
    return cfg.max_items >= 1 && cfg.max_items <= 65536;
}

const char* InventoryBrowser::event_name(InventoryEventKind kind) {
    switch (kind) {
        case InventoryEventKind::kItemAdded: return "item_added";
        case InventoryEventKind::kItemRemoved: return "item_removed";
        case InventoryEventKind::kItemMoved: return "item_moved";
        case InventoryEventKind::kFolderOpened: return "folder_opened";
        case InventoryEventKind::kWorn: return "worn";
        case InventoryEventKind::kDetached: return "detached";
        case InventoryEventKind::kAttached: return "attached";
        case InventoryEventKind::kRezzed: return "rezzed";
        default: return "unknown";
    }
}

const char* InventoryBrowser::item_type_name(InventoryItemType type) {
    switch (type) {
        case InventoryItemType::kFolder: return "folder";
        case InventoryItemType::kObject: return "object";
        case InventoryItemType::kClothing: return "clothing";
        case InventoryItemType::kBodyPart: return "bodypart";
        case InventoryItemType::kTexture: return "texture";
        case InventoryItemType::kScript: return "script";
        case InventoryItemType::kNotecard: return "notecard";
        case InventoryItemType::kLandmark: return "landmark";
        case InventoryItemType::kGesture: return "gesture";
        case InventoryItemType::kSound: return "sound";
        case InventoryItemType::kAnimation: return "animation";
        case InventoryItemType::kCallingCard: return "callingcard";
        case InventoryItemType::kOther: return "other";
        default: return "unknown";
    }
}

bool InventoryBrowser::add_item(const InventoryItem& item) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    if (!valid_inventory_item(item)) {
        last_error_ = "invalid inventory item";
        return false;
    }
    if (items_.find(item.id) != items_.end()) {
        last_error_ = "duplicate inventory id";
        return false;
    }
    if (!item.parent_id.empty()) {
        const auto parent = items_.find(item.parent_id);
        if (parent == items_.end()) {
            last_error_ = "unknown parent folder";
            return false;
        }
        if (parent->second.type != InventoryItemType::kFolder) {
            last_error_ = "parent is not a folder";
            return false;
        }
    }
    if (items_.size() >= config_.max_items) {
        last_error_ = "inventory cap reached";
        return false;
    }
    items_.emplace(item.id, item);
    events_.push_back(
        InventoryEvent{InventoryEventKind::kItemAdded, item.id, "", 0});
    return true;
}

bool InventoryBrowser::remove_item(const std::string& id) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    if (items_.find(id) == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    std::vector<std::string> subtree;
    collect_subtree(id, &subtree);
    // Decide the navigation fallback before erasing: once the
    // items are gone the path lookup below can no longer tell
    // the current folder sat inside the removed subtree.
    const bool current_removed =
        std::find(subtree.begin(), subtree.end(), current_folder_) !=
        subtree.end();
    for (const std::string& removed : subtree) {
        // Unwear / detach silently — the removal event covers it.
        worn_.erase(std::remove(worn_.begin(), worn_.end(), removed),
                    worn_.end());
        for (auto it = attached_.begin(); it != attached_.end();) {
            if (it->second == removed) {
                it = attached_.erase(it);
            } else {
                ++it;
            }
        }
        items_.erase(removed);
    }
    if (current_removed) {
        current_folder_.clear();
    }
    events_.push_back(
        InventoryEvent{InventoryEventKind::kItemRemoved, id, "", 0});
    return true;
}

bool InventoryBrowser::move_item(const std::string& id,
                                 const std::string& new_parent_id) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    if (!new_parent_id.empty()) {
        const auto parent = items_.find(new_parent_id);
        if (parent == items_.end()) {
            last_error_ = "unknown parent folder";
            return false;
        }
        if (parent->second.type != InventoryItemType::kFolder) {
            last_error_ = "parent is not a folder";
            return false;
        }
    }
    if (is_self_or_descendant(id, new_parent_id)) {
        last_error_ = "cannot move an item into itself or a descendant";
        return false;
    }
    const std::string previous = found->second.parent_id;
    if (previous == new_parent_id) {
        return true;  // already there: no-op success, no event
    }
    found->second.parent_id = new_parent_id;
    events_.push_back(InventoryEvent{InventoryEventKind::kItemMoved, id,
                                     previous, 0});
    return true;
}

bool InventoryBrowser::children_of(
    const std::string& parent_id,
    std::vector<InventoryItem>* out) const {
    if (!out) {
        last_error_ = "NULL output";
        return false;
    }
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    if (!parent_id.empty()) {
        const auto parent = items_.find(parent_id);
        if (parent == items_.end()) {
            last_error_ = "unknown parent folder";
            return false;
        }
        if (parent->second.type != InventoryItemType::kFolder) {
            last_error_ = "parent is not a folder";
            return false;
        }
    }
    std::vector<InventoryItem> children;
    for (const auto& pair : items_) {
        if (pair.second.parent_id == parent_id) children.push_back(pair.second);
    }
    std::sort(children.begin(), children.end(),
              [](const InventoryItem& a, const InventoryItem& b) {
                  const bool a_folder =
                      a.type == InventoryItemType::kFolder;
                  const bool b_folder =
                      b.type == InventoryItemType::kFolder;
                  if (a_folder != b_folder) return a_folder;
                  if (a.name != b.name) return a.name < b.name;
                  return a.id < b.id;
              });
    *out = children;
    return true;
}

bool InventoryBrowser::path_to(const std::string& id,
                               std::vector<std::string>* out) const {
    if (!out) {
        last_error_ = "NULL output";
        return false;
    }
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    std::vector<std::string> names;
    std::string walk = id;
    while (!walk.empty()) {
        const auto at = items_.find(walk);
        if (at == items_.end()) break;  // cannot happen: parents validated
        names.push_back(at->second.name);
        walk = at->second.parent_id;
    }
    std::reverse(names.begin(), names.end());
    *out = names;
    return true;
}

bool InventoryBrowser::open_folder(const std::string& id) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    if (found->second.type != InventoryItemType::kFolder) {
        last_error_ = "not a folder";
        return false;
    }
    current_folder_ = id;
    events_.push_back(
        InventoryEvent{InventoryEventKind::kFolderOpened, id, "", 0});
    return true;
}

bool InventoryBrowser::go_up() {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    if (current_folder_.empty()) return true;  // already at the root
    const auto found = items_.find(current_folder_);
    if (found == items_.end()) {  // cannot happen: removal resets it
        current_folder_.clear();
        return true;
    }
    current_folder_ = found->second.parent_id;
    events_.push_back(InventoryEvent{InventoryEventKind::kFolderOpened,
                                     current_folder_, "", 0});
    return true;
}

bool InventoryBrowser::go_root() {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    if (current_folder_.empty()) return true;  // already at the root
    current_folder_.clear();
    events_.push_back(
        InventoryEvent{InventoryEventKind::kFolderOpened, "", "", 0});
    return true;
}

std::vector<InventoryItem> InventoryBrowser::visible_items() const {
    std::vector<InventoryItem> out;
    // current_folder_ is always a real folder or root, so this
    // cannot fail; ignore the return and hand back the list.
    (void)children_of(current_folder_, &out);
    return out;
}

bool InventoryBrowser::wear(const std::string& id) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    if (found->second.type != InventoryItemType::kClothing &&
        found->second.type != InventoryItemType::kBodyPart) {
        last_error_ = "item is not wearable";
        return false;
    }
    if (is_worn(id)) {
        last_error_ = "item is already worn";
        return false;
    }
    worn_.push_back(id);
    events_.push_back(
        InventoryEvent{InventoryEventKind::kWorn, id, "", 0});
    return true;
}

bool InventoryBrowser::detach(const std::string& id) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    if (items_.find(id) == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    const bool was_worn = is_worn(id);
    const bool was_attached = is_attached(id);
    if (!was_worn && !was_attached) {
        last_error_ = "item is neither worn nor attached";
        return false;
    }
    if (was_worn) {
        worn_.erase(std::remove(worn_.begin(), worn_.end(), id),
                    worn_.end());
    }
    if (was_attached) {
        for (auto it = attached_.begin(); it != attached_.end();) {
            if (it->second == id) {
                it = attached_.erase(it);
            } else {
                ++it;
            }
        }
    }
    events_.push_back(
        InventoryEvent{InventoryEventKind::kDetached, id, "", 0});
    return true;
}

bool InventoryBrowser::attach(const std::string& id, int point) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    if (found->second.type != InventoryItemType::kObject) {
        last_error_ = "only objects attach";
        return false;
    }
    if (point < kMinAttachPoint || point > kMaxAttachPoint) {
        last_error_ = "attach point out of range";
        return false;
    }
    const int current = attach_point_of(id);
    if (current == point) {
        last_error_ = "item is already attached there";
        return false;
    }
    const auto occupant = attached_.find(point);
    if (occupant != attached_.end()) {
        // SL behaviour: attaching to an occupied point detaches
        // the occupant first.
        const std::string occupant_id = occupant->second;
        attached_.erase(occupant);
        events_.push_back(InventoryEvent{InventoryEventKind::kDetached,
                                         occupant_id, "", 0});
    }
    if (current != 0) {
        // Moving an attached object to a new point.
        attached_.erase(current);
        events_.push_back(
            InventoryEvent{InventoryEventKind::kDetached, id, "", 0});
    }
    attached_.emplace(point, id);
    events_.push_back(
        InventoryEvent{InventoryEventKind::kAttached, id, "", point});
    return true;
}

bool InventoryBrowser::rez(const std::string& id) {
    events_.clear();
    if (!valid_inventory_config(config_)) {
        last_error_ = "invalid inventory config";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    if (found->second.type != InventoryItemType::kObject) {
        last_error_ = "only objects rez";
        return false;
    }
    events_.push_back(
        InventoryEvent{InventoryEventKind::kRezzed, id, "", 0});
    return true;
}

bool InventoryBrowser::has_item(const std::string& id) const {
    return items_.find(id) != items_.end();
}

bool InventoryBrowser::item(const std::string& id,
                            InventoryItem* out) const {
    if (!out) {
        last_error_ = "NULL output";
        return false;
    }
    const auto found = items_.find(id);
    if (found == items_.end()) {
        last_error_ = "unknown inventory id";
        return false;
    }
    *out = found->second;
    return true;
}

bool InventoryBrowser::is_worn(const std::string& id) const {
    return std::find(worn_.begin(), worn_.end(), id) != worn_.end();
}

bool InventoryBrowser::is_attached(const std::string& id) const {
    return attach_point_of(id) != 0;
}

int InventoryBrowser::attach_point_of(const std::string& id) const {
    for (const auto& pair : attached_) {
        if (pair.second == id) return pair.first;
    }
    return 0;
}

std::vector<std::string> InventoryBrowser::attached_items() const {
    std::vector<std::string> out;
    for (const auto& pair : attached_) out.push_back(pair.second);
    return out;
}

void InventoryBrowser::collect_subtree(
    const std::string& id, std::vector<std::string>* out) const {
    out->push_back(id);
    for (const auto& pair : items_) {
        if (pair.second.parent_id == id) collect_subtree(pair.first, out);
    }
}

bool InventoryBrowser::is_self_or_descendant(
    const std::string& id, const std::string& maybe_descendant) const {
    if (maybe_descendant.empty()) return false;
    if (maybe_descendant == id) return true;
    std::string walk = maybe_descendant;
    while (!walk.empty()) {
        const auto at = items_.find(walk);
        if (at == items_.end()) return false;
        walk = at->second.parent_id;
        if (walk == id) return true;
    }
    return false;
}

}  // namespace lpoculus
