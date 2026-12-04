// xr_appearance.h — M5 avatar appearance / wearables.
//
// The M5.3 logic half: the shell-side wearable slots and outfit
// state the VR panel drives. The core hands the shell the
// wearer's wearables (baked appearance, clothing, body parts) —
// this module turns them into the outfit the avatar shows:
//   * slots — SL's classic wearable slots: four body parts
//     (shape, skin, hair, eyes) and eleven clothing slots
//     (shirt, pants, shoes, skirt, jacket, gloves, socks,
//     underpants, undershirt, alpha, tattoo). One wearable per
//     slot; wearing into an occupied slot replaces the
//     occupant, SL behaviour. Attachments are NOT here —
//     attach points live in the inventory browser (M5.2);
//     appearance is what the avatar wears, not what it holds.
//   * outfits — named snapshots of the worn set. Save the
//     current outfit, apply a saved one (the worn set becomes
//     exactly the snapshot), remove one. Applying an outfit
//     that already matches the worn set is a no-op success.
//   * bake — any wear / remove / apply that changes the worn
//     set marks the appearance dirty (needs_bake()); the baked
//     texture upload is the core's job once the lp_*
//     appearance surface exists, and mark_baked() clears the
//     flag when the core reports the bake done.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: no lp_* appearance surface exists in
// linkpoint-base yet — the worn set is the shell-side state
// the core calls will feed when that surface lands
// (follow-up, not a blocker), and the shell invents no
// appearance protocol. Wear / remove / apply only *record*
// the request as events; the grid-side effect is the core's
// job once the surface exists. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against live grid data.
// Ids are grid UUID strings as handed over by the core; this
// module only requires them non-empty (<= 128 chars), unique
// within the worn set, and never invents or validates their
// format. A wearable id worn in two slots at once is refused
// by wear() — one item, one slot — because the grid would
// never hand the shell the same wearable twice.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lpoculus {

// --- Wearable slots ---------------------------------------------------
// Body parts first (shape, skin, hair, eyes), then clothing in
// SL's classic order. The enum order IS the panel order and the
// order worn_items() and outfit events are reported in.
enum class WearableSlot : int32_t {
    kShape = 0,
    kSkin = 1,
    kHair = 2,
    kEyes = 3,
    kShirt = 4,
    kPants = 5,
    kShoes = 6,
    kSkirt = 7,
    kJacket = 8,
    kGloves = 9,
    kSocks = 10,
    kUnderpants = 11,
    kUndershirt = 12,
    kAlpha = 13,
    kTattoo = 14,
};

// True for the four body parts (shape / skin / hair / eyes).
bool is_body_part(WearableSlot slot);
// "shape", "skin", ..., "tattoo"; "unknown" for anything else.
const char* wearable_slot_name(WearableSlot slot);

// --- One wearable -----------------------------------------------------
// id is the grid inventory id (UUID string, non-empty, <= 128
// chars, unique within the worn set). name is the display name
// (non-empty, <= 128 chars). slot is the wearable slot it goes
// in.
struct Wearable {
    std::string id;
    std::string name;
    WearableSlot slot = WearableSlot::kShape;
};

// id non-empty (<= 128 chars), name non-empty (<= 128 chars),
// slot a known WearableSlot.
bool valid_wearable(const Wearable& wearable);

// --- Appearance tuning ------------------------------------------------
struct AppearanceConfig {
    std::size_t max_outfits = 64;  // saved-outfit cap
};

// max_outfits in [1, 256].
bool valid_appearance_config(const AppearanceConfig& cfg);

// --- One saved outfit -------------------------------------------------
// name is the outfit name (non-empty, <= 128 chars, unique
// within an AvatarAppearance). items maps each worn slot to
// the wearable in it — the snapshot save_outfit() took.
struct Outfit {
    std::string name;
    std::map<WearableSlot, Wearable> items;
};

// --- Appearance events ------------------------------------------------
// One call's events, in order. kWorn / kRemoved carry the slot
// and the item id; kOutfitSaved / kOutfitApplied /
// kOutfitRemoved carry the outfit name (slot and item_id are
// empty / meaningless for those kinds).
enum class AppearanceEventKind : int32_t {
    kWorn = 0,
    kRemoved = 1,
    kOutfitSaved = 2,
    kOutfitApplied = 3,
    kOutfitRemoved = 4,
};

