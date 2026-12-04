# M5 object picking — in-world touch / sit / pay (Dec 3, 2026)

The first M5 chunk: pointing at world objects with the Touch aim ray
and acting on them with the trigger. Logic half only — nothing here
calls OpenXR, nothing renders, nothing talks to the grid.

## What landed

- `include/linkpoint_oculus/xr_pick.h` + `src/xr_pick.cpp`:
  - `PickableObject`: a world object reduced to a bounding sphere
    (centre + radius in metres, SL world, z-up) plus its grid id
    (a UUID string). A sphere is a first approximation — prims are
    boxes / spheres / cylinders, and a tight box bound is the
    follow-up; the sphere never claims to be the prim's shape, only
    a pickable bound around it. Radius must be in (0, 100]: SL prims
    are at most 64 m across, so a larger bound is garbage.
  - `ray_sphere_hit`: ray/sphere intersection, nearest hit in metres.
    A ray starting inside the sphere hits at distance 0, a grazing
    ray counts as a hit, a hit behind the origin or past
    `max_distance_m` is no hit. Non-unit directions are normalised
    internally, so the distance is always in metres.
  - `ObjectPicker`: per-frame picker state, mirroring `UiPointer`
    (xr_ui.h). `update()` takes the aim ray plus the trigger and
    squeeze states and emits this frame's events, in order: hover
    exit (old object), hover enter (new object), then press /
    release / click / context / deselect for the trigger edges.
    - **click** — press and release both land on the same object.
      The shell maps it to the SL touch action and selects the
      object.
    - **context** — the press was made with the squeeze held (the
      SL right-click equivalent). The shell maps it to the object
      menu — sit / pay / ... Decided at the press, so releasing
      the squeeze before the release changes nothing.
    - **deselect** — a press lands on empty space while an object
      is selected. Only when a ray was supplied: a press with no
      ray cannot be said to land on empty space, so `update_no_ray`
      never deselects.
    - `update_no_ray()` is the honest path for an untracked
      controller: hover clears, trigger edges are still tracked,
      no click is ever invented, and the selection survives.
    - The first update establishes hover + trigger state silently
      (no hover enter, no press edge) — mirroring the input seam.
    - Removing the hovered, pressed, or selected object clears
      that state without emitting events; the next update reports
      the change against the new list.
  - `PickConfig`: `max_distance_m` (default 10 m, in (0, 100]).
- Harness: 52 new checks (710 total, 0 failures) — direct hit /
  non-unit direction / miss / behind / past-max / tangent /
  origin-inside / refused args, object + config validity, list
  add/remove/duplicate, hover move, press/hold/release/click,
  deselect on empty press, press-on-one-release-on-another is no
  click, squeeze-press context (decided at press), no-ray hover
  clear + no invented click + selection kept, removal clearing
  selection with no spurious exit, nearest sphere wins, max
  distance gates reach, bad args leave state alone, event names.

## What this does NOT do (next chunks, all gated)

- **Filament / Win32 leg (Windows-gated):** drawing the hover
  highlight and feeding the real aim ray from the Touch actions.
- **Sit / pay execution (base-gated):** the actions themselves wait
  on the `lp_*` object-action surface in linkpoint-base, which does
  not exist yet — a follow-up, not a blocker. The shell invents no
  object protocol. The context event only *requests* the object
  menu; the menu's contents and the sit/pay calls are the next
  design step once the base surface exists.
- **Tight box bounds (follow-up):** the sphere bound is coarse for
  long thin prims; a per-prim box bound (from the prim's scale +
  rotation, once the base hands the shell prim shapes) replaces it.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: no MSVC build, no
runtime, no Rift on this VM. UNVERIFIED-AGAINST-REAL-DLL: picking
proven only against the harness, never against live grid objects.
