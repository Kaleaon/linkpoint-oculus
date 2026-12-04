# linkpoint-oculus — Scope and first work queue (Dec 3, 2026)

## In scope for M1 (scaffold + login)

- [x] Repo founded: `Kaleaon/linkpoint-oculus` (public), founding README + these docs.
- [x] Localhost port assigned for this work in the family port registry (18779, Dec 3, 2026) — no ephemeral ports, ever.
- [x] Shell skeleton (Dec 3, 2026): Win32 mirror window + OpenXR probe (runtime + headset/system name on SDK builds; honest no-runtime stub otherwise), flat fallback when absent — see docs/M1-SKELETON.md. Probe harness: 142 checks, 0 failures on Linux (Dec 3, 2026, after the diagnostics leg). Win32/OpenXR paths UNVERIFIED-ON-WINDOWS.
- [x] Base bridge: the dynamic bridge is written and harness-proven (`src/base_bridge.cpp`, resolves `lp_login`/`lp_logout`/`lp_base_version` from the mingwX64 DLL at runtime; `kNotLinked` when absent). Worker-thread login wiring landed Dec 3, 2026 (`src/login_controller.cpp` + mirror-window button wiring, `WM_APP+1` outcome hop; harness 74 checks, 0 failures against a mock base) — see docs/M1-LOGIN-WIRING.md. ToS / critical-message acceptance UI landed Dec 3, 2026 (`src/tos_acceptance.cpp` + mirror-window checkbox/terms line, per-grid persisted acceptance, session-only critical record, controller `kTosNotAccepted` refusal; harness 264 checks, 0 failures) — see docs/M1-TOS-ACCEPTANCE.md. Remaining: first run against a real DLL (Windows, hardware-gated).
- [x] Diagnostics wiring per the family spec (log buffer + redacted queued reports) — landed Dec 3, 2026 (`include/linkpoint_oculus/diagnostics.h` + `src/diagnostics.cpp`, WinHTTP POST leg, crash markers, mirror-window MANUAL button + auto-send toggle, launch/login flush; harness 142 checks, 0 failures) — see docs/M1-DIAGNOSTICS.md. Auto-send toggle persistence landed Dec 3, 2026 (`DiagnosticsPrefs`, `diagnostics_prefs.txt`, default ON, applied to the reporter at startup before the crash marker is restored; harness 379 checks, 0 failures). Transport (Vercel ingest) not live yet — reports queue on-device until it deploys. M1 is done except the hardware-gated items below.

## In scope for M2 (stereo in-world)

- [x] Stereo spike, logic half (Dec 3, 2026): swapchain format negotiation (runtime-enumerated only, sRGB first), per-eye frames (pose + FOV -> projection + view via the xr_math seam), the OpenXR frame loop as an enforced state machine (begin -> acquire -> wait -> render -> release -> end, abort path, only end_frame counts), swapchain layout (per-eye images / side-by-side split) — `include/linkpoint_oculus/xr_swapchain.h` + `src/xr_swapchain.cpp`, harness 217 checks, 0 failures — see docs/M2-SPIKE.md. The Filament seam (handing the acquired VkImage to Filament) and the real xr* wiring are Windows-gated; the spike renders nothing yet.
- [ ] Filament seam: choose + prove (against the 1.81 headers on Windows) how the acquired XR VkImage reaches Filament — external swapchain image vs render-to-offscreen + blit.
- [x] One coloured scene, both eyes (Dec 3, 2026): per-eye clear colours (deliberately different in the spike so an eye-swap is visible), flat-shaded cube mesh (8 corners, 12 triangles, per-face normals from the winding), per-eye scene assembly (view-projection + cube model, deterministic yaw from the frame index), renderer seam (`SceneRenderer` + `RecordingRenderer` test double) driven by the landed frame loop — `include/linkpoint_oculus/xr_scene.h` + `src/xr_scene.cpp`, harness 364 checks, 0 failures — see docs/M2-SCENE.md. The scene renders nothing on a headset yet: the Filament leg implementing `SceneRenderer` is the Windows-gated next chunk.
- [ ] Grid content in stereo (avatar + world) once the spike renders.

