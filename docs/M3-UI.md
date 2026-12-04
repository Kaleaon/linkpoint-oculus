# M3 laser-pointer UI interaction (Dec 3, 2026)

The third M3 chunk: pointing at in-world UI panels with the Touch
aim ray and clicking them with the trigger — the logic half, proven
on the Linux dev VM. Nothing here calls OpenXR and nothing renders.

## Files

- `include/linkpoint_oculus/xr_ui.h` + `src/xr_ui.cpp`
- Harness section in `tools/probe_harness.cpp` (47 new checks;
  harness now 569 checks / 0 failures, direct g++ -Wall -Wextra
  clean + CMake build + ctest green, 6 consecutive runs clean)

## What it is

- `UiPanel`: a flat rectangular panel in SL world space (centre +
  orientation + width/height in metres). A panel faces its local
  +X (the xr_math forward); its surface spans local +Y (right) by
  width and local +Z (up) by height. u runs 0..1 left-to-right
  along +Y, v runs 0..1 bottom-to-top along +Z.
- `ray_panel_hit()`: ray/plane intersection against one panel.
  A hit outside the bounds, behind the ray origin, past
  `max_distance_m` (config, default 10 m, range (0, 100]), or
  against a ray parallel to the panel is no hit. The direction
  need not be unit length — it is normalised internally, so
  `distance_m` is always in metres. Bad input (NULL, non-finite,
  zero direction, invalid panel, bad max distance) is refused.
- `UiPointer`: owns the panel list and the per-frame pointer
  state. `update()` takes the aim ray (from `aim_ray()` in the
  input seam) and the trigger state; `update_no_ray()` is the
  honest path when the controller is untracked — the hover
  clears, trigger edges are still tracked, and no click is ever
  invented from an untracked hand.
- Events, in order per frame: hover exit (old panel), hover enter
  (new panel), then press / release / click for the trigger
  edges. A click is emitted after its release, only when the
  press and the release both landed on the same panel. Pressing
  with no hover records nothing; dragging off the panel and
  releasing emits a bare release, no click. A release always
  reports (panel -1 when nothing is under the ray), so the shell
  can cancel a drag.
- The first update establishes hover + trigger state silently —
  no hover enter, no press/release edge — mirroring the input
  seam. Removing the hovered or pressed panel clears that state
  without events; the next update reports the change against the
  new panel list. Nearest hit wins when panels overlap the ray.

## What is NOT here (next chunks)

- The Filament / Win32 leg that draws panels and feeds the real
  aim ray from `xrSyncActions` / `xrLocateSpace` — Windows-gated.
- Panel content and click actions: no UI content or click target
  is defined here. The shell maps panel ids + uv to its own UI;
  the first real panel is the in-VR login / status surface, which
  waits on the M2 Filament leg.
- No `lp_xr_*` UI surface exists in linkpoint-base yet (the seam
  covers the session graph only) — a follow-up, not a blocker.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the real action
reads and any rendering of panels have never run against a
runtime or a Rift. The logic half is harness-proven only.
