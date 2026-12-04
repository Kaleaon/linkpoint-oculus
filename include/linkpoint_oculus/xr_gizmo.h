// xr_gizmo.h — M5 prim transform gizmo (move / rotate / scale in VR).
//
// The second M5 chunk after picking (xr_pick.h): once a prim is
// selected, the Touch controllers move / rotate / scale it with a
// transform gizmo. This header is the half that IS provable on the
// Linux dev VM — the runtime-independent handle geometry + drag
// state machine:
//   * PrimTransform: a prim's position (metres, SL world, z-up),
//     rotation (quaternion [x, y, z, w]), and scale (metres per
//     axis; a 1 m cube at scale 2 is 2 m across). SL prims are at
//     most 64 m across, so a scale component lives in (0, 64].
//   * Handles, per mode, all in world space around the prim's
//     centre: translate has one axis handle per world axis (a
//     segment from the centre, grabbed within handle_radius_m)
//     plus a centre sphere (free move in the grab plane);
//     rotate has one ring per world axis (a circle of
//     ring_radius_m, grabbed within ring_tolerance_m of the
//     ring); scale has one sphere per world axis at the end of
//     the axis handle plus a centre sphere (uniform scale).
//     Gizmo axes are WORLD axes — the gizmo does not follow the
//     prim's own rotation, which is how the SL build gizmo
//     behaves for world-aligned edits.
//   * ray_segment_closest / ray_plane_hit / ray_ring_hit are the
//     pure geometry the handles are built from; ray_axis_handle_
//     hit and gizmo_handle_at pick the nearest handle under the
//     aim ray, or report none.
//   * TransformGizmo: per-frame gizmo state, mirroring
//     ObjectPicker (xr_pick.h). update() takes the aim ray and
//     the trigger state and emits this frame's events: hover
//     enter/exit when the hovered handle changes, grab on a
//     trigger press edge while hovering a handle, release when a
//     drag ends (trigger release edge while dragging, or the ray
//     vanishing mid-drag), and drag whenever a drag frame
//     actually moves the transform. A release edge with no drag
//     in progress emits nothing — the release is not a drag
//     event, it only ends one. update_no_ray() is the
//     honest path when the controller is untracked: the hover
//     clears, a drag in progress ends (the transform stays
//     where the drag left it — nothing is invented, nothing is
//     silently undone), and trigger edges are still tracked.
//     Drag math: translate along the grabbed axis from the
//     closest point on that axis line to the ray; free move in
//     the plane through the grab point facing the grab ray;
//     rotate about the grabbed axis from the signed angle
//     between the grab and current controller directions around
//     the centre; scale from the ratio of the current grab
//     distance along the axis to the grab distance (per-axis),
//     or from the ratio of the controller's distance from the
//     centre now to its distance at the grab (uniform — the ray
//     line passes through the centre at the grab, so a line-
//     distance ratio would collapse the prim when the hand held
//     still). Snapping is per mode and off at 0:
//     translate snaps the displacement along the axis (or each
//     component, for a free move) to translate_snap_m, rotation
//     snaps the total angle to angle_snap_deg, scale snaps the
//     resulting component to scale_snap.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: the Filament / Win32 leg that draws the gizmo and
// feeds the real aim ray is the Windows-gated next chunk, and
// applying the edited transform waits on the lp_* object-update
// surface in linkpoint-base, which does not exist yet (a
// follow-up, not a blocker). All of it is UNVERIFIED-ON-WINDOWS
// / UNVERIFIED-ON-HEADSET until a Windows + Rift run proves the
// real action reads. Coordinates follow the xr_math seam: SL
// world, z-up, metres.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

// --- One prim's transform ---------------------------------------------
struct PrimTransform {
    double position[3] = {0.0, 0.0, 0.0};
    double rotation[4] = {0.0, 0.0, 0.0, 1.0};  // identity quaternion
    double scale[3] = {1.0, 1.0, 1.0};
};

// Position finite, rotation finite with a non-zero norm, scale
// finite with every component in (0, 64].
bool valid_prim_transform(const PrimTransform& transform);

// The identity transform: origin, no rotation, unit scale.
PrimTransform identity_prim_transform();

