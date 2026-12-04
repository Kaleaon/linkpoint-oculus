// xr_pick.h — M5 in-world object picking (touch / sit / pay).
//
// The first M5 chunk: pointing at world objects with the aim ray
// from the Touch input seam (xr_input.h) and acting on them with
// the trigger. This header is the half that IS provable on the
// Linux dev VM — the runtime-independent hit-test + picker state
// machine:
//   * PickableObject: a world object reduced to a bounding sphere
//     (centre + radius in metres, SL world, z-up) plus its grid
//     id (a UUID string). A sphere is a first approximation —
//     prims are boxes / spheres / cylinders, and a tight box
//     bound is the follow-up; the sphere never claims to be the
//     prim's shape, only a pickable bound around it.
//   * ray_sphere_hit: ray/sphere intersection, nearest hit in
//     metres; a ray starting inside the sphere hits at distance 0
//     (the wearer is inside the bound), a grazing ray counts as a
//     hit, and a hit behind the origin or past max_distance_m is
//     no hit.
//   * ObjectPicker: per-frame picker state, mirroring UiPointer
//     (xr_ui.h). update() takes the aim ray and the trigger +
//     squeeze states and emits this frame's events: hover
//     enter/exit when the hovered object changes, press on a
//     trigger press edge while hovering, release on a trigger
//     release edge, click when a press and its release both land
//     on the same object (the shell maps a click to the SL touch
//     action and selects the object), context when the press was
//     made with the squeeze held (the shell maps it to the object
//     menu — sit / pay / ... — the SL right-click equivalent),
//     and deselect when a press lands on empty space while
//     something is selected. update_no_ray() is the honest path
//     when the controller is untracked: the hover clears, trigger
//     edges are still tracked, and no click is ever invented.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: the Filament / Win32 leg that draws the highlight
// and feeds the real aim ray is the Windows-gated next chunk,
// and the sit / pay actions themselves wait on the lp_* object-
// action surface in linkpoint-base, which does not exist yet
// (a follow-up, not a blocker). All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a Windows
// + Rift run proves the real action reads.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

// --- One pickable world object ----------------------------------------
// id is the grid object id (UUID string, non-empty, unique within
// an ObjectPicker — add_object refuses a duplicate). radius_m is
// the bounding sphere in metres, in (0, 100]: SL prims are at most
// 64 m across, so a larger bound is garbage, not a prim.
struct PickableObject {
    std::string id;
    double center[3] = {0.0, 0.0, 0.0};
    double radius_m = 0.0;
};

bool valid_pickable_object(const PickableObject& object);

// --- A ray hit on an object -------------------------------------------
// distance_m is the distance along the (normalised) ray from its
// origin; point is the world-space hit.
struct PickHit {
    std::string object_id;
    double distance_m = 0.0;
    double point[3] = {0.0, 0.0, 0.0};
};

// Ray/sphere hit test. Refuses NULL args, a non-finite origin or
// direction, a zero direction, a non-finite centre, a radius_m
// not in (0, 100], or a max_distance_m not in (0, 100]. A
// direction need not be unit length — it is normalised internally,
// so distance_m is always in metres. The origin inside the sphere
// hits at distance 0.
bool ray_sphere_hit(const double origin[3], const double direction[3],
                    const double center[3], double radius_m,
                    double max_distance_m, double* distance_m,
                    double point[3]);

// --- Picker tuning ----------------------------------------------------
struct PickConfig {
    double max_distance_m = 10.0;  // objects past this are out of reach
};

// max_distance_m in (0, 100].
bool valid_pick_config(const PickConfig& cfg);

// --- Picker events ----------------------------------------------------
// One frame's events, in order: hover exit (old object), hover
// enter (new object), then press / release / click / context /
// deselect for the trigger edges that frame. A click is emitted
// after its release, only when the press and the release both
// landed on the same object; a context is emitted instead when
// the press was made with the squeeze held. A deselect is emitted
// on a press that lands on empty space while an object is
// selected. Press and release carry the object under the ray at
// that moment (empty id when none); deselect carries the id that
// was just deselected.
enum class PickEventKind : int32_t {
    kHoverEnter = 0,
    kHoverExit = 1,
    kPress = 2,
    kRelease = 3,
    kClick = 4,    // touch + select
    kContext = 5,  // object menu (sit / pay / ...) — squeeze + click
    kDeselect = 6,
};

struct PickEvent {
    PickEventKind kind = PickEventKind::kHoverEnter;
    std::string object_id;
    double distance_m = 0.0;
    double point[3] = {0.0, 0.0, 0.0};
};

// --- Per-frame picker state -------------------------------------------
// Owns the object list and the hover / trigger / selection state.
// update() is called once per frame with the aim ray and the
// trigger + squeeze states; update_no_ray() is called instead
// when there is no aim ray (untracked controller). events()
// returns this frame's events after either call; hover() returns
// the current hover hit, or a PickHit with an empty object_id
// when nothing is hovered; selected_id() returns the selected
// object's id, or empty when nothing is selected.
// The first update establishes the trigger state without emitting
// a press/release edge (there is no previous frame to edge
// against), and establishes the hover without a hover enter —
// mirroring the input seam and UiPointer.
class ObjectPicker {
public:
    explicit ObjectPicker(const PickConfig& config = PickConfig())
        : config_(config) {}

    // Object list. add_object copies the object and refuses an
    // invalid object or a duplicate id; remove_object returns
    // false when the id is not listed. Removing the hovered,
    // pressed, or selected object clears that state without
    // emitting events — the next update reports the change.
    // clear_objects drops the whole list the same way.
    bool add_object(const PickableObject& object);
    bool remove_object(const std::string& id);
    void clear_objects();
    std::size_t object_count() const { return objects_.size(); }
    bool has_object(const std::string& id) const;

    // One frame with an aim ray. Refuses NULL / non-finite /
    // zero-length ray args and leaves the state alone.
    bool update(const double origin[3], const double direction[3],
                bool trigger_down, bool squeeze_down);
    // One frame with no aim ray (untracked controller): hover
    // clears, trigger edges are still tracked, no click invented.
    bool update_no_ray(bool trigger_down, bool squeeze_down);

    const std::vector<PickEvent>& events() const { return events_; }
    const PickHit& hover() const { return hover_; }
    const std::string& selected_id() const { return selected_id_; }
    const PickConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(PickEventKind kind);

private:
    // Nearest hit across the object list, or false when nothing is
    // hit. Never touches the public state.
    bool nearest_hit(const double origin[3], const double direction[3],
                     PickHit* out) const;
    // Shared tail of update() / update_no_ray(): given the hit (or
    // none), whether a ray was supplied at all, and the trigger +
    // squeeze states, emit this frame's events and advance the
    // hover / trigger / press / selection state. A press with no
    // ray never deselects — with no ray we cannot say it landed on
    // empty space.
    void advance(const PickHit* hit, bool have_ray, bool trigger_down,
                 bool squeeze_down);

    PickConfig config_;
    std::string last_error_;
    std::vector<PickableObject> objects_;
    std::vector<PickEvent> events_;

    PickHit hover_{};               // empty object_id when nothing hovered
    std::string selected_id_;       // empty when nothing selected
    bool trigger_down_ = false;
    bool have_state_ = false;       // first update establishes hover +
                                    // trigger state without emitting edges
    bool pressed_ = false;          // a press is outstanding
    std::string pressed_object_;    // object the press landed on
    bool pressed_squeeze_ = false;  // squeeze was held at the press
};

}  // namespace lpoculus
