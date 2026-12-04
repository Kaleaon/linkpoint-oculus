# M2 coloured scene — both eyes (Dec 3, 2026)

## What this is

The second M2 chunk, per the SCOPE.md queue: the coloured scene
itself — one clear colour per eye, then a flat-shaded cube, driven
by the landed `FrameLoop` + `EyeFrame`. This run lands the half
that is provable on the Linux dev VM: the runtime-independent
scene description in
`include/linkpoint_oculus/xr_scene.h` + `src/xr_scene.cpp`,
pinned by the probe harness.

## What landed

- **Per-eye clear colours** (`ClearColor`, `valid_clear_color`):
  the spike defaults are deliberately DIFFERENT — deep teal left,
  warm amber right — so a swapped-eyes bug shows up on the
  headset as the wrong background. The production scene will use
  one clear colour; the spike uses two on purpose, and the doc
  says so. Components are linear 0..1; NaN / out-of-range is
  invalid, never guessed at.
- **Flat-shaded cube mesh** (`build_cube_mesh`): 8 corner vertices,
  36 indices (12 triangles, 2 per face), one normal per FACE
  computed from the winding — never hardcoded, so a wrong
  winding shows up as a wrong normal. The harness pins every
  normal unit-length, outward (positive dot with its face
  centre), and exactly the six axis normals.
- **Scene description** (`SceneConfig`, `valid_scene_config`):
  cube centre (default 1.5 m ahead at eye height, SL z-up
  world), 50 cm edge, flat orange, slow yaw about world Z —
  one degree per completed frame, deterministic from the frame
  index alone, so the same frame always builds the same cube.
  Negative spin is refused; spin 0 freezes the cube legally.
- **Per-eye assembly** (`build_eye_scene`): view-projection =
  projection * view from the `EyeFrame`, the cube model matrix,
  the eye's clear colour, one cube draw. The mesh is shared —
  the draw carries the matrix, the mesh carries the geometry.
- **Renderer seam** (`SceneRenderer` + `RecordingRenderer`):
  `begin_eye -> draw_cube* -> end_eye` per eye, left then
  right, out-of-order calls refused with no state change.
  `RecordingRenderer` is the test double that records exactly
  what the shell asked for; the Filament leg on Windows
  implements the same interface. `render_stereo_frame()` is the
  call the SDK build makes between `wait_image` and
  `release_image` — the harness proves it inside a real
  `FrameLoop` frame.
- **Matrix helpers** (`mat4_multiply`, `mat4_translation`,
  `mat4_rotation_z`, `mat4_transform_point`): row-major
  double[16], column vector, matching the `project()` convention
  in the xr_math seam. `mat4_multiply(a, b)` is a*b — b applies
  first.

## Verification (Linux VM, Dec 3, 2026)

- Direct `g++ -std=c++17 -Wall -Wextra`: no warnings. CMake build
  clean (fresh `build/m2scene`), `ctest` passes. `probe_harness`:
  **364 checks, 0 failures** (264 pre-existing + 100 new;
  336 without the mock base).
- The harness pins the stereo scene end to end: the cube centre
  projects to NDC (+0.0213, 0) through the left eye and
  (-0.0213, 0) through the right — the 0.032 m IPD parallax over
  1.5 m, with the sign correct per eye; a cube corner lands at
  NDC (0.1611, 0.1429) left; frame 90 yaws the corner from
  (1.75, 0.25, 1.95) to (1.25, 0.25, 1.95); frame 360 is a full
  turn back to frame 0; frame 1 spins the cube from frame 0.
- Console entry unchanged: honest no-runtime / not-linked lines
  + `diagnostics: 0 queued report(s)`.
- Known pre-existing flake, NOT from this change: the first
  `ctest` run after the rebuild failed one login-controller check
  ("login state is running") — the fast mock login can complete
  before the main thread reads `kRunning`, a race in the
  pre-existing test. Five consecutive reruns after it passed
  364/364. Recorded here so the next run can pin it (mock
  success path should sleep, or the check should tolerate an
  already-succeeded login); this change touches no login code.

## What is NOT here (the next chunk, Windows-gated)

- **The Filament seam — UNVERIFIED-ON-WINDOWS.** Nothing in this
  module calls OpenXR or Filament. `SceneRenderer` is the contract
  the Filament leg implements; whether it renders to its own
  offscreen target and blits (path A) or takes the XR `VkImage`
  as an external swapchain image (path B) is still to be decided
  against the Filament 1.81 headers on the Windows machine
  (docs/M2-SPIKE.md). Until one is proven, the scene renders
  nothing on a headset — the assembly and draw sequence above
  are the scaffolding it will drive.
- **The real xr* wiring** — unchanged from M2-SPIKE.md: SDK
  build only, needs a runtime + headset to run.
- **Grid content in stereo** (avatar + world) — the next chunk
  after the Filament seam proves the draw path.

## Labels

- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the Filament
  binding and the real swapchain calls have never compiled or run.
- The harness numbers above are Linux logic checks only — they
  prove the scene math and the draw order, not the runtime.