// --- Gizmo tuning -----------------------------------------------------
struct GizmoConfig {
    double handle_length_m = 0.5;       // axis handle / scale sphere offset
    double handle_radius_m = 0.05;      // grab radius around an axis handle
    double ring_radius_m = 0.4;         // rotate-ring radius
    double ring_tolerance_m = 0.05;     // grab tolerance around a ring
    double scale_handle_radius_m = 0.06;
    double centre_radius_m = 0.1;       // centre sphere (free move / uniform)
    double max_distance_m = 10.0;       // handles past this are out of reach
    double translate_snap_m = 0.0;      // 0 = free
    double angle_snap_deg = 0.0;        // 0 = free
    double scale_snap = 0.0;            // 0 = free
    double min_scale = 0.01;
    double max_scale = 64.0;
};

// All lengths in (0, 1], snaps >= 0 (angle snap <= 360),
// max_distance_m in (0, 100], 0 < min_scale <= max_scale <= 64.
bool valid_gizmo_config(const GizmoConfig& cfg);

// --- Gizmo modes / handles --------------------------------------------
enum class GizmoMode : int32_t {
    kTranslate = 0,
    kRotate = 1,
    kScale = 2,
};

// kX / kY / kZ are world axes; kCentre is the centre sphere
// (free move in translate mode, uniform scale in scale mode);
// kNone means no handle.
enum class GizmoAxis : int32_t {
    kNone = -1,
    kX = 0,
    kY = 1,
    kZ = 2,
    kCentre = 3,
};

struct GizmoHandle {
    GizmoMode mode = GizmoMode::kTranslate;
    GizmoAxis axis = GizmoAxis::kNone;
    double distance_m = 0.0;  // ray distance to the handle hit
};

bool valid_gizmo_handle(const GizmoHandle& handle);

// --- Pure handle geometry ---------------------------------------------
// Closest approach between a ray (origin + t*direction, t >= 0)
// and a segment [a, b]: ray_t is the ray parameter of the closest
// ray point, seg_point the closest segment point. Refuses NULL /
// non-finite / zero-length args and a zero-length segment.
bool ray_segment_closest(const double origin[3], const double direction[3],
                         const double a[3], const double b[3],
                         double* ray_t, double seg_point[3]);

// Ray/plane hit: t >= 0 along the (normalised) ray, or false when
// the ray is parallel to the plane or the plane is behind the
// origin. The normal need not be unit length.
bool ray_plane_hit(const double origin[3], const double direction[3],
                   const double plane_point[3], const double plane_normal[3],
                   double* t);

// Ray/ring hit: the ray meets the ring's plane, and the hit point
// is within ring_tolerance_m of the ring circle (radius
// ring_radius_m around centre, in the plane perpendicular to
// axis). distance_m is the ray distance to the hit, point the
// world-space hit. A non-unit direction is normalised internally.
bool ray_ring_hit(const double origin[3], const double direction[3],
                  const double centre[3], const double axis[3],
                  double ring_radius_m, double ring_tolerance_m,
                  double max_distance_m, double* distance_m,
                  double point[3]);

// Ray/axis-handle hit: the closest approach between the ray and
// the segment from centre to centre + axis * handle_length_m is
// within handle_radius_m, and the ray distance is within
// max_distance_m. distance_m is the ray distance to the closest
// ray point, point that point.
bool ray_axis_handle_hit(const double origin[3], const double direction[3],
                         const double centre[3], const double axis[3],
                         double handle_length_m, double handle_radius_m,
                         double max_distance_m, double* distance_m,
                         double point[3]);

// Nearest handle of the given mode under the aim ray, or false
// when no handle is hit. Never touches any gizmo state.
bool gizmo_handle_at(const PrimTransform& transform, const GizmoConfig& cfg,
                     GizmoMode mode, const double origin[3],
                     const double direction[3], GizmoHandle* handle);

// --- Gizmo events -----------------------------------------------------
// One frame's events, in order: hover exit (old handle), hover
// enter (new handle), then grab / release / drag for the trigger
// edges and drag movement that frame. A drag event carries the
// transform after that frame's movement; a grab carries the
// transform at the grab; a release carries the transform as the
// drag left it.
enum class GizmoEventKind : int32_t {
    kHoverEnter = 0,
    kHoverExit = 1,
    kGrab = 2,
    kRelease = 3,
    kDrag = 4,
};

struct GizmoEvent {
    GizmoEventKind kind = GizmoEventKind::kHoverEnter;
    GizmoHandle handle{};
    PrimTransform transform{};
};

