// xr_nametag_panel.h — M10 name-tag options panel.
//
// The M10.7 panel half: the M10.7 name-tag options
// (xr_nametag.h) wired to the M3 laser-pointer UI (xr_ui.h)
// on the M7.1 settings panel pattern, so the wearer can
// change how name tags show without taking the headset off.
//   * NameTagPanel owns one UiPanel (the panel the Filament
//     leg draws) and a non-owning NameTagOptionsStore* (the
//     M11.2 store the app owns, M16.2). It never copies the
//     options and never owns them: the panel is a view onto
//     the store's live options, and every click goes
//     through the store's setters, so a click persists
//     exactly like an app call — the panel and the app are
//     two writers on the one store, not two copies of the
//     options racing each other. The bare-options
//     constructor the panel used to take is gone on purpose:
//     a bare options pointer has no save path, so clicks
//     through it mutated in memory and silently stopped
//     persisting, which is exactly the gap M16.2 closes.
//   * Four equal-height rows, top to bottom: show tags
//     (toggle shown / hidden), tag distance (cycle 8 / 16 /
//     32 / 64 m), speaking highlight (toggle on / off),
//     reset to defaults. Every row is one button across the
//     panel's full width: u does not matter, v picks the row.
//   * handle_click(u, v) applies the row's action to the
//     store and forwards the options' own events as panel
//     events, so the caller sees exactly what changed (a
//     reset emits one kReset). handle_ui_event() is the
//     wiring shortcut: it takes a UiPointer click event,
//     ignores anything that is not a click on this panel's
//     id, and applies the click's u/v.
//   * row_label(row) is the one line the Filament leg draws
//     for that row and the mirror window can print: "Name
//     tags: shown", "Tag distance: 32 m", "Speaking
//     highlight: on", "Reset to defaults".
//   * A hidden panel refuses clicks and leaves the store
//     alone: the panel only takes input while it is shown,
//     so a stray click through a closed panel never flips an
//     option the wearer cannot see.
// This is its own panel rather than four more rows on the
// M7.1 settings panel: the settings panel's seven-row
// contract is landed (row_at, labels, geometry), and growing
// it to eleven rows would change every one of those. The
// wiring is the same pattern — the app opens this panel
// from the settings area the way it opens any other panel.
// Nothing here calls OpenXR and nothing renders: the
// Filament leg that draws the panel and feeds the real aim
// ray is the Windows-gated next chunk, and the panel's
// placement in the world (where it floats, how it opens)
// is Joe's call when work reaches it. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
// Coordinates follow the xr_math seam: SL world, z-up,
// metres. The panel faces its local +X, u along +Y, v
// along +Z, like every UiPanel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_nametag_store.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Panel rows -------------------------------------------------------
// Four rows, top to bottom. The row order is the panel's
// contract: the Filament leg draws row_label(i) at row i.
enum class NameTagPanelRow : int {
    kShowTags = 0,
    kDistance = 1,
    kHighlight = 2,
    kReset = 3,
};

// Four rows on the panel.
inline constexpr int kNameTagPanelRowCount = 4;

// --- Panel events -----------------------------------------------------
// One click's events, in order, forwarded from the options
// the click changed: kSettingChanged carries the setting
// name and the new value (show_tags / speaking_highlight:
// 0 off / 1 on; max_distance_m: the plain value);
// kReset carries an empty name and value 0.
enum class NameTagPanelEventKind : int {
    kSettingChanged = 0,
    kReset = 1,
};

struct NameTagPanelEvent {
    NameTagPanelEventKind kind = NameTagPanelEventKind::kSettingChanged;
    std::string setting;
    double value = 0.0;
};

// --- Default panel geometry -------------------------------------------
// A panel 0.9 m wide by 0.4 m high (4 rows of 0.1 m), centred
// 1.5 m in front of the origin at 1.6 m up, facing +X — the
// same placement as the M7.1 settings panel, an arm's reach
// out at standing eye height. The caller may pass any valid
// UiPanel instead.
UiPanel default_nametag_panel(int panel_id = 0);

// --- Name-tag options panel -------------------------------------------
// Owns the panel geometry and the visibility flag; the
// store is the app's, held as a non-owning pointer.
// events() returns this click's events after handle_click()
// / handle_ui_event(); a refused click leaves the store
// untouched and sets last_error. The panel is valid only
// when built on a non-null store and a valid UiPanel; an
// invalid panel refuses every click.
class NameTagPanel {
public:
    NameTagPanel(NameTagOptionsStore* store, const UiPanel& panel);
    NameTagPanel(NameTagOptionsStore* store);

    // True when the panel was built on a live store and a
    // valid panel. False panels refuse every click.
    bool is_valid() const { return valid_; }

    // The row a v coordinate lands in, 0..3 top to bottom,
    // or -1 for a non-finite v or one outside [0, 1]. A
    // click exactly on a row boundary belongs to the row
    // below it (the higher index).
    static int row_at(double v);

    // The label for a row, "" for an out-of-range row. The
    // labels read the live options, so they change as the
    // options change.
    std::string row_label(int row) const;

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row. Refuses a hidden
    // or invalid panel, a non-finite u/v, or a v outside
    // [0, 1]; a refused click leaves the store alone.
    // Returns true when a row's action applied.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click applied.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    const UiPanel& panel() const { return panel_; }
    // The store the panel writes through (null when the
    // panel was built on a null store).
    NameTagOptionsStore* store() const { return store_; }
    // The store's live options, read-only: the panel never
    // mutates through this pointer — every write goes
    // through the store's setters, so it is persisted.
    const NameTagOptions* options() const {
        return store_ != nullptr ? &store_->options() : nullptr;
    }
    const std::vector<NameTagPanelEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(NameTagPanelEventKind kind);
    static const char* row_name(NameTagPanelRow row);

private:
    // Apply one row's action to the store and forward
    // the options' events as panel events. Returns false
    // when the store call refused (the panel event list
    // stays empty and last_error carries the reason).
    bool apply_row(int row);
    // Copy the store's options' current events into events_.
    void forward_events();

    NameTagOptionsStore* store_ = nullptr;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = true;
    std::string last_error_;
    std::vector<NameTagPanelEvent> events_;
};

}  // namespace lpoculus
