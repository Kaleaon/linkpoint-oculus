// xr_boundary.h — M6 boundary / guardian proximity.
//
// The M6.5 logic half: the shell-side play-space boundary the
// viewer watches while the user is in the headset, so it can
// warn before they walk into a wall. The OpenXR runtime hands
// the shell the play-space rectangle
// (xrGetReferenceSpaceBoundsRect — width and depth in metres,
// centred on the reference-space origin); this class holds
// that rectangle and, given the head position in the
// play-space ground plane, answers how far the head is from
// the nearest edge and which of three proximity states the
// user is in:
//   * kClear — comfortably inside the bounds;
//   * kNear — close enough to an edge to warn;
//   * kAtEdge — at or past an edge, warn loudly.
// The states carry hysteresis so the warning does not flicker
// when the user hovers near a threshold: the user enters
// kNear when the distance drops below 0.5 m but only leaves
// it when the distance rises past 0.65 m; they enter kAtEdge
// below 0.15 m and only leave it past 0.30 m. Every threshold
// is exclusive — a distance exactly on a threshold stays in
// the current state.
// The distance is signed: positive inside the rectangle, 0 on
// an edge, negative outside it (the distance to the nearest
// edge from outside). A user who has stepped past the
// boundary is therefore kAtEdge with a negative distance,
// and coming back inside re-enters kNear only past the 0.30 m
// exit, not the moment they cross the line.
// Before bounds are set the state is kUnknown and update()
// is refused; before the first update after bounds are set
// the state is still kUnknown. set_bounds() resets the state
// to kUnknown (a new room means a new evaluation). A refused
// call leaves the state untouched and sets last_error.
// reset() clears the bounds, the state, and the counts, and
// emits one kReset. Every successful set_bounds() emits two
// kBoundsSet events, in order: "width_m", then "depth_m"; a
// state change emits one kStateChanged event carrying the new
// state name and the distance that caused it.
// Coordinates follow the xr_math / xr_rig seam: SL world,
// z-up, metres, the ground plane is x/y, x forward, y left.
// The head position passed to update() is in the play-space
// plane relative to the rectangle's centre — the frame loop
// passes the tracked head position in when it has it.
// Nothing here calls OpenXR and nothing here talks to the
// grid: the real boundary rectangle comes from
// xrGetReferenceSpaceBoundsRect, which is Windows-gated.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET
// until a Windows + Rift run proves it against a real
// Guardian setup.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- Boundary proximity states ------------------------------------------
// kUnknown: no bounds set yet, or bounds set but no head pose
// seen yet. kClear / kNear / kAtEdge: the three proximity
// levels, in increasing urgency.
enum class BoundaryState : int {
    kUnknown = 0,
    kClear = 1,
    kNear = 2,
    kAtEdge = 3,
};

// --- Boundary events ----------------------------------------------------
// One call's events, in order. kBoundsSet carries the setting
// name ("width_m" / "depth_m") and that bound in metres.
// kStateChanged carries the new state's name ("clear" / "near"
// / "at_edge") and the distance to the nearest edge in metres
// that caused the change. kReset carries an empty name and
// value 0.
enum class BoundaryEventKind : int {
    kBoundsSet = 0,
    kStateChanged = 1,
    kReset = 2,
};

struct BoundaryEvent {
    BoundaryEventKind kind = BoundaryEventKind::kBoundsSet;
    std::string setting;
    double value = 0.0;
};

// --- Boundary guard -----------------------------------------------------
// Owns the play-space rectangle and the proximity state.
// Every mutating call clears events() first and then pushes
// that call's events, so events() always reads as "what this
// call did". A refused call leaves the state untouched and
// sets last_error.
class BoundaryGuard {
public:
    // The distance (m) below which the head enters kNear from
    // kClear, and above which it leaves kNear for kClear.
    static constexpr double kNearEnterM = 0.5;
    static constexpr double kNearExitM = 0.65;
    // The distance (m) below which the head enters kAtEdge
    // from kNear, and above which it leaves kAtEdge for kNear.
    static constexpr double kEdgeEnterM = 0.15;
    static constexpr double kEdgeExitM = 0.30;
    // Bounds the setter accepts, per side, in metres: a
    // play-space smaller than 0.5 m is not a room, and the
    // OpenXR bounds rect never reports a side past 20 m.
    static constexpr double kMinBoundM = 0.5;
    static constexpr double kMaxBoundM = 20.0;

    BoundaryGuard() = default;

    // Set the play-space rectangle from the runtime's bounds
    // rect: width_m is the x extent, depth_m the y extent,
    // both in metres, centred on the play-space origin.
    // Refuses a non-finite side or one outside
    // [kMinBoundM, kMaxBoundM] (last_error set, the old
    // bounds and state kept). On success the state resets
    // to kUnknown (a new room means a new evaluation), the
    // last distance is forgotten, and two kBoundsSet events
    // are emitted.
    bool set_bounds(double width_m, double depth_m);

    // Feed the head position in the play-space ground plane
    // (metres, x forward / y left, relative to the
    // rectangle's centre) and update the proximity state.
    // Refuses when no bounds are set, or a non-finite
    // coordinate (last_error set, the state untouched). On
    // success distance_to_edge_m() is the signed distance to
    // the nearest edge and the state follows the hysteresis
    // rules in the header comment; a state change emits one
    // kStateChanged event.
    bool update(double x_m, double y_m);

    // Clear the bounds, the state, the last distance, and
    // the update count. Emits one kReset. Always succeeds.
    void reset();

    // True once set_bounds() has landed and until reset().
    bool has_bounds() const { return has_bounds_; }
    // The rectangle's sides in metres; 0.0 with no bounds.
    double width_m() const { return width_m_; }
    double depth_m() const { return depth_m_; }
    // True once an update() has landed since the bounds
    // were set (or since construction / reset()).
    bool updated() const { return updated_; }
    // The signed distance to the nearest edge in metres
    // from the last update(): positive inside, 0 on an
    // edge, negative outside. 0.0 before any update.
    double distance_to_edge_m() const { return distance_m_; }
    // The current proximity state.
    BoundaryState state() const { return state_; }
    // True when the state is kNear or kAtEdge — the mirror
    // window / HUD should be showing a warning.
    bool warning_active() const {
        return state_ == BoundaryState::kNear ||
               state_ == BoundaryState::kAtEdge;
    }
    // How many update() calls have landed since
    // construction / reset() / the last set_bounds().
    uint64_t update_count() const { return update_count_; }

    // The one-line status string the mirror window prints:
    // "no bounds yet" with no bounds, "boundary unknown, no
    // head pose yet" with bounds but no update, otherwise
    // "boundary <state>, <distance> m to edge" with the
    // distance to two decimals. Examples: "boundary clear,
    // 1.50 m to edge", "boundary at_edge, -0.25 m to edge".
    std::string status_line() const;

    const std::vector<BoundaryEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* state_name(BoundaryState state);
    static const char* event_name(BoundaryEventKind kind);

private:
    bool has_bounds_ = false;
    double width_m_ = 0.0;
    double depth_m_ = 0.0;
    bool updated_ = false;
    double distance_m_ = 0.0;
    BoundaryState state_ = BoundaryState::kUnknown;
    uint64_t update_count_ = 0;
    mutable std::string last_error_;
    std::vector<BoundaryEvent> events_;
};

}  // namespace lpoculus
