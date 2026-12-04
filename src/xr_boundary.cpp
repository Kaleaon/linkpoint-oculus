// xr_boundary.cpp — M6 boundary / guardian proximity
// (see xr_boundary.h).
#include "linkpoint_oculus/xr_boundary.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {

// A bound side outside this range is not a play-space the
// runtime would report — it is a unit error or a stale value
// — so the set is refused rather than recorded.
bool valid_bound(double bound_m) {
    return std::isfinite(bound_m) &&
           bound_m >= BoundaryGuard::kMinBoundM &&
           bound_m <= BoundaryGuard::kMaxBoundM;
}

// The signed distance from (x, y) to the nearest edge of a
// rectangle centred on the origin with half-extents
// (half_w, half_d): positive inside, 0 on an edge, negative
// outside (the distance to the nearest edge from outside).
double signed_distance_to_edge(double x_m, double y_m,
                               double half_w, double half_d) {
    const double dx = half_w - std::fabs(x_m);
    const double dy = half_d - std::fabs(y_m);
    return std::min(dx, dy);
}

}  // namespace

const char* BoundaryGuard::state_name(BoundaryState state) {
    switch (state) {
        case BoundaryState::kUnknown: return "unknown";
        case BoundaryState::kClear: return "clear";
        case BoundaryState::kNear: return "near";
        case BoundaryState::kAtEdge: return "at_edge";
    }
    return "unknown";
}

const char* BoundaryGuard::event_name(BoundaryEventKind kind) {
    switch (kind) {
        case BoundaryEventKind::kBoundsSet: return "bounds_set";
        case BoundaryEventKind::kStateChanged: return "state_changed";
        case BoundaryEventKind::kReset: return "reset";
    }
    return "unknown";
}

bool BoundaryGuard::set_bounds(double width_m, double depth_m) {
    events_.clear();
    if (!valid_bound(width_m)) {
        last_error_ = "width must be 0.5 to 20.0 m";
        return false;
    }
    if (!valid_bound(depth_m)) {
        last_error_ = "depth must be 0.5 to 20.0 m";
        return false;
    }
    width_m_ = width_m;
    depth_m_ = depth_m;
    has_bounds_ = true;
    // A new room means a new evaluation: the old proximity
    // state belongs to the old rectangle.
    state_ = BoundaryState::kUnknown;
    updated_ = false;
    distance_m_ = 0.0;
    update_count_ = 0;
    events_.push_back(BoundaryEvent{BoundaryEventKind::kBoundsSet,
                                    "width_m", width_m_});
    events_.push_back(BoundaryEvent{BoundaryEventKind::kBoundsSet,
                                    "depth_m", depth_m_});
    return true;
}

bool BoundaryGuard::update(double x_m, double y_m) {
    events_.clear();
    if (!has_bounds_) {
        last_error_ = "bounds not set";
        return false;
    }
    if (!std::isfinite(x_m) || !std::isfinite(y_m)) {
        last_error_ = "head position must be finite";
        return false;
    }
    distance_m_ = signed_distance_to_edge(x_m, y_m, width_m_ / 2.0,
                                          depth_m_ / 2.0);
    updated_ = true;
    ++update_count_;
    // Hysteresis: the "enter" thresholds are tighter than the
    // "exit" ones, so a head hovering near a threshold does
    // not flicker the warning. Every threshold is exclusive —
    // exactly on it, the state stays where it is. The edge
    // check comes first so a head at 0.1 m enters kAtEdge
    // directly from kClear instead of stopping at kNear.
    BoundaryState next = state_;
    switch (state_) {
        case BoundaryState::kUnknown:
        case BoundaryState::kClear:
            if (distance_m_ < kEdgeEnterM) {
                next = BoundaryState::kAtEdge;
            } else if (distance_m_ < kNearEnterM) {
                next = BoundaryState::kNear;
            } else {
                next = BoundaryState::kClear;
            }
            break;
        case BoundaryState::kNear:
            if (distance_m_ < kEdgeEnterM) {
                next = BoundaryState::kAtEdge;
            } else if (distance_m_ > kNearExitM) {
                next = BoundaryState::kClear;
            }
            break;
        case BoundaryState::kAtEdge:
            if (distance_m_ > kEdgeExitM) {
                next = BoundaryState::kNear;
            }
            break;
    }
    if (next != state_) {
        state_ = next;
        events_.push_back(
            BoundaryEvent{BoundaryEventKind::kStateChanged,
                          state_name(state_), distance_m_});
    }
    return true;
}

void BoundaryGuard::reset() {
    events_.clear();
    has_bounds_ = false;
    width_m_ = 0.0;
    depth_m_ = 0.0;
    updated_ = false;
    distance_m_ = 0.0;
    state_ = BoundaryState::kUnknown;
    update_count_ = 0;
    events_.push_back(BoundaryEvent{BoundaryEventKind::kReset, "", 0.0});
}

std::string BoundaryGuard::status_line() const {
    if (!has_bounds_) return "no bounds yet";
    if (!updated_) return "boundary unknown, no head pose yet";
    char buf[96];
    std::snprintf(buf, sizeof(buf), "boundary %s, %.2f m to edge",
                  state_name(state_), distance_m_);
    return std::string(buf);
}

}  // namespace lpoculus
