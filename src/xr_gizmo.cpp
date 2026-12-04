// xr_gizmo.cpp — M5 prim transform gizmo (see xr_gizmo.h).
#include "linkpoint_oculus/xr_gizmo.h"

#include <cmath>

#include "linkpoint_oculus/xr_pick.h"

namespace lpoculus {

namespace {

double dot3(const double a[3], const double b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void sub3(const double a[3], const double b[3], double out[3]) {
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

void add3(const double a[3], const double b[3], double out[3]) {
    out[0] = a[0] + b[0];
    out[1] = a[1] + b[1];
    out[2] = a[2] + b[2];
}

void scale3(const double a[3], double s, double out[3]) {
    out[0] = a[0] * s;
    out[1] = a[1] * s;
    out[2] = a[2] * s;
}

void cross3(const double a[3], const double b[3], double out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

double length3(const double a[3]) { return std::sqrt(dot3(a, a)); }

// Unit axis vector for a world axis; kCentre / kNone have none.
bool axis_unit(GizmoAxis axis, double out[3]) {
    switch (axis) {
        case GizmoAxis::kX: out[0] = 1.0; out[1] = 0.0; out[2] = 0.0; return true;
        case GizmoAxis::kY: out[0] = 0.0; out[1] = 1.0; out[2] = 0.0; return true;
        case GizmoAxis::kZ: out[0] = 0.0; out[1] = 0.0; out[2] = 1.0; return true;
        default: return false;
    }
}

// Snap a value to the step (0 = free). std::round rounds half away
// from zero, so negative displacements snap symmetrically.
double snap_value(double value, double step) {
    if (!(step > 0.0)) return value;
    return std::round(value / step) * step;
}

// Quaternion from a unit axis + angle (radians).
void quat_from_axis_angle(const double axis[3], double angle, double out[4]) {
    const double half = 0.5 * angle;
    const double s = std::sin(half);
    out[0] = axis[0] * s;
    out[1] = axis[1] * s;
    out[2] = axis[2] * s;
    out[3] = std::cos(half);
}

// Hamilton product a * b (apply b first, then a).
void quat_multiply(const double a[4], const double b[4], double out[4]) {
    out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

bool quat_normalize(const double q[4], double out[4]) {
    const double n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] +
                               q[3] * q[3]);
    if (!(n > 0.0) || !std::isfinite(n)) return false;
    for (int i = 0; i < 4; ++i) out[i] = q[i] / n;
    return true;
}

// Two quaternions are the same rotation when they are equal up to
// sign (q and -q rotate identically).
bool quat_same_rotation(const double a[4], const double b[4], double eps) {
    double same = 0.0, flipped = 0.0;
    for (int i = 0; i < 4; ++i) {
        same = std::fmax(same, std::fabs(a[i] - b[i]));
        flipped = std::fmax(flipped, std::fabs(a[i] + b[i]));
    }
    return same < eps || flipped < eps;
}

bool transform_same(const PrimTransform& a, const PrimTransform& b,
                    double eps) {
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(a.position[i] - b.position[i]) >= eps) return false;
        if (std::fabs(a.scale[i] - b.scale[i]) >= eps) return false;
    }
    return quat_same_rotation(a.rotation, b.rotation, eps);
}

}  // namespace

bool valid_prim_transform(const PrimTransform& transform) {
    if (!finite3(transform.position) || !finite3(transform.scale))
        return false;
    if (!std::isfinite(transform.rotation[0]) ||
        !std::isfinite(transform.rotation[1]) ||
        !std::isfinite(transform.rotation[2]) ||
        !std::isfinite(transform.rotation[3]))
        return false;
    const double n = std::sqrt(transform.rotation[0] * transform.rotation[0] +
                               transform.rotation[1] * transform.rotation[1] +
                               transform.rotation[2] * transform.rotation[2] +
                               transform.rotation[3] * transform.rotation[3]);
    if (!(n > 0.0)) return false;
    for (int i = 0; i < 3; ++i) {
        if (!(transform.scale[i] > 0.0) || transform.scale[i] > 64.0)
            return false;
    }
    return true;
}

PrimTransform identity_prim_transform() { return PrimTransform{}; }

bool valid_gizmo_config(const GizmoConfig& cfg) {
    if (!std::isfinite(cfg.handle_length_m) || cfg.handle_length_m <= 0.0 ||
        cfg.handle_length_m > 1.0)
        return false;
    if (!std::isfinite(cfg.handle_radius_m) || cfg.handle_radius_m <= 0.0 ||
        cfg.handle_radius_m > 1.0)
        return false;
    if (!std::isfinite(cfg.ring_radius_m) || cfg.ring_radius_m <= 0.0 ||
        cfg.ring_radius_m > 1.0)
        return false;
    if (!std::isfinite(cfg.ring_tolerance_m) || cfg.ring_tolerance_m <= 0.0 ||
        cfg.ring_tolerance_m > 1.0)
        return false;
    if (!std::isfinite(cfg.scale_handle_radius_m) ||
        cfg.scale_handle_radius_m <= 0.0 || cfg.scale_handle_radius_m > 1.0)
        return false;
    if (!std::isfinite(cfg.centre_radius_m) || cfg.centre_radius_m <= 0.0 ||
        cfg.centre_radius_m > 1.0)
        return false;
    if (!std::isfinite(cfg.max_distance_m) || cfg.max_distance_m <= 0.0 ||
        cfg.max_distance_m > 100.0)
        return false;
    if (!std::isfinite(cfg.translate_snap_m) || cfg.translate_snap_m < 0.0 ||
        cfg.translate_snap_m > 100.0)
        return false;
    if (!std::isfinite(cfg.angle_snap_deg) || cfg.angle_snap_deg < 0.0 ||
        cfg.angle_snap_deg > 360.0)
        return false;
    if (!std::isfinite(cfg.scale_snap) || cfg.scale_snap < 0.0 ||
        cfg.scale_snap > 64.0)
        return false;
    if (!std::isfinite(cfg.min_scale) || cfg.min_scale <= 0.0 ||
        cfg.min_scale > 1.0)
        return false;
    if (!std::isfinite(cfg.max_scale) || cfg.max_scale < cfg.min_scale ||
        cfg.max_scale > 64.0)
        return false;
    return true;
}

bool valid_gizmo_handle(const GizmoHandle& handle) {
    if (handle.axis == GizmoAxis::kNone) return false;
    if (handle.mode != GizmoMode::kTranslate &&
        handle.mode != GizmoMode::kRotate && handle.mode != GizmoMode::kScale)
        return false;
    if (!std::isfinite(handle.distance_m) || handle.distance_m < 0.0)
        return false;
    return true;
}

bool ray_segment_closest(const double origin[3], const double direction[3],
                         const double a[3], const double b[3],
                         double* ray_t, double seg_point[3]) {
    if (!origin || !direction || !a || !b || !ray_t || !seg_point)
        return false;
    if (!finite3(origin) || !finite3(direction) || !finite3(a) || !finite3(b))
        return false;
    const double dir_len = length3(direction);
    if (!(dir_len > 0.0)) return false;
    const double u[3] = {direction[0] / dir_len, direction[1] / dir_len,
                         direction[2] / dir_len};
    double v[3];
    sub3(b, a, v);
    const double vv = dot3(v, v);
    if (!(vv > 0.0)) return false;  // zero-length segment
    double w0[3];
    sub3(origin, a, w0);
    // Minimise |w0 + t*u - s*v|^2 over t >= 0, s in [0, 1]:
    //   t = s*(u.v) - u.w0,  s*(|v|^2 - (u.v)^2) = v.w0 - (u.w0)(u.v).
    const double uv = dot3(u, v);
    const double uw = dot3(u, w0);
    const double vw = dot3(v, w0);
    const double denom = vv - uv * uv;
    double s = 0.0, t = 0.0;
    if (denom <= 1e-12) {
        // Ray parallel to the segment: the distance is constant
        // along the line, so take the segment point nearest the
        // origin and the ray point nearest that.
        s = vw / vv;
        if (s < 0.0) s = 0.0;
        if (s > 1.0) s = 1.0;
        double closest[3];
        scale3(v, s, closest);
        add3(a, closest, closest);
        double to_closest[3];
        sub3(closest, origin, to_closest);
        t = dot3(u, to_closest);
        if (t < 0.0) t = 0.0;
    } else {
        s = (vw - uw * uv) / denom;
        if (s < 0.0) s = 0.0;
        if (s > 1.0) s = 1.0;
        t = s * uv - uw;
        if (t < 0.0) {
            // Ray origin is the closest ray point: re-solve s
            // against t = 0 and clamp.
            t = 0.0;
            s = vw / vv;
            if (s < 0.0) s = 0.0;
            if (s > 1.0) s = 1.0;
        }
    }
    *ray_t = t;
    double sv[3];
    scale3(v, s, sv);
    add3(a, sv, seg_point);
    return true;
}

bool ray_plane_hit(const double origin[3], const double direction[3],
                   const double plane_point[3], const double plane_normal[3],
                   double* t) {
    if (!origin || !direction || !plane_point || !plane_normal || !t)
        return false;
    if (!finite3(origin) || !finite3(direction) || !finite3(plane_point) ||
        !finite3(plane_normal))
        return false;
    const double dir_len = length3(direction);
    if (!(dir_len > 0.0)) return false;
    const double denom = dot3(direction, plane_normal) / dir_len;
    if (std::fabs(denom) < 1e-12) return false;  // parallel to the plane
    double to_plane[3];
    sub3(plane_point, origin, to_plane);
    const double hit_t = dot3(to_plane, plane_normal) / denom;
    if (hit_t < 0.0) return false;
    *t = hit_t;
    return true;
}

bool ray_ring_hit(const double origin[3], const double direction[3],
                  const double centre[3], const double axis[3],
                  double ring_radius_m, double ring_tolerance_m,
                  double max_distance_m, double* distance_m,
                  double point[3]) {
    if (!origin || !direction || !centre || !axis || !distance_m || !point)
        return false;
    if (!finite3(origin) || !finite3(direction) || !finite3(centre) ||
        !finite3(axis))
        return false;
    if (!std::isfinite(ring_radius_m) || ring_radius_m <= 0.0 ||
        ring_radius_m > 1.0)
        return false;
    if (!std::isfinite(ring_tolerance_m) || ring_tolerance_m <= 0.0 ||
        ring_tolerance_m > 1.0)
        return false;
    if (!std::isfinite(max_distance_m) || max_distance_m <= 0.0 ||
        max_distance_m > 100.0)
        return false;
    const double axis_len = length3(axis);
    if (!(axis_len > 0.0)) return false;
    const double unit_axis[3] = {axis[0] / axis_len, axis[1] / axis_len,
                                 axis[2] / axis_len};
    double t = 0.0;
    if (!ray_plane_hit(origin, direction, centre, unit_axis, &t))
        return false;
    if (t > max_distance_m) return false;
    const double dir_len = length3(direction);
    const double dir[3] = {direction[0] / dir_len, direction[1] / dir_len,
                           direction[2] / dir_len};
    double hit[3];
    scale3(dir, t, hit);
    add3(origin, hit, hit);
    double radial[3];
    sub3(hit, centre, radial);
    const double along = dot3(radial, unit_axis);
    double axial[3];
    scale3(unit_axis, along, axial);
    sub3(radial, axial, radial);
    const double radial_len = length3(radial);
    if (std::fabs(radial_len - ring_radius_m) > ring_tolerance_m)
        return false;
    *distance_m = t;
    point[0] = hit[0];
    point[1] = hit[1];
    point[2] = hit[2];
    return true;
}

bool ray_axis_handle_hit(const double origin[3], const double direction[3],
                         const double centre[3], const double axis[3],
                         double handle_length_m, double handle_radius_m,
                         double max_distance_m, double* distance_m,
                         double point[3]) {
    if (!origin || !direction || !centre || !axis || !distance_m || !point)
        return false;
    if (!finite3(origin) || !finite3(direction) || !finite3(centre) ||
        !finite3(axis))
        return false;
    if (!std::isfinite(handle_length_m) || handle_length_m <= 0.0 ||
        handle_length_m > 1.0)
        return false;
    if (!std::isfinite(handle_radius_m) || handle_radius_m <= 0.0 ||
        handle_radius_m > 1.0)
        return false;
    if (!std::isfinite(max_distance_m) || max_distance_m <= 0.0 ||
        max_distance_m > 100.0)
        return false;
    const double axis_len = length3(axis);
    if (!(axis_len > 0.0)) return false;
    const double unit_axis[3] = {axis[0] / axis_len, axis[1] / axis_len,
                                 axis[2] / axis_len};
    double end[3];
    scale3(unit_axis, handle_length_m, end);
    add3(centre, end, end);
    double ray_t = 0.0;
    double seg_point[3] = {0.0, 0.0, 0.0};
    if (!ray_segment_closest(origin, direction, centre, end, &ray_t,
                             seg_point))
        return false;
    if (ray_t > max_distance_m) return false;
    const double dir_len = length3(direction);
    const double dir[3] = {direction[0] / dir_len, direction[1] / dir_len,
                           direction[2] / dir_len};
    double ray_point[3];
    scale3(dir, ray_t, ray_point);
    add3(origin, ray_point, ray_point);
    double gap[3];
    sub3(ray_point, seg_point, gap);
    if (length3(gap) > handle_radius_m) return false;
    *distance_m = ray_t;
    point[0] = ray_point[0];
    point[1] = ray_point[1];
    point[2] = ray_point[2];
    return true;
}

bool gizmo_handle_at(const PrimTransform& transform, const GizmoConfig& cfg,
                     GizmoMode mode, const double origin[3],
                     const double direction[3], GizmoHandle* handle) {
    if (!handle) return false;
    if (!valid_prim_transform(transform) || !valid_gizmo_config(cfg))
        return false;
    if (!origin || !direction) return false;
    if (!finite3(origin) || !finite3(direction)) return false;
    if (!(length3(direction) > 0.0)) return false;
    if (mode != GizmoMode::kTranslate && mode != GizmoMode::kRotate &&
        mode != GizmoMode::kScale)
        return false;

    bool found = false;
    GizmoHandle best{};
    best.mode = mode;
    // A strictly-less comparison keeps the earliest handle on a
    // tie, so axes win over the centre sphere at the same distance.
    auto consider = [&](GizmoAxis axis, double distance) {
        if (!found || distance < best.distance_m) {
            best.axis = axis;
            best.distance_m = distance;
            found = true;
        }
    };

    const double centre[3] = {transform.position[0], transform.position[1],
                              transform.position[2]};
    const GizmoAxis kAxes[3] = {GizmoAxis::kX, GizmoAxis::kY, GizmoAxis::kZ};
    for (int i = 0; i < 3; ++i) {
        double axis_vec[3] = {0.0, 0.0, 0.0};
        axis_unit(kAxes[i], axis_vec);
        double distance = 0.0;
        double point[3] = {0.0, 0.0, 0.0};
        if (mode == GizmoMode::kTranslate) {
            if (ray_axis_handle_hit(origin, direction, centre, axis_vec,
                                    cfg.handle_length_m, cfg.handle_radius_m,
                                    cfg.max_distance_m, &distance, point))
                consider(kAxes[i], distance);
        } else if (mode == GizmoMode::kRotate) {
            if (ray_ring_hit(origin, direction, centre, axis_vec,
                             cfg.ring_radius_m, cfg.ring_tolerance_m,
                             cfg.max_distance_m, &distance, point))
                consider(kAxes[i], distance);
        } else {  // kScale: a sphere at the end of each axis handle
            double sphere_centre[3];
            scale3(axis_vec, cfg.handle_length_m, sphere_centre);
            add3(centre, sphere_centre, sphere_centre);
            if (ray_sphere_hit(origin, direction, sphere_centre,
                               cfg.scale_handle_radius_m, cfg.max_distance_m,
                               &distance, point))
                consider(kAxes[i], distance);
        }
    }
    // The centre sphere: free move in translate mode, uniform
    // scale in scale mode, nothing in rotate mode.
    if (mode == GizmoMode::kTranslate || mode == GizmoMode::kScale) {
        double distance = 0.0;
        double point[3] = {0.0, 0.0, 0.0};
        if (ray_sphere_hit(origin, direction, centre, cfg.centre_radius_m,
                           cfg.max_distance_m, &distance, point))
            consider(GizmoAxis::kCentre, distance);
    }
    if (found) *handle = best;
    return found;
}

const char* TransformGizmo::event_name(GizmoEventKind kind) {
    switch (kind) {
        case GizmoEventKind::kHoverEnter: return "hover_enter";
        case GizmoEventKind::kHoverExit: return "hover_exit";
        case GizmoEventKind::kGrab: return "grab";
        case GizmoEventKind::kRelease: return "release";
        case GizmoEventKind::kDrag: return "drag";
    }
    return "unknown";
}

const char* TransformGizmo::mode_name(GizmoMode mode) {
    switch (mode) {
        case GizmoMode::kTranslate: return "translate";
        case GizmoMode::kRotate: return "rotate";
        case GizmoMode::kScale: return "scale";
    }
    return "unknown";
}

const char* TransformGizmo::axis_name(GizmoAxis axis) {
    switch (axis) {
        case GizmoAxis::kNone: return "none";
        case GizmoAxis::kX: return "x";
        case GizmoAxis::kY: return "y";
        case GizmoAxis::kZ: return "z";
        case GizmoAxis::kCentre: return "centre";
    }
    return "unknown";
}

void TransformGizmo::set_transform(const PrimTransform& transform) {
    if (!valid_prim_transform(transform)) {
        last_error_ = "invalid transform";
        return;
    }
    transform_ = transform;
    // Retargeting cancels any drag in progress, silently — the
    // transform stays where the drag left it — and clears the
    // hover, which the next update re-establishes.
    dragging_ = false;
    hover_ = GizmoHandle{};
}

void TransformGizmo::cancel_drag() { dragging_ = false; }

bool TransformGizmo::drag_to(const double origin[3],
                             const double direction[3]) {
    if (!dragging_ || !origin || !direction) return false;
    if (!finite3(origin) || !finite3(direction)) return false;
    const double dir_len = length3(direction);
    if (!(dir_len > 0.0)) return false;
    const double dir[3] = {direction[0] / dir_len, direction[1] / dir_len,
                           direction[2] / dir_len};
    const double centre[3] = {grab_transform_.position[0],
                              grab_transform_.position[1],
                              grab_transform_.position[2]};
    PrimTransform next = transform_;

    if (grabbed_.mode == GizmoMode::kTranslate &&
        grabbed_.axis != GizmoAxis::kCentre) {
        // Move along the grabbed world axis: the axis line is
        // anchored at the grab centre, so the drag cannot chase
        // itself as the prim moves. A long segment stands in for
        // the infinite line — the reach is capped at
        // max_distance_m, far inside the segment.
        double a[3], b[3];
        scale3(grab_axis_, 50.0, a);
        sub3(centre, a, a);
        scale3(grab_axis_, 50.0, b);
        add3(centre, b, b);
        double ray_t = 0.0;
        double seg_point[3] = {0.0, 0.0, 0.0};
        if (!ray_segment_closest(origin, dir, a, b, &ray_t, seg_point))
            return false;
        double delta_vec[3];
        sub3(seg_point, grab_point_, delta_vec);
        const double delta = snap_value(dot3(delta_vec, grab_axis_),
                                        config_.translate_snap_m);
        double move[3];
        scale3(grab_axis_, delta, move);
        add3(grab_transform_.position, move, next.position);
    } else if (grabbed_.mode == GizmoMode::kTranslate) {
        // Free move in the plane through the grab point, facing
        // the grab ray.
        double t = 0.0;
        if (!ray_plane_hit(origin, dir, grab_point_, grab_plane_, &t))
            return false;
        double hit[3];
        scale3(dir, t, hit);
        add3(origin, hit, hit);
        double delta[3];
        sub3(hit, grab_point_, delta);
        for (int i = 0; i < 3; ++i) {
            delta[i] = snap_value(delta[i], config_.translate_snap_m);
            next.position[i] = grab_transform_.position[i] + delta[i];
        }
    } else if (grabbed_.mode == GizmoMode::kRotate) {
        // Rotate about the grabbed world axis: the signed angle
        // between the grab direction and the current direction
        // around the centre, measured in the ring plane.
        double t = 0.0;
        if (!ray_plane_hit(origin, dir, centre, grab_axis_, &t))
            return false;
        double hit[3];
        scale3(dir, t, hit);
        add3(origin, hit, hit);
        double cur[3];
        sub3(hit, centre, cur);
        const double along = dot3(cur, grab_axis_);
        double axial[3];
        scale3(grab_axis_, along, axial);
        sub3(cur, axial, cur);
        if (!(length3(cur) > 1e-9) || !(length3(grab_ref_) > 1e-9))
            return false;  // ray through the centre: no angle to read
        double cur_unit[3];
        scale3(cur, 1.0 / length3(cur), cur_unit);
        double cross[3];
        cross3(grab_ref_, cur_unit, cross);
        double angle = std::atan2(dot3(cross, grab_axis_),
                                  dot3(grab_ref_, cur_unit));
        if (config_.angle_snap_deg > 0.0) {
            constexpr double kPi = 3.14159265358979323846;
            angle = snap_value(angle * 180.0 / kPi, config_.angle_snap_deg) *
                    kPi / 180.0;
        }
        double delta_q[4];
        quat_from_axis_angle(grab_axis_, angle, delta_q);
        double rotated[4];
        quat_multiply(delta_q, grab_transform_.rotation, rotated);
        if (!quat_normalize(rotated, next.rotation)) return false;
    } else {  // kScale
        double factor = 0.0;
        if (grabbed_.axis != GizmoAxis::kCentre) {
            // Scale along one axis: the ratio of the current grab
            // distance along the axis line to the grab distance.
            if (!(std::fabs(grab_distance_) > 1e-6)) return false;
            double a[3], b[3];
            scale3(grab_axis_, 50.0, a);
            sub3(centre, a, a);
            scale3(grab_axis_, 50.0, b);
            add3(centre, b, b);
            double ray_t = 0.0;
            double seg_point[3] = {0.0, 0.0, 0.0};
            if (!ray_segment_closest(origin, dir, a, b, &ray_t, seg_point))
                return false;
            double along_vec[3];
            sub3(seg_point, centre, along_vec);
            const double d1 = dot3(along_vec, grab_axis_);
            factor = d1 / grab_distance_;
        } else {
            // Uniform scale: the ratio of the controller's
            // distance from the centre now to its distance at the
            // grab. The distance is measured from the ray origin
            // (the controller), not from the ray line — the ray
            // line passes through the centre at the grab, so a
            // line-distance ratio would collapse the prim to its
            // minimum the moment the hand held still.
            if (!(grab_distance_ > 1e-6)) return false;
            double to_origin[3];
            sub3(origin, centre, to_origin);
            factor = length3(to_origin) / grab_distance_;
        }
        if (!std::isfinite(factor)) return false;
        if (factor < 0.001) factor = 0.001;  // SL scale never goes negative
        const int axis_index = grabbed_.axis == GizmoAxis::kCentre
                                   ? -1
                                   : static_cast<int>(grabbed_.axis);
        for (int i = 0; i < 3; ++i) {
            if (axis_index >= 0 && i != axis_index) continue;
            double scaled = grab_transform_.scale[i] * factor;
            scaled = snap_value(scaled, config_.scale_snap);
            if (scaled < config_.min_scale) scaled = config_.min_scale;
            if (scaled > config_.max_scale) scaled = config_.max_scale;
            next.scale[i] = scaled;
        }
    }

    if (!valid_prim_transform(next)) return false;
    if (transform_same(transform_, next, 1e-12)) return false;
    transform_ = next;
    return true;
}

void TransformGizmo::advance(const double origin[3],
                             const double direction[3],
                             const GizmoHandle* handle, bool have_ray,
                             bool trigger_down) {
    events_.clear();
    // While dragging, the hover stays on the grabbed handle even
    // as the ray moves off it.
    const GizmoHandle hovered =
        dragging_ ? grabbed_ : (handle ? *handle : GizmoHandle{});

    // While dragging with a ray, the drag moves first: the release
    // that follows this frame carries the final transform.
    if (dragging_ && have_ray && trigger_down && origin && direction) {
        if (drag_to(origin, direction)) {
            events_.push_back(GizmoEvent{GizmoEventKind::kDrag, grabbed_,
                                         transform_});
        }
    }

    // Hover change: exit the old handle, then enter the new one.
    // The first update only establishes the hover, silently.
    if (have_state_ && (hovered.axis != hover_.axis ||
                        hovered.mode != hover_.mode)) {
        if (hover_.axis != GizmoAxis::kNone) {
            events_.push_back(GizmoEvent{GizmoEventKind::kHoverExit, hover_,
                                         transform_});
        }
        if (hovered.axis != GizmoAxis::kNone) {
            events_.push_back(GizmoEvent{GizmoEventKind::kHoverEnter, hovered,
                                         transform_});
        }
    }
    hover_ = hovered;

    // Trigger edges. The first update only establishes the state.
    const bool press_edge = have_state_ && trigger_down && !trigger_down_;
    const bool release_edge = have_state_ && !trigger_down && trigger_down_;
    if (press_edge) {
        if (have_ray && hovered.axis != GizmoAxis::kNone && !dragging_ &&
            origin && direction) {
            // Capture the drag reference state from the grab ray.
            dragging_ = true;
            grabbed_ = hovered;
            grab_transform_ = transform_;
            grab_distance_ = 0.0;
            grab_point_[0] = grab_point_[1] = grab_point_[2] = 0.0;
            grab_axis_[0] = grab_axis_[1] = grab_axis_[2] = 0.0;
            grab_plane_[0] = grab_plane_[1] = grab_plane_[2] = 0.0;
            grab_ref_[0] = grab_ref_[1] = grab_ref_[2] = 0.0;
            const double centre[3] = {transform_.position[0],
                                      transform_.position[1],
                                      transform_.position[2]};
            const double dir_len = length3(direction);
            const double dir[3] = {direction[0] / dir_len,
                                   direction[1] / dir_len,
                                   direction[2] / dir_len};
            bool captured = false;
            if (grabbed_.mode == GizmoMode::kTranslate &&
                grabbed_.axis != GizmoAxis::kCentre) {
                axis_unit(grabbed_.axis, grab_axis_);
                double a[3], b[3];
                scale3(grab_axis_, 50.0, a);
                sub3(centre, a, a);
                scale3(grab_axis_, 50.0, b);
                add3(centre, b, b);
                double ray_t = 0.0;
                captured = ray_segment_closest(origin, dir, a, b, &ray_t,
                                               grab_point_);
            } else if (grabbed_.mode == GizmoMode::kTranslate) {
                double distance = 0.0;
                captured = ray_sphere_hit(origin, dir, centre,
                                          config_.centre_radius_m,
                                          config_.max_distance_m, &distance,
                                          grab_point_);
                grab_plane_[0] = dir[0];
                grab_plane_[1] = dir[1];
                grab_plane_[2] = dir[2];
            } else if (grabbed_.mode == GizmoMode::kRotate) {
                axis_unit(grabbed_.axis, grab_axis_);
                double distance = 0.0;
                captured = ray_ring_hit(origin, dir, centre, grab_axis_,
                                        config_.ring_radius_m,
                                        config_.ring_tolerance_m,
                                        config_.max_distance_m, &distance,
                                        grab_point_);
                if (captured) {
                    double ref[3];
                    sub3(grab_point_, centre, ref);
                    const double along = dot3(ref, grab_axis_);
                    double axial[3];
                    scale3(grab_axis_, along, axial);
                    sub3(ref, axial, ref);
                    const double ref_len = length3(ref);
                    if (ref_len > 1e-9) {
                        scale3(ref, 1.0 / ref_len, grab_ref_);
                    } else {
                        captured = false;
                    }
                }
                grab_plane_[0] = grab_axis_[0];
                grab_plane_[1] = grab_axis_[1];
                grab_plane_[2] = grab_axis_[2];
            } else {  // kScale
                if (grabbed_.axis != GizmoAxis::kCentre) {
                    axis_unit(grabbed_.axis, grab_axis_);
                    double sphere_centre[3];
                    scale3(grab_axis_, config_.handle_length_m,
                           sphere_centre);
                    add3(centre, sphere_centre, sphere_centre);
                    double distance = 0.0;
                    captured = ray_sphere_hit(
                        origin, dir, sphere_centre,
                        config_.scale_handle_radius_m, config_.max_distance_m,
                        &distance, grab_point_);
                    if (captured) {
                        double along_vec[3];
                        sub3(grab_point_, centre, along_vec);
                        grab_distance_ = dot3(along_vec, grab_axis_);
                    }
                } else {
                    // Uniform scale: the reference is the
                    // controller's distance from the centre at the
                    // grab (the ray origin), not the sphere hit
                    // point — the hit point sits on the sphere
                    // surface, and the drag measures the hand's
                    // distance from the centre, so the two must
                    // agree or holding still would rescale.
                    double distance = 0.0;
                    captured = ray_sphere_hit(origin, dir, centre,
                                              config_.centre_radius_m,
                                              config_.max_distance_m,
                                              &distance, grab_point_);
                    if (captured) {
                        double gap[3];
                        sub3(origin, centre, gap);
                        grab_distance_ = length3(gap);
                        if (!(grab_distance_ > 1e-6)) captured = false;
                    }
                }
            }
            if (!captured) {
                // The handle was under the ray a moment ago; if the
                // reference cannot be captured, do not start a
                // drag on garbage — stay idle.
                dragging_ = false;
            } else {
                events_.push_back(GizmoEvent{GizmoEventKind::kGrab, grabbed_,
                                             transform_});
            }
        }
        // A press with no handle hovered emits nothing — selection
        // is the picker's job, not the gizmo's.
    }
    if (release_edge && dragging_) {
        // The drag ends here; the transform stays where the drag
        // left it. A release with no drag in progress is silent.
        dragging_ = false;
        events_.push_back(GizmoEvent{GizmoEventKind::kRelease, grabbed_,
                                     transform_});
    }
    if (!have_ray && dragging_) {
        // The controller went untracked mid-drag: the drag ends
        // with a release event, the transform stays where the drag
        // left it, and nothing is invented to continue it.
        dragging_ = false;
        events_.push_back(GizmoEvent{GizmoEventKind::kRelease, grabbed_,
                                     transform_});
    }
    trigger_down_ = trigger_down;
    have_state_ = true;
}

bool TransformGizmo::update(const double origin[3],
                            const double direction[3], bool trigger_down) {
    if (!valid_gizmo_config(config_)) {
        last_error_ = "invalid config";
        return false;
    }
    if (!valid_prim_transform(transform_)) {
        last_error_ = "invalid transform";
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
    if (!(length3(direction) > 0.0)) {
        last_error_ = "zero-length ray direction";
        return false;
    }
    GizmoHandle handle{};
    const bool found =
        gizmo_handle_at(transform_, config_, mode_, origin, direction,
                        &handle);
    advance(origin, direction, found ? &handle : nullptr, true, trigger_down);
    return true;
}

bool TransformGizmo::update_no_ray(bool trigger_down) {
    if (!valid_gizmo_config(config_)) {
        last_error_ = "invalid config";
        return false;
    }
    if (!valid_prim_transform(transform_)) {
        last_error_ = "invalid transform";
        return false;
    }
    // No ray: hover clears (an exit event if one was hovered), a
    // drag in progress ends with a release event, and trigger
    // edges are still tracked; no drag is ever invented from an
    // untracked hand.
    advance(nullptr, nullptr, nullptr, false, trigger_down);
    return true;
}

}  // namespace lpoculus
