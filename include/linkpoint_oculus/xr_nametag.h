// xr_nametag.h — M10 name-tag display options.
//
// The M10.7 logic half: the shell-side preferences for how nearby
// avatars' name tags are shown, on the M4 roster (xr_social.h):
//   * show_tags — whether name tags are drawn at all (default on).
//     Off means no tag for anyone, whatever the roster says.
//   * max_distance_m — the tag cutoff in metres (default 32, the
//     roster's own default). This REPLACES the roster config's
//     nametag_max_distance_m for the display decision: the roster
//     still owns presence and the tag geometry, but the wearer's
//     preference is the distance that counts. The roster gains a
//     nametag_visible_at() overload for exactly this — the options
//     never reimplement the FOV math.
//   * speaking_highlight — whether a speaking avatar's tag is
//     highlighted (default on). The highlight is a display flag
//     the Filament leg reads; it never changes who speaks.
// These are pure shell preferences: they change what the shell
// draws, never what the grid sees, so no lp_* surface is involved
// and the shell invents no protocol. Every setter refuses an
// invalid value and leaves the options untouched (last_error
// set). Every successful mutation emits one kSettingChanged event
// carrying the setting name and the new value (bools as 0 / 1);
// reset() restores the defaults and emits one kReset. events()
// is cleared at the start of every mutating call, so it always
// reads as "what this call did".
//   * tag_state_for() is the application half: for one avatar, the
//     visible / highlighted decision from the roster + the head
//     pose under these options. visible is show_tags AND the
//     roster's tag visibility at this cutoff; highlighted is
//     visible AND speaking_highlight AND the avatar speaking.
//     The Filament leg calls this once per avatar per frame and
//     draws what it returns; the panel (xr_nametag_panel.h) is
//     what changes the options from inside the headset.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid. Persistence lives in xr_nametag_store.h
// (NameTagOptionsStore, M11.2, on the M6.2 store pattern) —
// this module is the in-memory options only. All of it is
// UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
// against a real user.
#pragma once

#include <string>
#include <vector>

#include "linkpoint_oculus/xr_social.h"

namespace lpoculus {

// --- Name-tag values ----------------------------------------------------
// show_tags: true (default) or false. max_distance_m: default
// 32.0, in (0, 1000]. speaking_highlight: true (default) or
// false.
struct NameTagOptionsValues {
    bool show_tags = true;
    double max_distance_m = 32.0;
    bool speaking_highlight = true;
};

// max_distance_m finite and in (0, 1000].
bool valid_nametag_values(const NameTagOptionsValues& values);

// Defaults: tags shown, 32 m cutoff, speaking highlight on.
NameTagOptionsValues default_nametag_values();

// --- Name-tag events ----------------------------------------------------
// One call's events, in order. kSettingChanged carries the
// setting name and the new value (show_tags /
// speaking_highlight: 0 off / 1 on; max_distance_m: the plain
// value). kReset carries an empty name and value 0.
enum class NameTagEventKind : int {
    kSettingChanged = 0,
    kReset = 1,
};

struct NameTagEvent {
    NameTagEventKind kind = NameTagEventKind::kSettingChanged;
    std::string setting;
    double value = 0.0;
};

// --- One avatar's tag state -------------------------------------------
// What the Filament leg draws for one avatar: visible — draw the
// tag at the roster's anchor; highlighted — draw it with the
// speaking highlight (a brighter tag / a speaking border, the
// leg's call). highlighted is never true while visible is false.
struct NameTagState {
    bool visible = false;
    bool highlighted = false;
};

// --- Name-tag options ---------------------------------------------------
// Owns the name-tag display options. Every mutating call clears
// events() first and then pushes that call's events, so
// events() always reads as "what this call did". A refused call
// leaves the options untouched and sets last_error.
class NameTagOptions {
public:
    NameTagOptions() : values_(default_nametag_values()) {}
    explicit NameTagOptions(const NameTagOptionsValues& values)
        : values_(values) {}

    // Show or hide every name tag. Emits kSettingChanged
    // ("show_tags", 0 / 1). Always succeeds.
    bool set_show_tags(bool show);
    // Set the tag cutoff, in (0, 1000] m. Refuses out-of-range
    // / non-finite. Emits kSettingChanged ("max_distance_m").
    bool set_max_distance_m(double distance_m);
    // Turn the speaking highlight on or off. Emits
    // kSettingChanged ("speaking_highlight", 0 / 1). Always
    // succeeds.
    bool set_speaking_highlight(bool highlight);

    // Restore every option to its default. Emits one kReset.
    // Always succeeds.
    void reset();

    // True when every option is at its default.
    bool is_default() const;

    // The tag state for one avatar, from the roster + the head
    // pose under these options: visible is show_tags AND the
    // roster's tag visibility at this cutoff; highlighted is
    // visible AND speaking_highlight AND the avatar speaking
    // (the roster's hysteresis state, not the raw voice level).
    // Refuses a null `out`, an unknown agent id, or bad head
    // args — leaving *out untouched and setting last_error.
    // A muted avatar never speaks (the roster's rule), so it
    // is never highlighted either.
    bool tag_state_for(const SocialRoster& roster,
                       const std::string& agent_id,
                       const double head_position[3],
                       const double head_orientation[4],
                       NameTagState* out) const;

    const NameTagOptionsValues& values() const { return values_; }
    const std::vector<NameTagEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(NameTagEventKind kind);

private:
    NameTagOptionsValues values_;
    mutable std::string last_error_;
    std::vector<NameTagEvent> events_;
};

}  // namespace lpoculus