// --- Per-frame gizmo state --------------------------------------------
// Owns the prim transform under edit and the hover / trigger /
// drag state. update() is called once per frame with the aim ray
// and the trigger state; update_no_ray() is called instead when
// there is no aim ray (untracked controller). events() returns
// this frame's events after either call; hover() returns the
// current hovered handle (axis kNone when nothing is hovered);
// transform() returns the prim transform as the last drag left
// it; dragging() says whether a drag is in progress.
// set_transform() retargets the gizmo onto another prim (or the
// same prim's new transform from the grid): it cancels any drag
// in progress, silently — the transform stays where the drag
// left it — and clears the hover, which the next update
// re-establishes. cancel_drag() ends a drag the same way without
// retargeting. The first update establishes the trigger state
// without emitting a press/release edge, and establishes the
// hover without a hover enter — mirroring the input seam,
// UiPointer, and ObjectPicker.
class TransformGizmo {
public:
    explicit TransformGizmo(const GizmoConfig& config = GizmoConfig())
        : config_(config) {}

    void set_transform(const PrimTransform& transform);
    const PrimTransform& transform() const { return transform_; }
    void set_mode(GizmoMode mode) { mode_ = mode; }
    GizmoMode mode() const { return mode_; }

    // One frame with an aim ray. Refuses NULL / non-finite /
    // zero-length ray args, an invalid config, or an invalid
    // stored transform, and leaves the state alone.
    bool update(const double origin[3], const double direction[3],
                bool trigger_down);
    // One frame with no aim ray (untracked controller): hover
    // clears, a drag in progress ends with a release event, and
    // trigger edges are still tracked; no drag is invented.
    bool update_no_ray(bool trigger_down);
    // End a drag in progress, silently: the transform stays
    // where the drag left it.
    void cancel_drag();

    const std::vector<GizmoEvent>& events() const { return events_; }
    const GizmoHandle& hover() const { return hover_; }
    bool dragging() const { return dragging_; }
    const GizmoConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(GizmoEventKind kind);
    static const char* mode_name(GizmoMode mode);
    static const char* axis_name(GizmoAxis axis);

private:
    // Shared tail of update() / update_no_ray(): given the ray
    // (NULL when none was supplied), the handle under it (or
    // none), whether a ray was supplied at all, and the trigger
    // state, emit this frame's events and advance the hover /
    // trigger / drag state. When dragging and the ray is present,
    // the transform is recomputed from the current ray first; a
    // drag event is emitted only when the transform actually
    // moved. A press with no handle hovered emits nothing; a
    // release with no drag in progress emits nothing.
    void advance(const double origin[3], const double direction[3],
                 const GizmoHandle* handle, bool have_ray,
                 bool trigger_down);

    // Recompute the transform from the current ray while a drag
    // is in progress. Returns false (transform untouched) when
    // the ray is degenerate for this drag — e.g. it passes
    // through the rotation centre, or the scale grab distance was
    // ~0. The caller still emits no drag event in that case.
    bool drag_to(const double origin[3], const double direction[3]);

    GizmoConfig config_;
    std::string last_error_;
    std::vector<GizmoEvent> events_;

    PrimTransform transform_{};
    GizmoMode mode_ = GizmoMode::kTranslate;
    GizmoHandle hover_{};               // axis kNone when nothing hovered
    bool trigger_down_ = false;
    bool have_state_ = false;           // first update establishes hover +
                                        // trigger state without emitting edges
    bool dragging_ = false;
    GizmoHandle grabbed_{};             // handle the drag started on

    // Drag reference state, captured at the grab:
    PrimTransform grab_transform_{};    // transform at the grab
    double grab_point_[3] = {0.0, 0.0, 0.0};   // ray hit point at the grab
    double grab_axis_[3] = {0.0, 0.0, 0.0};    // grabbed world axis (unit)
    double grab_plane_[3] = {0.0, 0.0, 0.0};   // free-move / rotate plane normal
    double grab_ref_[3] = {0.0, 0.0, 0.0};     // rotate: unit ref direction
                                                // in the ring plane
    double grab_distance_ = 0.0;        // scale: grab distance along the
                                        // axis, or the controller's
                                        // distance from the centre
                                        // (uniform scale)
};

}  // namespace lpoculus