struct AppearanceEvent {
    AppearanceEventKind kind = AppearanceEventKind::kWorn;
    WearableSlot slot = WearableSlot::kShape;
    std::string item_id;
    std::string outfit_name;
};

// --- Avatar appearance ------------------------------------------------
// Owns the worn set (one wearable per slot), the saved outfits,
// and the bake-dirty flag. Every mutating call clears events()
// first and then pushes that call's events, so events() always
// reads as "what this call did". A refused call leaves the worn
// set, the outfits, and the bake flag untouched and sets
// last_error.
class AvatarAppearance {
public:
    explicit AvatarAppearance(const AppearanceConfig& config = AppearanceConfig())
        : config_(config) {}

    // Wear a wearable. Refuses an invalid wearable, an id
    // already worn in another slot, or the same id already in
    // this slot. Wearing into an occupied slot replaces the
    // occupant (kRemoved for the occupant, then kWorn). Marks
    // the appearance dirty.
    bool wear(const Wearable& wearable);

    // Take off whatever is in a slot. Refuses an unknown slot
    // or an empty slot. Emits kRemoved. Marks the appearance
    // dirty.
    bool remove_slot(WearableSlot slot);
    // Take off a wearable by id. Refuses an unknown id. Emits
    // kRemoved. Marks the appearance dirty.
    bool remove_item(const std::string& id);

    // The wearable in a slot, or false when the slot is empty
    // (no error set — an empty slot is a normal lookup miss).
    // Refuses an unknown slot (returns false, sets last_error).
    bool worn(WearableSlot slot, Wearable* out) const;
    bool is_worn(const std::string& id) const;
    // The slot an id is worn in, or false when not worn.
    bool slot_of(const std::string& id, WearableSlot* out) const;
    // Worn wearables in slot order.
    std::vector<Wearable> worn_items() const;
    std::size_t count() const { return worn_.size(); }

    // --- Bake ---------------------------------------------------------
    // True when the worn set changed since the last bake.
    bool needs_bake() const { return needs_bake_; }
    // The core reports the baked appearance uploaded: clears
    // the dirty flag. No event.
    void mark_baked() { needs_bake_ = false; }

    // --- Outfits ------------------------------------------------------
    // Save the current worn set under a name. Refuses an empty
    // or over-long name, a name already saved, or a store
    // already at max_outfits. Emits kOutfitSaved.
    bool save_outfit(const std::string& name);
    // Make the worn set exactly the saved outfit's snapshot.
    // Refuses an unknown name. Emits kRemoved / kWorn per
    // changed slot, in slot order (a slot whose occupant
    // changes emits kRemoved for the old one, then kWorn for
    // the new one; a slot already matching emits nothing).
    // Applying the outfit the avatar already wears is a
    // no-op success with no kRemoved / kWorn events (only the
    // kOutfitApplied record). Marks the appearance
    // dirty when anything changed.
    bool apply_outfit(const std::string& name);
    // Forget a saved outfit. Refuses an unknown name. Emits
    // kOutfitRemoved.
    bool remove_outfit(const std::string& name);

    // Saved outfit names, name ascending.
    std::vector<std::string> outfit_names() const;
    // The saved outfit by name, or false when unknown (no
    // error set — a missing outfit is a normal lookup miss).
    bool outfit(const std::string& name, Outfit* out) const;
    bool has_outfit(const std::string& name) const;
    std::size_t outfit_count() const { return outfits_.size(); }

    const std::vector<AppearanceEvent>& events() const { return events_; }
    const AppearanceConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(AppearanceEventKind kind);

private:
    // The slot holding `id`, or nullptr when not worn.
    const Wearable* find_worn(const std::string& id) const;

    AppearanceConfig config_;
    mutable std::string last_error_;
    std::vector<AppearanceEvent> events_;

    std::map<WearableSlot, Wearable> worn_;  // slot -> wearable
    std::map<std::string, Outfit> outfits_;  // name -> outfit
    bool needs_bake_ = false;
};

}  // namespace lpoculus
