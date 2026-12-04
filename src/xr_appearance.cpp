// xr_appearance.cpp — M5 avatar appearance / wearables.
//
// The M5.3 logic half: wearable slots, outfit snapshots, and the
// bake-dirty flag. No OpenXR calls, no rendering, no grid
// traffic. UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET and
// UNVERIFIED-AGAINST-REAL-DLL until a Windows + Rift run proves
// it against live grid data.
#include "linkpoint_oculus/xr_appearance.h"

#include <algorithm>

namespace lpoculus {

namespace {

// Slot order for iteration: the enum order.
constexpr WearableSlot kAllSlots[] = {
    WearableSlot::kShape,  WearableSlot::kSkin,
    WearableSlot::kHair,   WearableSlot::kEyes,
    WearableSlot::kShirt,  WearableSlot::kPants,
    WearableSlot::kShoes,  WearableSlot::kSkirt,
    WearableSlot::kJacket, WearableSlot::kGloves,
    WearableSlot::kSocks,  WearableSlot::kUnderpants,
    WearableSlot::kUndershirt, WearableSlot::kAlpha,
    WearableSlot::kTattoo,
};

bool valid_slot(WearableSlot slot) {
    switch (slot) {
        case WearableSlot::kShape:
        case WearableSlot::kSkin:
        case WearableSlot::kHair:
        case WearableSlot::kEyes:
        case WearableSlot::kShirt:
        case WearableSlot::kPants:
        case WearableSlot::kShoes:
        case WearableSlot::kSkirt:
        case WearableSlot::kJacket:
        case WearableSlot::kGloves:
        case WearableSlot::kSocks:
        case WearableSlot::kUnderpants:
        case WearableSlot::kUndershirt:
        case WearableSlot::kAlpha:
        case WearableSlot::kTattoo:
            return true;
        default:
            return false;
    }
}

bool valid_outfit_name(const std::string& name) {
    return !name.empty() && name.size() <= 128;
}

}  // namespace

bool is_body_part(WearableSlot slot) {
    return slot == WearableSlot::kShape || slot == WearableSlot::kSkin ||
           slot == WearableSlot::kHair || slot == WearableSlot::kEyes;
}

const char* wearable_slot_name(WearableSlot slot) {
    switch (slot) {
        case WearableSlot::kShape: return "shape";
        case WearableSlot::kSkin: return "skin";
        case WearableSlot::kHair: return "hair";
        case WearableSlot::kEyes: return "eyes";
        case WearableSlot::kShirt: return "shirt";
        case WearableSlot::kPants: return "pants";
        case WearableSlot::kShoes: return "shoes";
        case WearableSlot::kSkirt: return "skirt";
        case WearableSlot::kJacket: return "jacket";
        case WearableSlot::kGloves: return "gloves";
        case WearableSlot::kSocks: return "socks";
        case WearableSlot::kUnderpants: return "underpants";
        case WearableSlot::kUndershirt: return "undershirt";
        case WearableSlot::kAlpha: return "alpha";
        case WearableSlot::kTattoo: return "tattoo";
        default: return "unknown";
    }
}

bool valid_wearable(const Wearable& wearable) {
    if (wearable.id.empty() || wearable.id.size() > 128) return false;
    if (wearable.name.empty() || wearable.name.size() > 128) return false;
    return valid_slot(wearable.slot);
}

bool valid_appearance_config(const AppearanceConfig& cfg) {
    return cfg.max_outfits >= 1 && cfg.max_outfits <= 256;
}

const char* AvatarAppearance::event_name(AppearanceEventKind kind) {
    switch (kind) {
        case AppearanceEventKind::kWorn: return "worn";
        case AppearanceEventKind::kRemoved: return "removed";
        case AppearanceEventKind::kOutfitSaved: return "outfit_saved";
        case AppearanceEventKind::kOutfitApplied: return "outfit_applied";
        case AppearanceEventKind::kOutfitRemoved: return "outfit_removed";
        default: return "unknown";
    }
}

const Wearable* AvatarAppearance::find_worn(const std::string& id) const {
    for (const auto& pair : worn_) {
        if (pair.second.id == id) return &pair.second;
    }
    return nullptr;
}

bool AvatarAppearance::wear(const Wearable& wearable) {
    events_.clear();
    if (!valid_wearable(wearable)) {
        last_error_ = "invalid wearable";
        return false;
    }
    // One item, one slot: the same id in another slot is a
    // refusal, and so is wearing the id already in this slot.
    const Wearable* already = find_worn(wearable.id);
    if (already != nullptr) {
        last_error_ = "wearable already worn";
        return false;
    }
    auto it = worn_.find(wearable.slot);
    if (it != worn_.end()) {
        AppearanceEvent removed;
        removed.kind = AppearanceEventKind::kRemoved;
        removed.slot = wearable.slot;
        removed.item_id = it->second.id;
        events_.push_back(removed);
    }
    worn_[wearable.slot] = wearable;
    AppearanceEvent worn_event;
    worn_event.kind = AppearanceEventKind::kWorn;
    worn_event.slot = wearable.slot;
    worn_event.item_id = wearable.id;
    events_.push_back(worn_event);
    needs_bake_ = true;
    return true;
}

bool AvatarAppearance::remove_slot(WearableSlot slot) {
    events_.clear();
    if (!valid_slot(slot)) {
        last_error_ = "unknown wearable slot";
        return false;
    }
    auto it = worn_.find(slot);
    if (it == worn_.end()) {
        last_error_ = "slot is empty";
        return false;
    }
    AppearanceEvent removed;
    removed.kind = AppearanceEventKind::kRemoved;
    removed.slot = slot;
    removed.item_id = it->second.id;
    events_.push_back(removed);
    worn_.erase(it);
    needs_bake_ = true;
    return true;
}

bool AvatarAppearance::remove_item(const std::string& id) {
    events_.clear();
    WearableSlot slot;
    if (!slot_of(id, &slot)) {
        last_error_ = "wearable not worn";
        return false;
    }
    return remove_slot(slot);
}

bool AvatarAppearance::worn(WearableSlot slot, Wearable* out) const {
    if (!valid_slot(slot)) {
        last_error_ = "unknown wearable slot";
        return false;
    }
    auto it = worn_.find(slot);
    if (it == worn_.end()) return false;
    if (out != nullptr) *out = it->second;
    return true;
}

bool AvatarAppearance::is_worn(const std::string& id) const {
    return find_worn(id) != nullptr;
}

bool AvatarAppearance::slot_of(const std::string& id,
                               WearableSlot* out) const {
    for (const auto& pair : worn_) {
        if (pair.second.id == id) {
            if (out != nullptr) *out = pair.first;
            return true;
        }
    }
    return false;
}

std::vector<Wearable> AvatarAppearance::worn_items() const {
    std::vector<Wearable> items;
    for (WearableSlot slot : kAllSlots) {
        auto it = worn_.find(slot);
        if (it != worn_.end()) items.push_back(it->second);
    }
    return items;
}

bool AvatarAppearance::save_outfit(const std::string& name) {
    events_.clear();
    if (!valid_appearance_config(config_)) {
        last_error_ = "invalid appearance config";
        return false;
    }
    if (!valid_outfit_name(name)) {
        last_error_ = "invalid outfit name";
        return false;
    }
    if (outfits_.find(name) != outfits_.end()) {
        last_error_ = "outfit name already saved";
        return false;
    }
    if (outfits_.size() >= config_.max_outfits) {
        last_error_ = "outfit store is full";
        return false;
    }
    Outfit outfit;
    outfit.name = name;
    outfit.items = worn_;
    outfits_[name] = outfit;
    AppearanceEvent saved;
    saved.kind = AppearanceEventKind::kOutfitSaved;
    saved.outfit_name = name;
    events_.push_back(saved);
    return true;
}

bool AvatarAppearance::apply_outfit(const std::string& name) {
    events_.clear();
    auto it = outfits_.find(name);
    if (it == outfits_.end()) {
        last_error_ = "unknown outfit";
        return false;
    }
    const std::map<WearableSlot, Wearable>& target = it->second.items;
    bool changed = false;
    for (WearableSlot slot : kAllSlots) {
        auto old_it = worn_.find(slot);
        auto new_it = target.find(slot);
        bool old_present = old_it != worn_.end();
        bool new_present = new_it != target.end();
        if (old_present && new_present && old_it->second.id == new_it->second.id) {
            continue;  // slot already matches
        }
        if (old_present) {
            AppearanceEvent removed;
            removed.kind = AppearanceEventKind::kRemoved;
            removed.slot = slot;
            removed.item_id = old_it->second.id;
            events_.push_back(removed);
            worn_.erase(old_it);
            changed = true;
        }
        if (new_present) {
            worn_[slot] = new_it->second;
            AppearanceEvent worn_event;
            worn_event.kind = AppearanceEventKind::kWorn;
            worn_event.slot = slot;
            worn_event.item_id = new_it->second.id;
            events_.push_back(worn_event);
            changed = true;
        }
    }
    if (changed) needs_bake_ = true;
    AppearanceEvent applied;
    applied.kind = AppearanceEventKind::kOutfitApplied;
    applied.outfit_name = name;
    events_.push_back(applied);
    return true;
}

bool AvatarAppearance::remove_outfit(const std::string& name) {
    events_.clear();
    auto it = outfits_.find(name);
    if (it == outfits_.end()) {
        last_error_ = "unknown outfit";
        return false;
    }
    outfits_.erase(it);
    AppearanceEvent removed;
    removed.kind = AppearanceEventKind::kOutfitRemoved;
    removed.outfit_name = name;
    events_.push_back(removed);
    return true;
}

std::vector<std::string> AvatarAppearance::outfit_names() const {
    std::vector<std::string> names;
    for (const auto& pair : outfits_) names.push_back(pair.first);
    std::sort(names.begin(), names.end());
    return names;
}

bool AvatarAppearance::outfit(const std::string& name, Outfit* out) const {
    auto it = outfits_.find(name);
    if (it == outfits_.end()) return false;
    if (out != nullptr) *out = it->second;
    return true;
}

bool AvatarAppearance::has_outfit(const std::string& name) const {
    return outfits_.find(name) != outfits_.end();
}

}  // namespace lpoculus
