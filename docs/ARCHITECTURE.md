# linkpoint-oculus — Architecture (v0.1, Dec 3, 2026)

Status: founding design. Written against OpenXR 1.x, Vulkan, and Filament documentation.
All implementation is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until run on real hardware.

## Layers

```
┌─────────────────────────────────────────────────────────┐
│ VR shell (this repo, C++ / MSVC, Windows)               │
│  OpenXR session · swapchains · frame loop · Touch input │
│  Filament stereo rendering · mirror window · VR panels  │
├─────────────────────────────────────────────────────────┤
│ C ABI (generated header from linkpoint-base)            │
├─────────────────────────────────────────────────────────┤
│ linkpoint-base (Kotlin Multiplatform → mingwX64 DLL)    │
│  Grid protocol · session · chat/IM · inventory · assets │
│  Scene state · avatar control · diagnostics core        │
└─────────────────────────────────────────────────────────┘
```

The shell owns *presentation and input only*. Anything about the grid —
login, circuit, object updates, chat, inventory, asset fetch — is a
`linkpoint-base` call, exactly as in `linkpoint-pc`. If a feature needs new
core behaviour, the work lands in `linkpoint-base` first (commonMain), then
is consumed here; it is never forked into this repo.

## OpenXR session

- Loader: Khronos OpenXR loader, `XR_KHR_vulkan_enable2` for Vulkan instance/device creation through Filament's Vulkan backend.
- Form factor: `XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY`; reference spaces: `LOCAL` (seated) and `STAGE` (room-scale) with fallback LOCAL → VIEW-seated offset.
- View configuration: `PRIMARY_STEREO`, two views; swapchain format chosen from the runtime's Vulkan swapchain formats (sRGB), render scale dynamic (0.7–1.0) under the frame-rate guard.
- Runtime compatibility target: Meta/Oculus OpenXR runtime (Rift CV1, Rift S). The same binary should also initialise under SteamVR's OpenXR runtime; that is a bonus, not the test target.
- No headset / runtime absent: the app must still open the desktop mirror window with the login flow and report "no VR runtime/headset found" plainly — never crash (family diagnostics spec applies).

## Frame loop

1. `xrWaitFrame` / `xrBeginFrame`
2. Poll core session events (object updates, chat, avatar state) — bounded budget per frame; VR frame deadlines win over scene completeness.
3. `xrLocateViews` → per-eye pose + FOV → Filament camera per eye (off-axis projection from the OpenXR FOV, not a symmetric approximation).
4. Render scene once per eye into the acquired swapchain image; release with correct Vulkan layout via Filament's external-image / swapchain path.
5. UI panels are world-anchored quads (`XR_KHR_composition_layer_quad` where available, else rendered into the scene) so HUD text stays readable and does not swim.
6. `xrEndFrame` with projection layer (both views) + quad layers.

Mirror window: a flat Win32 window showing the login flow, settings, and a mono copy of the left-eye view (spectator / streaming / debugging).

## Input (Oculus Touch)

- Interaction profile: `/interaction_profiles/oculus/touch_controller`.
- Pointer pose (`aim` action space) → laser pointer ray for UI and object touch; trigger = select/touch, grip = grab, thumbstick click = sit/stand context action (provisional — confirm in M3 user testing).
- Locomotion: left thumbstick smooth move (comfort vignette), right thumbstick snap turn 30° default; teleport (arc + trigger) as an alternative mode. Avatar movement is sent through the core's agent-update path — the shell never invents movement protocol.
- Keyboard/mouse on the mirror window remain fully usable for text entry at all times.

## Comfort guardrails (defaults, all user-adjustable)

Snap turn ON, vignette ON, dynamic render scale ON, seated offset available without recalibration, IPD from the runtime (never hard-coded), no camera motion the user did not cause (no head bob, no forced cutscene moves).

## Diagnostics

Implements the family diagnostics spec: in-app log buffer, redaction of credentials/session keys, queued reports flushed at launch/login, same `app.linkpoint.core.diagnostics` contract as the other shells.

## Build (Windows, when tooling exists)

- MSVC + Windows SDK + OpenXR SDK (headers + loader) + Vulkan SDK + Filament (Vulkan) + the `linkpoint-base` mingwX64 DLL and its generated C header.
- This Linux development VM has none of that toolchain and no headset: CI / first real build is a Windows-side step, labelled as such. Kotlin/Native cross-compilation of the base is proven from Linux (see linkpoint-pc tester pattern); the C++ VR shell is not compilable here.
