// xr_ui.h — M3 laser-pointer UI interaction.
//
// The third M3 chunk: pointing at in-world UI panels with the aim
// ray from the Touch input seam (xr_input.h) and clicking them with
// the trigger. This header is the half that IS provable on the Linux
// dev VM — the runtime-independent hit-test + pointer state machine:
//   * UiPanel: a flat rectangular panel in SL world space (centre +
//     orientation + width/height in metres). A panel faces its local
//     +X (the xr_math forward); its surface spans local +Y (right)
//     by width and local +Z (up) by height. u runs 0..1 left-to-
//     right along +Y, v runs 0..1 bottom-to-top along +Z.
//   * ray_panel_hit: ray/plane intersection against one panel,
//     nearest-hit wins across the panel list; a hit outside the
//     panel bounds, behind the ray origin, past max_distance_m, or
//     against a ray parallel to the panel is no hit.
//   * UiPointer: per-frame pointer state. update() takes the aim
//     ray (origin + direction from aim_ray()) and the trigger
//     state and emits this frame's events: hover enter/exit when
//     the hovered panel changes, press on a trigger press edge
//     while hovering, release on a trigger release edge, and click
//     when a press and its release both land on the same panel.
//     update_no_ray() is the honest path when the controller is
//     untracked (aim_ray() refused): the hover clears, trigger
//     edges are still tracked, and no click is ever invented.
// Nothing here calls OpenXR and nothing renders: the Filament /
// Win32 leg that draws panels and feeds the real aim ray is the
// Windows-gated next chunk, and no panel content or click action
// is defined here — the shell maps panel ids + uv to its own UI.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves the real action reads.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

// --- One in-world UI panel --------------------------------------------
// id >= 0 and unique within a UiPointer (add_panel refuses a
// duplicate). width_m / height_m are the full spans in metres.
struct UiPanel {
    int id = -1;
    double center[3] = {0.0, 0.0, 0.0};
    double orientation[4] = {0.0, 0.0, 0.0, 1.0};
    double width_m = 0.0;
    double height_m = 0.0;
};

bool valid_ui_panel(const UiPanel& panel);

// --- A ray hit on a panel ---------------------------------------------
// u / v are 0..1 across the panel (u along local +Y, v along
// local +Z); point is the world-space hit; distance_m is the
// distance along the (normalised) ray from its origin.
struct UiHit {
    int panel_id = -1;
    double distance_m = 0.0;
    double u = 0.0;
    double v = 0.0;
    double point[3] = {0.0, 0.0, 0.0};
};

// Ray/plane hit test against one panel. Refuses NULL args, a
// non-finite origin or direction, a zero direction, an invalid
// panel, or a max_distance_m that is not in (0, 100]. A direction
// need not be unit length — it is normalised internally, so
// distance_m is always in metres.
bool ray_panel_hit(const double origin[3], const double direction[3],
                   const UiPanel& panel, double max_distance_m, UiHit* out);

// --- Pointer tuning ---------------------------------------------------
struct UiConfig {
    double max_distance_m = 10.0;  // panels past this are out of reach
};

// max_distance_m in (0, 100].
bool valid_ui_config(const UiConfig& cfg);

// --- Pointer events ---------------------------------------------------
// One frame's events, in order: hover exit (old panel), hover
// enter (new panel), then press / release / click for the trigger
// edges that frame. A click is emitted after its release, only
// when the press and the release both landed on the same panel.
enum class UiEventKind : int32_t {
    kHoverEnter = 0,
    kHoverExit = 1,
    kPress = 2,
    kRelease = 3,
    kClick = 4,
};

struct UiEvent {
    UiEventKind kind = UiEventKind::kHoverEnter;
    int panel_id = -1;
    double u = 0.0;
    double v = 0.0;
};

// --- Per-frame pointer state ------------------------------------------
// Owns the panel list and the hover / trigger state. update() is
// called once per frame with the aim ray and the trigger state;
// update_no_ray() is called instead when there is no aim ray
// (untracked controller). events() returns this frame's events
// after either call; hover() returns the current hover hit, or a
// UiHit with panel_id -1 when nothing is hovered.
// The first update establishes the trigger state without emitting
// a press/release edge (there is no previous frame to edge
// against), and establishes the hover without a hover enter —
// mirroring the input seam.
class UiPointer {
public:
    explicit UiPointer(const UiConfig& config = UiConfig())
        : config_(config) {}

    // Panel list. add_panel copies the panel and refuses an invalid
    // panel or a duplicate id; remove_panel returns false when the
    // id is not listed. Removing the hovered or pressed panel clears
    // that state without emitting events — the next update reports
    // the change. clear_panels drops the whole list the same way.
    bool add_panel(const UiPanel& panel);
    bool remove_panel(int id);
    void clear_panels();
    std::size_t panel_count() const { return panels_.size(); }
    bool has_panel(int id) const;

    // One frame with an aim ray. Refuses NULL / non-finite /
    // zero-length ray args and leaves the state alone.
    bool update(const double origin[3], const double direction[3],
                bool trigger_down);
    // One frame with no aim ray (untracked controller): hover
    // clears, trigger edges are still tracked, no click invented.
    bool update_no_ray(bool trigger_down);

    const std::vector<UiEvent>& events() const { return events_; }
    const UiHit& hover() const { return hover_; }
    const UiConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(UiEventKind kind);

private:
    // Nearest hit across the panel list, or false when nothing is
    // hit. Never touches the public state.
    bool nearest_hit(const double origin[3], const double direction[3],
                     UiHit* out) const;
    // Shared tail of update() / update_no_ray(): given the hit (or
    // none) and the trigger state, emit this frame's events and
    // advance the hover / trigger / press state.
    void advance(const UiHit* hit, bool trigger_down);

    UiConfig config_;
    std::string last_error_;
    std::vector<UiPanel> panels_;
    std::vector<UiEvent> events_;

    UiHit hover_{};             // panel_id -1 when nothing hovered
    bool trigger_down_ = false;
    bool have_state_ = false;   // first update establishes hover +
                                // trigger state without emitting edges
    bool pressed_ = false;      // a press is outstanding
    int pressed_panel_ = -1;    // panel the press landed on
    double pressed_u_ = 0.0;
    double pressed_v_ = 0.0;
};

}  // namespace lpoculus
