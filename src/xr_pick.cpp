// xr_pick.cpp — M5 in-world object picking (see xr_pick.h).
#include "linkpoint_oculus/xr_pick.h"

#include <cmath>

namespace lpoculus {

namespace {

double dot3(const double a[3], const double b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

}  // namespace

bool valid_pickable_object(const PickableObject& object) {
    if (object.id.empty()) return false;
    if (!finite3(object.center)) return false;
    if (!std::isfinite(object.radius_m)) return false;
    if (object.radius_m <= 0.0 || object.radius_m > 100.0) return false;
    return true;
}

bool valid_pick_config(const PickConfig& cfg) {
    return std::isfinite(cfg.max_distance_m) && cfg.max_distance_m > 0.0 &&
           cfg.max_distance_m <= 100.0;
}

bool ray_sphere_hit(const double origin[3], const double direction[3],
                    const double center[3], double radius_m,
                    double max_distance_m, double* distance_m,
                    double point[3]) {
    if (!origin || !direction || !center || !distance_m || !point)
        return false;
    if (!finite3(origin) || !finite3(direction) || !finite3(center))
        return false;
    if (!std::isfinite(radius_m) || radius_m <= 0.0 || radius_m > 100.0)
        return false;
    if (!std::isfinite(max_distance_m) || max_distance_m <= 0.0 ||
        max_distance_m > 100.0)
        return false;
    const double dir_len = std::sqrt(dot3(direction, direction));
    if (!(dir_len > 0.0)) return false;
    // Unit direction, so the hit distance is in metres.
    const double dir[3] = {direction[0] / dir_len, direction[1] / dir_len,
                           direction[2] / dir_len};
    // oc = origin - center; |origin + t*dir - center|^2 = r^2 gives
    // t^2 + 2*b*t + c = 0 with b = dot(oc, dir), c = |oc|^2 - r^2.
    const double oc[3] = {origin[0] - center[0], origin[1] - center[1],
                          origin[2] - center[2]};
    const double b = dot3(oc, dir);
    const double c = dot3(oc, oc) - radius_m * radius_m;
    double t = 0.0;
    if (c <= 0.0) {
        // Origin inside (or exactly on) the sphere: hit here.
        t = 0.0;
    } else {
        const double disc = b * b - c;
        if (disc < 0.0) return false;  // ray misses the sphere
        t = -b - std::sqrt(disc);      // nearest intersection
        if (t < 0.0) return false;     // sphere entirely behind us
    }
    if (t > max_distance_m) return false;
    *distance_m = t;
    point[0] = origin[0] + t * dir[0];
    point[1] = origin[1] + t * dir[1];
    point[2] = origin[2] + t * dir[2];
    return true;
}

const char* ObjectPicker::event_name(PickEventKind kind) {
    switch (kind) {
        case PickEventKind::kHoverEnter: return "hover_enter";
        case PickEventKind::kHoverExit: return "hover_exit";
        case PickEventKind::kPress: return "press";
        case PickEventKind::kRelease: return "release";
        case PickEventKind::kClick: return "click";
        case PickEventKind::kContext: return "context";
        case PickEventKind::kDeselect: return "deselect";
    }
    return "unknown";
}

bool ObjectPicker::add_object(const PickableObject& object) {
    if (!valid_pickable_object(object)) {
        last_error_ = "invalid object";
        return false;
    }
    if (has_object(object.id)) {
        last_error_ = "duplicate object id";
        return false;
    }
    objects_.push_back(object);
    return true;
}

bool ObjectPicker::remove_object(const std::string& id) {
    for (std::size_t i = 0; i < objects_.size(); ++i) {
        if (objects_[i].id != id) continue;
        objects_.erase(objects_.begin() + static_cast<long>(i));
        // The object is gone: any hover / press / selection on it
        // is over. No events are emitted here — the next update()
        // reports the change (hover exit) against the new list.
        if (hover_.object_id == id) hover_ = PickHit{};
        if (pressed_ && pressed_object_ == id) {
            pressed_ = false;
            pressed_object_.clear();
            pressed_squeeze_ = false;
        }
        if (selected_id_ == id) selected_id_.clear();
        return true;
    }
    last_error_ = "object id not listed";
    return false;
}

void ObjectPicker::clear_objects() {
    objects_.clear();
    hover_ = PickHit{};
    selected_id_.clear();
    pressed_ = false;
    pressed_object_.clear();
    pressed_squeeze_ = false;
}

bool ObjectPicker::has_object(const std::string& id) const {
    for (const PickableObject& o : objects_) {
        if (o.id == id) return true;
    }
    return false;
}

bool ObjectPicker::nearest_hit(const double origin[3],
                               const double direction[3], PickHit* out) const {
    bool found = false;
    PickHit best{};
    for (const PickableObject& object : objects_) {
        double distance = 0.0;
        double point[3] = {0.0, 0.0, 0.0};
        if (!ray_sphere_hit(origin, direction, object.center,
                            object.radius_m, config_.max_distance_m,
                            &distance, point))
            continue;
        if (!found || distance < best.distance_m) {
            best.object_id = object.id;
            best.distance_m = distance;
            best.point[0] = point[0];
            best.point[1] = point[1];
            best.point[2] = point[2];
            found = true;
        }
    }
    if (found && out) *out = best;
    return found;
}

void ObjectPicker::advance(const PickHit* hit, bool have_ray,
                           bool trigger_down, bool squeeze_down) {
    events_.clear();
    const std::string hovered_id = hit ? hit->object_id : std::string();

    // Hover change: exit the old object, then enter the new one.
    // The first update only establishes the hover, silently.
    if (have_state_ && hovered_id != hover_.object_id) {
        if (!hover_.object_id.empty()) {
            events_.push_back(PickEvent{PickEventKind::kHoverExit,
                                        hover_.object_id, hover_.distance_m,
                                        {hover_.point[0], hover_.point[1],
                                         hover_.point[2]}});
        }
        if (hit) {
            events_.push_back(PickEvent{PickEventKind::kHoverEnter,
                                        hit->object_id, hit->distance_m,
                                        {hit->point[0], hit->point[1],
                                         hit->point[2]}});
        }
    }
    hover_ = hit ? *hit : PickHit{};

    // Trigger edges. The first update only establishes the state.
    const bool press_edge = have_state_ && trigger_down && !trigger_down_;
    const bool release_edge = have_state_ && !trigger_down && trigger_down_;
    if (press_edge) {
        if (hit) {
            pressed_ = true;
            pressed_object_ = hit->object_id;
            pressed_squeeze_ = squeeze_down;
            events_.push_back(PickEvent{PickEventKind::kPress,
                                        hit->object_id, hit->distance_m,
                                        {hit->point[0], hit->point[1],
                                         hit->point[2]}});
        } else if (have_ray && !selected_id_.empty()) {
            // Press on empty space deselects — but only when a ray
            // was supplied: with no ray we cannot say the press
            // landed on empty space.
            const std::string was = selected_id_;
            selected_id_.clear();
            events_.push_back(
                PickEvent{PickEventKind::kDeselect, was, 0.0, {0.0, 0.0, 0.0}});
        }
    }
    if (release_edge) {
        // A release always reports, even when the press never
        // landed on an object — the shell may need it to cancel a
        // drag. The object is the one under the ray now, or empty.
        events_.push_back(PickEvent{PickEventKind::kRelease, hovered_id,
                                    hit ? hit->distance_m : 0.0,
                                    {hit ? hit->point[0] : 0.0,
                                     hit ? hit->point[1] : 0.0,
                                     hit ? hit->point[2] : 0.0}});
        if (pressed_ && pressed_object_ == hovered_id &&
            !hovered_id.empty()) {
            if (pressed_squeeze_) {
                // Squeeze was held at the press: the object menu
                // (sit / pay / ...), not a touch.
                events_.push_back(PickEvent{PickEventKind::kContext,
                                            hovered_id, hit->distance_m,
                                            {hit->point[0], hit->point[1],
                                             hit->point[2]}});
            } else {
                events_.push_back(PickEvent{PickEventKind::kClick,
                                            hovered_id, hit->distance_m,
                                            {hit->point[0], hit->point[1],
                                             hit->point[2]}});
            }
            // A completed click / context selects the object.
            selected_id_ = hovered_id;
        }
        pressed_ = false;
        pressed_object_.clear();
        pressed_squeeze_ = false;
    }
    trigger_down_ = trigger_down;
    have_state_ = true;
}

bool ObjectPicker::update(const double origin[3], const double direction[3],
                          bool trigger_down, bool squeeze_down) {
    if (!valid_pick_config(config_)) {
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
    const double dir_len = std::sqrt(dot3(direction, direction));
    if (!(dir_len > 0.0)) {
        last_error_ = "zero-length ray direction";
        return false;
    }
    PickHit hit{};
    const bool found = nearest_hit(origin, direction, &hit);
    advance(found ? &hit : nullptr, true, trigger_down, squeeze_down);
    return true;
}

bool ObjectPicker::update_no_ray(bool trigger_down, bool squeeze_down) {
    if (!valid_pick_config(config_)) {
        last_error_ = "invalid config";
        return false;
    }
    // No ray: hover clears (an exit event if one was hovered) and
    // trigger edges are still tracked; a press with no hover records
    // nothing, so no click can be invented from an untracked hand.
    advance(nullptr, false, trigger_down, squeeze_down);
    return true;
}

}  // namespace lpoculus
