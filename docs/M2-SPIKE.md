# M2 spike — stereo swapchain + frame loop (Dec 3, 2026)

## What this is

The first M2 chunk, per the SCOPE.md risk note: before any grid
content, prove the stereo plumbing — one coloured scene, both eyes.
This run lands the half that is provable on the Linux dev VM: the
runtime-independent logic in `include/linkpoint_oculus/xr_swapchain.h`
+ `src/xr_swapchain.cpp`, pinned by the probe harness.

## What landed

- **Format negotiation** (`choose_swapchain_format`): first preferred
  format the runtime actually enumerated wins (sRGB first, UNORM
  fallback); nothing matching is `kNoFormat`, never a guess. The
  runtime is the authority — the shell never invents a format.
- **Per-eye frames** (`build_eye_frame`, `eye_view_matrix`,
  `view_matrix_from_pose`): pose + FOV from `xrLocateViews`,
  projection via the xr_math seam (`fov_to_projection`), view matrix
  from the eye pose (OpenGL view space: forward -> -Z). The live
  path uses the runtime's per-eye poses verbatim (the runtime already
  applied the wearer's IPD); the IPD-offset path is only for the
  flat fallback / harness, where only the head pose is known.
- **Frame loop** (`FrameLoop`): the OpenXR per-frame call order as a
  state machine — begin -> acquire -> wait -> render -> release ->
  end. Any call out of order is refused with no state change and a
  `last_error`; `abort_frame()` is the recovery path for a frame
  that fails partway; only `end_frame()` counts a completed frame.
- **Swapchain layout** (`eye_subrect`, `valid_swapchain_config`):
  one image per eye, or one wide image split side-by-side (odd
  widths refused — no one-pixel seam error in stereo); shell policy
  is 2..8 images, extent 1..4096 per side, never more than the
  runtime recommends.

## Verification (Linux VM, Dec 3, 2026)

- Direct `g++ -std=c++17 -Wall -Wextra`: no warnings. CMake build
  clean, `ctest` passes. `probe_harness`: **217 checks, 0 failures**
  (142 pre-existing + 75 new; 189 without the mock base).
- The harness pins the stereo math end to end: a point 1 m ahead of
  the left eye maps through the view matrix to (0,0,-1) and through
  the 45-degree symmetric projection to NDC (0,0); the same holds
  after a 90-degree yaw about Z; left/right IPD shifts are +0.032 /
  -0.032 on the view translation.

## What is NOT here (the next chunk, Windows-gated)

- **The Filament seam — UNVERIFIED-ON-WINDOWS.** Nothing in this
  module calls OpenXR or Filament. Handing the acquired `VkImage`
  to Filament is the least-proven part of M2 and needs the Filament
  1.81 headers + a Windows build to prove. Two candidate paths,
  to be decided against the real headers on the Windows machine:
  - (A) Filament renders to its own offscreen render target and the
    shell copies/blits into the XR swapchain image each frame —
    provable, costs one copy per eye per frame.
  - (B) Hand the XR `VkImage` to Filament as an external swapchain
    image — no copy, but it depends on Filament's external-image
    API surface, which must be confirmed against the 1.81 headers
    (do not assume it from memory).
  Until one of those is proven on Windows, the spike renders nothing
  — the frame loop and per-eye math above are the scaffolding it
  will drive.
- **The real xr* wiring** (`xrEnumerateSwapchainFormats`,
  `xrCreateSwapchain`, `xrAcquireSwapchainImage`,
  `xrWaitSwapchainImage`, `xrReleaseSwapchainImage`, `xrEndFrame`
  with `XrCompositionLayerProjection`) — SDK build only, needs a
  runtime + headset to run. The helpers here are written to be
  called by that wiring, not to replace it.
- **The coloured scene itself** — one clear colour per eye, then a
  flat-shaded cube, is the next chunk after the Filament seam is
  chosen; it rides the `FrameLoop` + `EyeFrame` landed here.

## Labels

- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the real swapchain
  calls and the Filament binding have never compiled or run.
- The harness numbers above are Linux logic checks only — they prove
  the math and the ordering, not the runtime.