## In scope for M3 (Touch interaction / locomotion)

- [x] Touch input seam, logic half (Dec 3, 2026): per-hand controller state (pose + validity/tracking flags, thumbstick, trigger/squeeze, Touch button bits with wrong-hand bits refused), radial thumbstick deadzone, laser-pointer aim ray from the controller pose, pressed/released edges per button per hand, locomotion intent (left stick move/strafe, right stick snap turn in fixed 45° steps on a fresh crossing — holding never repeats, teleport armed by squeeze + fired by a trigger press edge) — `include/linkpoint_oculus/xr_input.h` + `src/xr_input.cpp`, harness 469 checks, 0 failures — see docs/M3-INPUT.md. The real xr* action reads (xrSyncActions / xrGetActionState* / xrLocateSpace) and applying the intent to the avatar/world are the Windows-gated next chunks. No `lp_xr_*` input surface exists in linkpoint-base yet (the seam covers the session graph only) — a follow-up, not a blocker.
- [x] Apply locomotion intent to the avatar/world (move, snap turn, teleport), logic half (Dec 3, 2026): `AvatarRig` (feet + yaw, SL world, z-up) — smooth move rotated by yaw at walk speed with dt clamped to 0.25 s, snap turn normalised to [0, 360), teleport to the aim-ray / ground-plane target with feet z forced to the ground, head pose (feet + eye height, yaw quat) feeding the per-eye views — `include/linkpoint_oculus/xr_rig.h` + `src/xr_rig.cpp`, harness 522 checks, 0 failures — see docs/M3-RIG.md. Sending the movement to the grid waits on the core agent-update path, which does not exist in linkpoint-base yet (follow-up, not a blocker); the shell invents no movement protocol. The real xr* action reads feeding the intent remain Windows-gated.
- [x] Laser-pointer UI interaction (point + click in-world UI) on the aim ray (Dec 3, 2026): `UiPanel` (centre + orientation + width/height, faces local +X, u along +Y / v along +Z), `ray_panel_hit` (bounds / behind-ray / max-distance / parallel all miss, non-unit directions still measure metres), `UiPointer` (hover enter/exit, press on a trigger edge while hovering, release always reports, click only when press and release land on the same panel, first update silent, `update_no_ray` for an untracked controller never invents a click, nearest panel wins) — `include/linkpoint_oculus/xr_ui.h` + `src/xr_ui.cpp`, harness 569 checks, 0 failures — see docs/M3-UI.md. The Filament / Win32 leg that draws panels and feeds the real aim ray is the Windows-gated next chunk; panel content / click actions are not defined here.

## In scope for M4 (social in VR)

