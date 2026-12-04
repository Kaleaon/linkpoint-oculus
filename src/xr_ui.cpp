// xr_ui.cpp — M3 laser-pointer UI interaction (see xr_ui.h).
#include "linkpoint_oculus/xr_ui.h"

#include <cmath>

namespace lpoculus {

namespace {

bool finite4(const double v[4]) {
    return v && std::isfinite(v[0]) && std::isfinite(v[1]) &&
           std::isfinite(v[2]) && std::isfinite(v[3]);
}

double dot3(const double a[3], const double b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

}  // namespace

bool valid_ui_panel(const UiPanel& panel) {
    if (panel.id < 0) return false;
    if (!finite3(panel.center) || !finite4(panel.orientation)) return false;
    if (!std::isfinite(panel.width_m) || !std::isfinite(panel.height_m)) return false;
    if (panel.width_m <= 0.0 || panel.height_m <= 0.0) return false;
    return true;
}

bool valid_ui_config(const UiConfig& cfg) {
    return std::isfinite(cfg.max_distance_m) && cfg.max_distance_m > 0.0 &&
           cfg.max_distance_m <= 100.0;
}

bool ray_panel_hit(const double origin[3], const double direction[3],
                   const UiPanel& panel, double max_distance_m, UiHit* out) {
    if (!origin || !direction || !out) return false;
    if (!finite3(origin) || !finite3(direction)) return false;
    if (!valid_ui_panel(panel)) return false;
    if (!std::isfinite(max_distance_m) || max_distance_m <= 0.0 ||
        max_distance_m > 100.0)
        return false;
    const double dir_len =
        std::sqrt(dot3(direction, direction));
    if (!(dir_len > 0.0)) return false;
    // Panel axes from its orientation (xr_math seam: forward =
    // q*(1,0,0), right = q*(0,1,0), up = q*(0,0,1)).
    const double kX[3] = {1.0, 0.0, 0.0};
    const double kY[3] = {0.0, 1.0, 0.0};
    const double kZ[3] = {0.0, 0.0, 1.0};
    double normal[3], right[3], up[3];
    if (!rotate_vector(panel.orientation, kX, normal)) return false;
    if (!rotate_vector(panel.orientation, kY, right)) return false;
    if (!rotate_vector(panel.orientation, kZ, up)) return false;
    // Unit direction, so the plane distance is in metres.
    double dir[3] = {direction[0] / dir_len, direction[1] / dir_len,
                     direction[2] / dir_len};
    const double denom = dot3(dir, normal);
    // Parallel (or nearly so): no hit, never a division by ~0.
    if (std::fabs(denom) < 1e-12) return false;
    double to_center[3] = {panel.center[0] - origin[0],
                           panel.center[1] - origin[1],
                           panel.center[2] - origin[2]};
    const double t = dot3(to_center, normal) / denom;
    if (t < 0.0 || t > max_distance_m) return false;
    double point[3] = {origin[0] + t * dir[0], origin[1] + t * dir[1],
                       origin[2] + t * dir[2]};
    double rel[3] = {point[0] - panel.center[0], point[1] - panel.center[1],
                     point[2] - panel.center[2]};
    // u along +Y (right), v along +Z (up); 0..1 across the panel.
    const double u = dot3(rel, right) / (panel.width_m * 0.5) * 0.5 + 0.5;
    const double v = dot3(rel, up) / (panel.height_m * 0.5) * 0.5 + 0.5;
    if (u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0) return false;
    out->panel_id = panel.id;
    out->distance_m = t;
    out->u = u;
    out->v = v;
    out->point[0] = point[0];
    out->point[1] = point[1];
    out->point[2] = point[2];
    return true;
}

const char* UiPointer::event_name(UiEventKind kind) {
    switch (kind) {
        case UiEventKind::kHoverEnter: return "hover_enter";
        case UiEventKind::kHoverExit: return "hover_exit";
        case UiEventKind::kPress: return "press";
        case UiEventKind::kRelease: return "release";
        case UiEventKind::kClick: return "click";
    }
    return "unknown";
}

bool UiPointer::add_panel(const UiPanel& panel) {
    if (!valid_ui_panel(panel)) {
        last_error_ = "invalid panel";
        return false;
    }
    if (has_panel(panel.id)) {
        last_error_ = "duplicate panel id";
        return false;
    }
    panels_.push_back(panel);
    return true;
}

bool UiPointer::remove_panel(int id) {
    for (std::size_t i = 0; i < panels_.size(); ++i) {
        if (panels_[i].id != id) continue;
        panels_.erase(panels_.begin() + static_cast<long>(i));
        // The panel is gone: any hover / press on it is over.
        // No events are emitted here — the next update() reports
        // the change (hover exit) against the new panel list.
        if (hover_.panel_id == id) hover_ = UiHit{};
        if (pressed_ && pressed_panel_ == id) {
            pressed_ = false;
            pressed_panel_ = -1;
        }
        return true;
    }
    last_error_ = "panel id not listed";
    return false;
}

void UiPointer::clear_panels() {
    panels_.clear();
    hover_ = UiHit{};
    pressed_ = false;
    pressed_panel_ = -1;
}

bool UiPointer::has_panel(int id) const {
    for (const UiPanel& p : panels_) {
        if (p.id == id) return true;
    }
    return false;
}

bool UiPointer::nearest_hit(const double origin[3], const double direction[3],
                            UiHit* out) const {
    bool found = false;
    UiHit best{};
    for (const UiPanel& panel : panels_) {
        UiHit hit{};
        if (!ray_panel_hit(origin, direction, panel, config_.max_distance_m,
                           &hit))
            continue;
        if (!found || hit.distance_m < best.distance_m) {
            best = hit;
            found = true;
        }
    }
    if (found && out) *out = best;
    return found;
}

void UiPointer::advance(const UiHit* hit, bool trigger_down) {
    events_.clear();
    const int hovered_id = hit ? hit->panel_id : -1;

    // Hover change: exit the old panel, then enter the new one.
    // The first update only establishes the hover, silently.
    if (have_state_ && hovered_id != hover_.panel_id) {
        if (hover_.panel_id >= 0) {
            events_.push_back(UiEvent{UiEventKind::kHoverExit, hover_.panel_id,
                                      hover_.u, hover_.v});
        }
        if (hit) {
            events_.push_back(UiEvent{UiEventKind::kHoverEnter, hit->panel_id,
                                      hit->u, hit->v});
        }
    }
    hover_ = hit ? *hit : UiHit{};

    // Trigger edges. The first update only establishes the state.
    const bool press_edge = have_state_ && trigger_down && !trigger_down_;
    const bool release_edge = have_state_ && !trigger_down && trigger_down_;
    if (press_edge && hit) {
        pressed_ = true;
        pressed_panel_ = hit->panel_id;
        pressed_u_ = hit->u;
        pressed_v_ = hit->v;
        events_.push_back(UiEvent{UiEventKind::kPress, hit->panel_id, hit->u,
                                  hit->v});
    }
    if (release_edge) {
        // A release always reports, even when the press never
        // landed on a panel — the shell may need it to cancel a
        // drag. The panel is the one under the ray now, or -1.
        events_.push_back(UiEvent{UiEventKind::kRelease, hovered_id,
                                  hit ? hit->u : 0.0, hit ? hit->v : 0.0});
        if (pressed_ && pressed_panel_ == hovered_id && hovered_id >= 0) {
            events_.push_back(UiEvent{UiEventKind::kClick, hovered_id,
                                      hit->u, hit->v});
        }
        pressed_ = false;
        pressed_panel_ = -1;
    }
    trigger_down_ = trigger_down;
    have_state_ = true;
}

bool UiPointer::update(const double origin[3], const double direction[3],
                       bool trigger_down) {
    if (!valid_ui_config(config_)) {
        last_error_ = "invalid config";
        return false;
    }
    if (!origin || !direction) {
        last_error_ = "NULL ray";
        return false;
    }
    if (!finite3(origin) || !finite3(direction)) {
        last_error_ = "non-finite ray";
        return false;
    }
    const double dir_len =
        std::sqrt(dot3(direction, direction));
    if (!(dir_len > 0.0)) {
        last_error_ = "zero-length ray direction";
        return false;
    }
    UiHit hit{};
    const bool found = nearest_hit(origin, direction, &hit);
    advance(found ? &hit : nullptr, trigger_down);
    return true;
}

bool UiPointer::update_no_ray(bool trigger_down) {
    if (!valid_ui_config(config_)) {
        last_error_ = "invalid config";
        return false;
    }
    // No ray: hover clears (an exit event if one was hovered) and
    // trigger edges are still tracked; a press with no hover records
    // nothing, so no click can be invented from an untracked hand.
    advance(nullptr, trigger_down);
    return true;
}

}  // namespace lpoculus
