# M5 prim transform gizmo — move / rotate / scale in VR (Dec 3, 2026)

The second M5 chunk after picking (M5-PICK.md): once a prim is
selected, the Touch controllers move / rotate / scale it with a
transform gizmo. Logic half only — nothing here calls OpenXR,
nothing renders, nothing talks to the grid.

## What landed

- `include/linkpoint_oculus/xr_gizmo.h` + `src/xr_gizmo.cpp`:
  - `PrimTransform`: a prim's position (metres, SL world, z-up),
    rotation (quaternion [x, y, z, w]), and scale (metres per
    axis). Scale components live in (0, 64]: SL prims are at most
    64 m across, so a larger scale is garbage, not a prim.
  - Handles, per mode, all in world space around the prim's
    centre — the gizmo does not follow the prim's own rotation,
    which is how the SL build gizmo behaves for world-aligned
    edits:
    - **translate**: one axis handle per world axis (a segment
      from the centre, `handle_length_m` long, grabbed within
      `handle_radius_m`) plus a centre sphere (free move in the
      plane through the grab point, facing the grab ray).
    - **rotate**: one ring per world axis (radius
      `ring_radius_m`, grabbed within `ring_tolerance_m` of the
      ring).
    - **scale**: one sphere per world axis at the end of the
      axis handle plus a centre sphere (uniform scale).
    - Nearest handle wins; axes win ties over the centre sphere.
  - `ray_segment_closest` / `ray_plane_hit` / `ray_ring_hit` /
    `ray_axis_handle_hit`: the pure geometry the handles are
    built from. Non-unit directions are normalised internally,
    so distances are always in metres.
  - `TransformGizmo`: per-frame gizmo state, mirroring
    `ObjectPicker` (xr_pick.h). `update()` takes the aim ray
    plus the trigger state and emits this frame's events, in
    order: hover exit (old handle), hover enter (new handle),
    then grab / release / drag.
    - **grab** — a trigger press edge while hovering a handle.
      The drag reference is captured from the grab ray: the
      axis line and grab point for a translate drag, the ring
      plane and reference direction for a rotate drag, the
      grab distance along the axis (per-axis scale) or the
      controller's distance from the centre (uniform scale).
    - **drag** — emitted only when a drag frame actually moves
      the transform, carrying the transform after that frame's
      movement. The drag is relative to the grab transform, not
      incremental, so it cannot drift: moving the ray back to
      the grab point returns the prim exactly.
    - **translate** moves along the grabbed world axis (the
      axis line is anchored at the grab centre, so the drag
      cannot chase itself) or freely in the grab plane.
    - **rotate** turns about the grabbed world axis by the
      signed angle between the grab and current controller
      directions around the centre, applied in world space.
    - **scale** multiplies by the ratio of the current grab
      distance along the axis to the grab distance (per-axis),
      or by the ratio of the controller's distance from the
      centre now to its distance at the grab (uniform). The
      uniform measure uses the ray origin — the ray line
      passes through the centre at the grab, so a line-distance
      ratio would collapse the prim to its minimum the moment
      the hand held still; the origin-distance ratio is 1.0 at
      the grab by construction, and a hold-still frame is
      pinned by a harness check.
    - **snapping** is per mode and off at 0: translate snaps
      the displacement to `translate_snap_m`, rotation snaps
      the total angle to `angle_snap_deg`, scale snaps the
      resulting component to `scale_snap`. Snapping the total,
      not the increment, means repeated drags never drift off
      the grid.
    - **release** — a trigger release edge while dragging, or
      the ray vanishing mid-drag (`update_no_ray`). The
      transform stays where the drag left it — nothing is
      invented to continue it, and nothing is silently undone.
      A release with no drag in progress is silent.
    - `update_no_ray()` is the honest path for an untracked
      controller: hover clears, a drag in progress ends with a
      release event, trigger edges are still tracked, and no
      drag is ever invented.
    - The first update establishes hover + trigger state
      silently (no hover enter, no press edge) — mirroring the
      input seam.
    - `set_transform()` retargets the gizmo onto another prim
      (or the same prim's new transform from the grid): it
      cancels any drag in progress, silently — the transform
      stays where the drag left it — and clears the hover,
      which the next update re-establishes. An invalid
      transform is refused and the old one kept.
  - `GizmoConfig`: handle / ring / sphere sizes, `max_distance_m`
    (default 10 m), the three snap steps (all 0 = free), and the
    scale clamp (`min_scale` 0.01, `max_scale` 64).
- Harness: 80 new checks (790 total, 0 failures) — ray/segment
  closest (direct / parallel / behind / refused args), ray/plane
  (hit / parallel / behind), ray/ring (on-ring / inside /
  tolerance edge / non-unit direction), axis-handle hit (graze /
  outside radius / past max), transform + config + handle
  validity, per-mode handle picking (X / Y / centre / Z ring /
  scale sphere / no centre in rotate mode / miss / invalid
  mode), translate drag (+0.2, hold-still silent, back to +0.1,
  release keeps the transform), press on empty space grabs
  nothing, translate snap (0.23 → 0.2), free move in the grab
  plane, rotate 90° about Z (+X maps to +Y), angle snap (80° →
  90° at a 45° step), per-axis scale ×2 with the 64 clamp,
  uniform scale ×2 at 2 m with hold-still stability, no-ray
  mid-drag release + hover clear + no invented drag, retarget
  cancelling a drag + hover re-enter + invalid retarget refused,
  bad args leaving state alone, event / mode / axis names.
  The harness caught a real design bug before landing: the
  first uniform-scale implementation measured the ray line's
  distance from the centre, which is 0 at the grab — holding
  still would have collapsed the prim to its minimum scale.
  The measure is now the controller's distance from the centre.

## What this does NOT do (next chunks, all gated)

- **Filament / Win32 leg (Windows-gated):** drawing the gizmo
  handles and feeding the real aim ray from the Touch actions.
- **Applying the edited transform (base-gated):** the edited
  transform waits on the `lp_*` object-update surface in
  linkpoint-base, which does not exist yet — a follow-up, not a
  blocker. The shell invents no object protocol. The drag event
  only *carries* the new transform; sending it to the grid is
  the next step once the base surface exists.
- **VR edit panel (design question):** which prim properties
  the VR panel shows (M5-PARITY.md) is Joe's call when work
  reaches it, batched with the other open questions.
- **Tight box bounds (follow-up):** the gizmo is centred on
  the prim's position as the shell knows it today; a per-prim
  bounding box (from the prim's scale + rotation, once the base
  hands the shell prim shapes) refines the centre and the
  handle reach.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: no MSVC build, no
runtime, no Rift on this VM. UNVERIFIED-AGAINST-REAL-DLL: the
gizmo is proven only against the harness, never against live grid
prims.