- [x] Social presence, logic half (Dec 3, 2026): nearby-avatar roster (`AvatarPresence`: agent id + display name + world position + voice level), speaking hysteresis (on at 0.3, off after 5 consecutive updates below 0.1), staleness prune (10 s, boundary exclusive), name-tag anchor (feet + 0.35 m) + visibility from the head pose (32 m, 0.9 rad half-FOV), nearest-avatar ordering (distance, ties by id), local mute set (muted avatars never speak, mute survives leave/prune, pre-muting an absent id sticks) — `include/linkpoint_oculus/xr_social.h` + `src/xr_social.cpp`, harness 618 checks, 0 failures — see docs/M4-SOCIAL.md. The core presence / voice / mute feed does not exist in linkpoint-base yet (follow-up, not a blocker); the Filament leg drawing tags and indicators is Windows-gated.
- [x] In-VR text chat / chat bubbles, logic half (Dec 3, 2026): chat history (`ChatMessage`: agent id + display name + text, `from_self` local echo), cap (100 default, oldest drops, read watermark slides so the unread count stays honest) + retention prune (300 s, boundary exclusive), unread badge (`unread_count` / `mark_read`), bubbles (`bubble_for`: the sender's latest live message, 8 s lifetime, boundary inclusive, anchor feet + 0.35 m, visible within 32 m and the 0.9 rad half-FOV from the head pose) — `include/linkpoint_oculus/xr_chat.h` + `src/xr_chat.cpp`, harness 658 checks, 0 failures — see docs/M4-CHAT.md. The core chat feed does not exist in linkpoint-base yet (follow-up, not a blocker); the Filament leg drawing bubbles and in-VR text entry are the Windows-gated / not-yet-designed next chunks.
- [ ] Voice chat in VR (speaking indicators already have the shell side; transport is a base/core question — carried into the M5 queue as M5.6).

## In scope for M5+ (parity — the viewer feature queue)

M1–M4 landed the shell; M5 is parity: the viewer features a flat Linkpoint user expects, brought into VR one logic half at a time. Full queue in docs/M5-PARITY.md.

- [x] M5.1 object picking — touch / sit / pay (Dec 3, 2026): `ObjectPicker` (ray/sphere hit, hover + press / release / click / context / deselect, `update_no_ray` never invents a click) — `include/linkpoint_oculus/xr_pick.h` + `src/xr_pick.cpp`, harness 710 checks, 0 failures — see docs/M5-PICK.md. Sit / pay execution waits on the `lp_*` object-action surface in linkpoint-base (follow-up, not a blocker); the Filament leg drawing the highlight is Windows-gated.
- [ ] M5.2 inventory in VR (browse / wear / rez) — base-gated: no `lp_*` inventory surface exists yet.
- [ ] M5.3 avatar appearance / wearables — base-gated: no appearance surface exists yet.
- [x] M5.4 build / edit prims in VR — logic half (Dec 3, 2026): prim transform gizmo math (`TransformGizmo`, world-axis handles + centre sphere, grab / drag / release, translate / rotate / scale with snapping) — `include/linkpoint_oculus/xr_gizmo.h` + `src/xr_gizmo.cpp`, harness 790 checks, 0 failures — see docs/M5-GIZMO.md. Applying the edited transform is base-gated: no `lp_*` object-update surface exists yet. The VR edit panel's contents are still Joe's call.
- [ ] M5.5 search / directory + landmarks — base-gated: no `lp_*` search surface exists yet.
- [ ] M5.6 voice chat transport — base/core question, carried from M4.
- [ ] M5.7 media on a prim / MOAP — base-gated: no `lp_*` media surface exists yet.

## Explicitly NOT in M1

- Stereo scene rendering (M2), Touch locomotion (M3), in-VR text entry, SteamVR-specific tuning, Quest standalone (this is a PC VR / Rift viewer — Quest via Link is the same PC runtime path, but standalone Android VR is a different model and a different repo if Joe ever wants it).

## Open questions for Joe (do not decide unilaterally)

1. Does the 30-minute cross-platform mirror rotation gain a sixth subagent for Oculus, or does Oculus get its own bounded loop / manual sessions?
2. Test hardware path: who runs the first Windows + Rift build — Joe's PC with a Rift attached, or is the first proof the OpenXR probe on any Windows box?
3. Should the mirror window reuse `linkpoint-pc`'s WinUI login screen design (linkpoint-design), or stay a minimal Win32 window until M2?

## Risks / unknowns

- Filament rendering into OpenXR Vulkan swapchain images is the least-proven seam (external swapchain images vs Filament's own swapchain). M2 starts with a spike: one coloured scene, both eyes, before any grid content.
- Legacy Oculus SDK samples are NOT a reference — OpenXR only. Vendor sample code that targets the deprecated SDK must not be ported in.
- Disk floor on the dev VM is 55 GB and it is currently below it (~53 GB free at founding) — no SDK downloads or toolchain installs until that is resolved with Joe.
