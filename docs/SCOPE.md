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
- [x] M5.2 inventory in VR (browse / wear / rez) — logic half (Dec 4, 2026): `InventoryBrowser` (tree walk + navigation + wear / attach / rez state machine) — `include/linkpoint_oculus/xr_inventory.h` + `src/xr_inventory.cpp`, harness 859 checks, 0 failures — see docs/M5-INVENTORY.md. Base-gated: no `lp_*` inventory surface exists yet. The Filament leg drawing the VR panel is Windows-gated.
- [x] M5.3 avatar appearance / wearables (Dec 4, 2026): `AvatarAppearance` (15 SL wearable slots: 4 body parts + 11 clothing, replace on wear, same-id refusals, outfit snapshots with slot-ordered apply + no-op re-apply, bake-dirty flag) — `include/linkpoint_oculus/xr_appearance.h` + `src/xr_appearance.cpp`, harness 998 checks, 0 failures — see docs/M5-APPEARANCE.md. Base-gated: no `lp_*` appearance surface exists yet. The baked-appearance upload and the Filament avatar leg are Windows-gated.
- [x] M5.4 build / edit prims in VR — logic half (Dec 3, 2026): prim transform gizmo math (`TransformGizmo`, world-axis handles + centre sphere, grab / drag / release, translate / rotate / scale with snapping) — `include/linkpoint_oculus/xr_gizmo.h` + `src/xr_gizmo.cpp`, harness 790 checks, 0 failures — see docs/M5-GIZMO.md. Applying the edited transform is base-gated: no `lp_*` object-update surface exists yet. The VR edit panel's contents are still Joe's call.
- [x] M5.5 search / directory + landmarks — logic half (Dec 4, 2026): `SearchDirectory` (ranked result list, name matches first, case-insensitive, empty query refused, results are a snapshot until re-searched) + `LandmarkStore` (named landmarks, `teleport_target()` hands the rig the feet position) — `include/linkpoint_oculus/xr_search.h` + `src/xr_search.cpp`, harness 935 checks, 0 failures — see docs/M5-SEARCH.md. Base-gated: no `lp_*` search surface exists yet. The Filament leg drawing the VR panel is Windows-gated.
- [ ] M5.6 voice chat transport — base/core question, carried from M4.
- [x] M5.7 media on a prim / MOAP — logic half (Dec 4, 2026): `MediaSurface` (one URL per prim, play / pause / stop, volume, seek, duration, loop wrap, end-of-media) — `include/linkpoint_oculus/xr_media.h` + `src/xr_media.cpp`, harness 1111 checks, 0 failures — see docs/M5-MEDIA.md. Base-gated: no `lp_*` media surface exists yet. The Filament media-texture leg is Windows-gated.

## In scope for M6 (comfort, settings & session polish)

M5 is complete except M5.6 voice transport (a base/core question). M6 is the polish pass: comfort, settings, and session behaviour for long sessions in a headset. Full queue in docs/M6-POLISH.md.

- [x] M6.1 comfort settings — logic half (Dec 4, 2026): `ComfortSettings` (snap / smooth turn with 15 / 30 / 45 / 90° snap angles, smooth / teleport locomotion preference, seated / standing eye heights, walk speed, movement vignette active only while smooth) — `include/linkpoint_oculus/xr_comfort.h` + `src/xr_comfort.cpp`, harness checks, 0 failures — see docs/M6-COMFORT.md. Pure shell preferences, no `lp_*` surface involved. The VR settings panel and the Filament vignette leg are Windows-gated.
- [x] M6.2 settings persistence (save / load the comfort settings, DiagnosticsPrefs pattern) — logic half (Dec 4, 2026): `ComfortSettingsStore` (exact `key=value` lines, malformed lines ignored, missing file means defaults, setters gate every value, write-through on success) — `include/linkpoint_oculus/xr_settings.h` + `src/xr_settings.cpp`, harness 1257 checks, 0 failures — see docs/M6-SETTINGS.md. No UI, no network.
- [x] M6.3 recenter / play-space calibration (yaw + floor offsets for the rig) — logic half (Dec 4, 2026): `PlaySpaceCalibration` (yaw offset normalised to [0, 360), floor offset from the tracked eye height clamped to [-1, +1] m, identity before any recenter, refusals leave the calibration untouched, per-session not persisted) — `include/linkpoint_oculus/xr_recenter.h` + `src/xr_recenter.cpp`, harness checks, 0 failures — see docs/M6-RECENTER.md. The real `xrLocateSpace` reads are Windows-gated.
- [x] M6.4 frame timing / performance HUD (rolling frame stats, dropped-frame count) — logic half (Dec 4, 2026): `FrameTiming` (rolling mean / p95 frame time over the last 120 frames, dropped-frame count past 2x the target interval, one-line HUD string) — `include/linkpoint_oculus/xr_frame_timing.h` + `src/xr_frame_timing.cpp`, harness 1446 checks, 0 failures — see docs/M6-FRAME-TIMING.md. Statistics only, no rendering — the Filament leg drawing the HUD is Windows-gated.
- [x] M6.5 boundary / guardian proximity (play-space rectangle, three-level proximity with hysteresis) — logic half (Dec 4, 2026): `BoundaryGuard` (signed distance to the nearest edge, near enter 0.5 m / exit 0.65 m, edge enter 0.15 m / exit 0.30 m, all thresholds exclusive, status line for the mirror window) — `include/linkpoint_oculus/xr_boundary.h` + `src/xr_boundary.cpp`, harness 1622 checks, 0 failures — see docs/M6-BOUNDARY.md. Geometry only — the real OpenXR boundary reads (`xrGetReferenceSpaceBoundsRect`) are Windows-gated.
- [x] M6.6 in-VR text entry (laser-pointer keyboard feeding the M4 chat log) — logic half (Dec 4, 2026): `VrKeyboard` (fixed 5-row key map, one-shot shift, edit buffer capped at the chat text cap, submit / dismiss, `submit_to_log()` posts the draft as a local echo) — `include/linkpoint_oculus/xr_keyboard.h` + `src/xr_keyboard.cpp`, harness checks, 0 failures — see docs/M6-KEYBOARD.md. The Filament leg drawing the keyboard is Windows-gated; what the panel looks like is Joe's call when work reaches it.
- [x] M6.7 idle / auto-away (idle timer, away state; grid reporting is base-gated) — logic half (Dec 4, 2026): `IdleTracker` (idle timer from the last controller input, away after a configurable threshold — default 10 minutes, settable 30–3600 s, exclusive boundary — auto-away clears on the next input, backwards clock refused, reset + mirror-window status line) — `include/linkpoint_oculus/xr_idle.h` + `src/xr_idle.cpp`, harness 1958 checks, 0 failures — see docs/M6-IDLE.md. Whether away is reported to the grid waits on the `lp_*` presence surface (base-gated, follow-up). **The M6 queue is now complete.**

## In scope for M7 (session continuity & integration)

M6 is complete. M7 is the integration pass: the pieces M1–M6 built start working together, and the session survives the things that interrupt it. Full queue in docs/M7-SESSION.md.

- [x] M7.1 in-VR settings panel (Dec 4, 2026): `SettingsPanel` (the M6 comfort settings wired to the M3 laser-pointer UI: seven clickable rows — turn mode toggle, snap angle cycle, locomotion toggle, posture toggle, walk speed step, vignette cycle, reset — `handle_ui_event()` taking a UiPointer click straight off the aim ray, `row_label()` for the Filament leg and the mirror window) — `include/linkpoint_oculus/xr_settings_panel.h` + `src/xr_settings_panel.cpp`, harness 2103 checks, 0 failures — see docs/M7-SETTINGS-PANEL.md. Pure shell preferences, no `lp_*` surface involved. The Filament leg drawing the panel and where it floats are Windows-gated; where the panel lives is Joe's call.
- [x] M7.2 session resume / reconnect (Dec 4, 2026): `SessionResumer` (backed-off retries — base 1 s, doubling, capped at 60 s, 5 attempts — reconnecting vs failed status line, settings + roster survive the drop, password held in memory while the session is live and zeroed on stop) — `include/linkpoint_oculus/xr_session_resume.h` + `src/xr_session_resume.cpp`, harness 2224 checks, 0 failures — see docs/M7-RESUME.md. Replays `lp_login` until linkpoint-base grows a real `lp_reconnect` surface; the drop is detected by the app, not the resumer.
- [x] M7.3 mirror-window status consolidation (Dec 4, 2026): `MirrorStatus` (one five-line status block: login + frame timing + boundary + idle + comfort summary, assembled from the subsystems that already exist, with a `warning_active()` signal — boundary warning / away / failed login / failed retries) — `include/linkpoint_oculus/xr_mirror_status.h` + `src/xr_mirror_status.cpp`, harness 2300 checks, 0 failures — see docs/M7-STATUS.md. Pure shell presentation, no `lp_*` surface involved. The Win32 leg that paints the block is Windows-gated.
- [x] M7.4 in-VR logout / quit flow (Dec 4, 2026): `LogoutFlow` (a confirm panel on the M7.1 pattern — two rows, confirm / cancel — logout and quit sharing one teardown in order: frame loop stops, resumer stops, bridge logs out, bridge unloads, the resumer's stored password zeroed before the logout) — `include/linkpoint_oculus/xr_logout.h` + `src/xr_logout.cpp`, harness 2388 checks, 0 failures — see docs/M7-LOGOUT.md. The Filament leg drawing the panel is Windows-gated.
- [x] M7.5 quick teleport panel (landmarks + home on one panel, M5.5 store + M3 rig teleport) — logic half (Dec 4, 2026): `TeleportPanel` (Home row + one row per landmark in name order + Close, `refresh()` grows the panel height with the store, rig move is local only) — `include/linkpoint_oculus/xr_teleport_panel.h` + `src/xr_teleport_panel.cpp`, harness 2511 checks, 0 failures — see docs/M7-TELEPORT.md. Base-gated: sending the move to the grid waits on the core agent-update path. The Filament leg drawing the panel is Windows-gated.
- [x] M7.6 first-run onboarding in VR (Dec 4, 2026): `OnboardingFlow` (Welcome / Terms / Comfort / Done on the M7.1 panel pattern, the M1 `TosAcceptance` record + the M6 defaults, the Terms step skipped when the grid is already accepted, Back retracing the path actually walked, completion persisted as `done=1`) — `include/linkpoint_oculus/xr_onboarding.h` + `src/xr_onboarding.cpp`, harness 2682 checks, 0 failures — see docs/M7-ONBOARDING.md. The Filament leg drawing the panel and showing the terms text is Windows-gated. **The M7 queue is now complete.**

## In scope for M8 (in-VR awareness & navigation)

M7 is complete. M8 is the awareness pass: the wearer is in a headset and cannot glance at a desktop — the shell has to tell them what is happening around them and where they are, in the world, without a panel open. Full queue in docs/M8-AWARENESS.md.

- [x] M8.1 toast / notification queue (Dec 4, 2026): `ToastQueue` (transient system messages — four kinds, 5 s default lifetime, four-toast cap with the oldest dropping, a repeated kind + text refreshing the live toast instead of stacking, an exclusive expiry boundary, backwards-clock refusal) — `include/linkpoint_oculus/xr_toast.h` + `src/xr_toast.cpp`, harness 2794 checks, 0 failures — see docs/M8-TOAST.md. Pure shell presentation, no `lp_*` surface involved. The Filament leg drawing the toasts and where they float are Windows-gated.
- [x] M8.2 nearby radar (Dec 4, 2026): `NearbyRadar` (roster + landmarks as facing-relative bearings / ground-plane distances from the rig's head pose, nearest first, distances clamped to a configurable 64 m range, speaking + mute state carried for avatars) — `include/linkpoint_oculus/xr_radar.h` + `src/xr_radar.cpp`, harness 2930 checks, 0 failures — see docs/M8-RADAR.md. Pure shell geometry on data the shell already holds. The Filament leg drawing the radar ring is Windows-gated.
- [x] M8.3 nearby / friends panel (Dec 4, 2026): `FriendsPanel` (roster rows: distance, speaking, mute; click to face the avatar — ground-plane nearest order, re-sorted like the radar) — `include/linkpoint_oculus/xr_friends_panel.h` + `src/xr_friends_panel.cpp`, harness 3069 checks, 0 failures — see docs/M8-FRIENDS.md. Pure shell presentation on data the shell already holds; the turn is local only until the core agent-update path exists. The Filament leg drawing the panel is Windows-gated.
- [x] M8.4 teleport history (Dec 4, 2026): `TeleportHistory` (back / forward through visited rig positions — capped stack, new teleport pushes the old feet and clears the forward path, yaw restored with the feet) — `include/linkpoint_oculus/xr_teleport_history.h` + `src/xr_teleport_history.cpp`, harness 3226 checks, 0 failures — see docs/M8-HISTORY.md. Pure shell state on data the shell already holds; the rig move is local only until the core agent-update path exists.
- [x] M8.5 region info panel (Dec 4, 2026): `RegionInfoPanel` (region / parcel / owner as read-only rows on the M7.1 panel pattern, position and facing read live from the rig; the region / parcel data itself waits on an `lp_*` surface in linkpoint-base) — `include/linkpoint_oculus/xr_region_panel.h` + `src/xr_region_panel.cpp`, harness 3324 checks, 0 failures — see docs/M8-REGION.md. Display logic only. The Filament leg drawing the panel is Windows-gated.
- [x] M8.6 session clock / play-time (Dec 4, 2026): `SessionClock` + `PlayTimeStore` (elapsed in-world time this session and total play-time, H:MM:SS formatting, mirror-window line + in-VR readout lines, persisted total in play_time.txt) — `include/linkpoint_oculus/xr_session_clock.h` + `src/xr_session_clock.cpp`, harness 3470 checks, 0 failures — see docs/M8-CLOCK.md. Pure shell timekeeping on the app's clock; no grid traffic. The app wiring (store → clock at startup, session elapsed → store at stop) and the Filament leg drawing the readout are the next chunks.
- [x] M8.7 object context menu (M5.1 picker's context action as a menu; execution base-gated) — logic half (Dec 4, 2026): `ObjectContextMenu` (touch / sit / pay / Close on the M7.1 panel pattern, per-object availability, choosing emits kAction then closes the menu, `handle_pick_event()` wiring from the picker) — `include/linkpoint_oculus/xr_context_menu.h` + `src/xr_context_menu.cpp`, harness 3658 checks, 0 failures — see docs/M8-CONTEXT-MENU.md. Base-gated: executing the action waits on the `lp_*` object-action surface in linkpoint-base. The Filament leg drawing the menu is Windows-gated. **The M8 queue is now complete.**

## In scope for M9 (in-VR communication & social polish)

M8 is complete. M9 is the communication pass: the pieces M4 (social + chat), M6 (keyboard), and M8 (friends panel, radar, toasts) already exist — M9 wires them together so the wearer can actually talk to people from inside the headset. Full queue in docs/M9-COMMUNICATION.md.

- [x] M9.1 in-VR chat panel (Dec 4, 2026): `ChatPanel` (the M4 chat log as rows on the M7.1 panel pattern — one row per recent message, oldest first, labels truncated to 80 characters — a Type row that asks the app to open the M6 keyboard, a Close row; opening the panel marks the log read so the unread badge clears; message rows are read-only) — `include/linkpoint_oculus/xr_chat_panel.h` + `src/xr_chat_panel.cpp`, harness 3803 checks, 0 failures — see docs/M9-CHAT-PANEL.md. Pure shell presentation on the M4 log + M6 keyboard; sending chat to the grid waits on the `lp_*` chat surface. The Filament leg drawing the panel is Windows-gated.
- [x] M9.2 avatar details panel (Dec 4, 2026): `AvatarDetailsPanel` (display name, ground-plane distance, speaking state, local mute toggle, Close on the M7.1 pattern — opened from a friends-panel kFaced event, survives the avatar leaving with the stored name and "—" live rows, mute still works after a leave) — `include/linkpoint_oculus/xr_avatar_details.h` + `src/xr_avatar_details.cpp`, harness 3975 checks, 0 failures (172 new) — see docs/M9-AVATAR-DETAILS.md. Pure shell presentation on the M4 roster; the mute is local only until the `lp_*` presence surface exists. The Filament leg drawing the panel is Windows-gated.
- [x] M9.3 mute / block panel (Dec 4, 2026): `MutePanel` (the local mute set as clickable rows — unmute per avatar, unmute-all, Close — on the M7.1 pattern, name order, muted avatars who left shown by id + " (left)", display cap 32, unmute-all covering the whole set) — `include/linkpoint_oculus/xr_mute_panel.h` + `src/xr_mute_panel.cpp` (plus a `muted_ids()` enumerator on the roster), harness 4127 checks, 0 failures (152 new) — see docs/M9-MUTE-PANEL.md. Pure shell state on the M4 roster; grid-side block/mute waits on the `lp_*` presence surface. The Filament leg drawing the panel is Windows-gated.
- [x] M9.4 gestures / emotes (Dec 4, 2026): `GesturePlayer` (wave, nod, point, shrug, bow, clap, laugh, dance as a local state machine — one-shot vs looping, start / stop / tick, replace stops the old gesture first) — `include/linkpoint_oculus/xr_gesture.h` + `src/xr_gesture.cpp`, harness 4280 checks, 0 failures (153 new) — see docs/M9-GESTURES.md. Pure shell state; sending a gesture to the grid waits on the core animation path. The Filament leg drawing the avatar doing the gesture is Windows-gated; no picker panel yet.
- [x] M9.5 typing indicator — the wearer's local typing state (from the keyboard draft) and the per-avatar typing state the roster will carry once the core reports it.
- [x] M9.6 chat scope selector (Dec 4, 2026): `ChatScopeSelector` (nearby / whisper / shout on the M7.1 pattern — the scope the next message goes to, the whisper target from the roster in ground-plane nearest order, `ready_to_send()` false for Whisper with no listed target, the target surviving a leave) — `include/linkpoint_oculus/xr_chat_scope.h` + `src/xr_chat_scope.cpp`, harness 4556 checks, 0 failures (173 new) — see docs/M9-CHAT-SCOPE.md. Logic half only; sending with a scope waits on the `lp_*` chat surface. The Filament leg drawing the panel is Windows-gated.
- [x] M9.7 voice level meter (Dec 4, 2026): `VoiceLevelMeter` (the roster's speaking levels as a readout — who is loud, who is quiet, a per-avatar level bar, the wearer's own mic level — loudest first, ties by name, muted avatars show no level, the local level live for 2 s) — `include/linkpoint_oculus/xr_voice_levels.h` + `src/xr_voice_levels.cpp`, harness 4704 checks, 0 failures (148 new) — see docs/M9-VOICE-LEVELS.md. Display logic only; the levels themselves wait on the `lp_*` voice surface. The Filament leg drawing the meter is Windows-gated. **The M9 queue is now complete.**

## In scope for M10 (in-VR interaction polish)

M9 is complete. M10 is the polish pass on the interactions themselves: the follow-ups the earlier queues explicitly deferred, and the small pieces that make the headset usable for a whole session without reaching for the desktop. Full queue in docs/M10-POLISH.md.

- [x] M10.1 gesture picker panel (Dec 4, 2026): `GesturePickerPanel` (the M9.4 GesturePlayer as rows on the M7.1 panel pattern — one row per gesture, Stop, Close — click to start / stop a gesture from inside the headset) — `include/linkpoint_oculus/xr_gesture_picker.h` + `src/xr_gesture_picker.cpp`, harness 4845 checks, 0 failures (141 new) — see docs/M10-GESTURE-PICKER.md. Pure shell presentation on the M9.4 player; sending a gesture to the grid waits on the `lp_*` animation surface. The Filament leg drawing the panel is Windows-gated.
- [x] M10.2 push-to-talk / mic mute (Dec 4, 2026): `MicState` (the local half of voice chat — mic mute toggle + push-to-talk hold, mute wins over hold, the state survives a session drop, as the shell state the M5.6 transport will read) — `include/linkpoint_oculus/xr_mic.h` + `src/xr_mic.cpp`, harness 4961 checks, 0 failures (116 new) — see docs/M10-MIC.md. No audio capture; transport stays a base/core question (M5.6).
- [x] M10.3 canned chat phrases (Dec 4, 2026): `CannedPhrasesPanel` (eight fixed quick replies on the M7.1 panel pattern — a click drops the phrase into the M6 keyboard draft with a space separator via the new `VrKeyboard::insert_text()`, or posts it straight to the M4 log as a local echo, target switchable) — `include/linkpoint_oculus/xr_canned_phrases.h` + `src/xr_canned_phrases.cpp`, harness 5135 checks, 0 failures (174 new) — see docs/M10-CANNED-PHRASES.md. Sending to the grid waits on the `lp_*` chat surface. The Filament leg drawing the panel is Windows-gated.
- [x] M10.4 in-VR help / controls reference panel (Dec 4, 2026): `HelpPanel` (a read-only panel on the M7.1 pattern listing the Touch bindings the seams already implement — left stick move, right stick snap / smooth turn from the live M6 comfort settings, squeeze + trigger teleport, trigger click / select, squeeze + trigger on an object for the object menu — binding-row clicks are no-ops, Close hides the panel) — `include/linkpoint_oculus/xr_help_panel.h` + `src/xr_help_panel.cpp`, harness 5241 checks, 0 failures (106 new) — see docs/M10-HELP.md. Pure shell presentation; the Filament leg drawing the panel is Windows-gated. Open wiring question: squeeze + trigger is both the teleport gesture (M3) and the object-context gesture (M5.1); the app routing must decide by aim target.
- [x] M10.5 chat log search / filter (Dec 4, 2026): `ChatLogFilter` (filter the M4 chat log by text — case-insensitive substring over sender + text, newest first, the unread badge unaffected by the filter — logic half only) — `include/linkpoint_oculus/xr_chat_filter.h` + `src/xr_chat_filter.cpp`, harness 5347 checks, 0 failures (106 new) — see docs/M10-CHAT-FILTER.md. Pure shell presentation on the M4 log; sending chat waits on the `lp_*` chat surface. The Filament leg drawing the filtered rows is Windows-gated. The Search row + M6 keyboard wiring on the chat panel landed as M11.4 (Dec 4, 2026) — see docs/M11-CHAT-SEARCH.md.
- [x] M10.6 session summary — end-of-session stats from the subsystems that already exist (M8.6 play time, M4 messages, M9.4 gestures, M8.4 teleports), one block for the mirror window at logout — `include/linkpoint_oculus/xr_session_summary.h` + `src/xr_session_summary.cpp`, harness 5465 checks, 0 failures (118 new) — see docs/M10-SESSION-SUMMARY.md. The counts are kept as the app forwards the events (a live read would undercount: the M4 log caps and prunes, the gesture player holds only the playing gesture, the teleport history is a capped back-stack); history navigation is never counted as a teleport. Pure shell state. The Win32 leg painting the block at logout is Windows-gated.
- [x] M10.7 name-tag display options — shell preferences on the M4 roster (show / hide name tags, distance cutoff, speaking highlight), wired to the M7.1 settings panel pattern — `include/linkpoint_oculus/xr_nametag.h` + `src/xr_nametag.cpp` + `include/linkpoint_oculus/xr_nametag_panel.h` + `src/xr_nametag_panel.cpp`, harness 5617 checks, 0 failures (152 new) — see docs/M10-NAMETAG.md. The options' cutoff replaces the roster config's via the new `SocialRoster::nametag_visible_at()`; the panel is its own four-row panel on the M7.1 pattern (the settings panel's seven-row contract is landed). Pure shell presentation; the Filament leg drawing the tags is Windows-gated. Persistence is a follow-up (the M6.2 pattern). **The M10 queue is now complete.**

## In scope for M11 (deferred wiring & persistence)

M10 is complete. M11 is the queue of follow-ups the earlier queues explicitly deferred: the wiring between pieces that already exist, and the persistence the polish pass named but did not land. Full queue in docs/M11-DEFERRED.md.

- [x] M11.1 input routing — squeeze+trigger disambiguation by aim target (Dec 4, 2026): `SqueezeTriggerRouter` (one decision per gesture — object -> menu, UI panel -> click, empty -> teleport — target latched at the squeeze press) — `include/linkpoint_oculus/xr_router.h` + `src/xr_router.cpp`, harness 5690 checks, 0 failures (73 new) — see docs/M11-INPUT-ROUTING.md. Answers the open wiring question carried in docs/M10-HELP.md. Pure shell routing on state the seams already produce; the Filament leg feeding the real aim ray is Windows-gated; sit / pay execution behind the menu stays base-gated.
- [x] M11.2 name-tag options persistence (Dec 4, 2026): `NameTagOptionsStore` (nametag_options.txt on the M6.2 store pattern — three key=value lines, malformed lines ignored, setters gate every value, write-through on success) — `include/linkpoint_oculus/xr_nametag_store.h` + `src/xr_nametag_store.cpp`, harness 5723 checks, 0 failures (33 new) — see docs/M11-NAMETAG-PERSISTENCE.md. Pure shell preferences; the panel / mirror-window leg binding the store is Windows-gated.
- [x] M11.3 play-time session wiring (Dec 4, 2026): `PlayTimeSession` (the M8.6 store + clock joined — the persisted total seeds the clock at construction, every finished session's elapsed is written back at stop) — `include/linkpoint_oculus/xr_play_time_session.h` + `src/xr_play_time_session.cpp`, harness 5807 checks, 0 failures (84 new) — see docs/M11-PLAY-TIME-SESSION.md. Pure shell timekeeping; no grid traffic.
- [x] M11.4 chat panel search row + keyboard wiring (Dec 4, 2026): the M10.5 follow-up — a Search row on the M9.1 chat panel that opens the M6 keyboard, the typed query feeding the M10.5 filter via `ChatPanel::apply_search_query()`, the filtered rows replacing the panel rows while the filter is live — `include/linkpoint_oculus/xr_chat_panel.h` + `src/xr_chat_panel.cpp`, harness 5954 checks, 0 failures (147 new) — see docs/M11-CHAT-SEARCH.md. Pure shell presentation on the M4 log + M6 keyboard; sending chat waits on the `lp_*` chat surface. The Filament leg drawing the panel is Windows-gated; the in-VR clear gesture is not designed yet (`clear_search()` is the app-callable path).
- [x] M11.5 panel manager (Dec 4, 2026): `PanelManager` (one open panel at a time — opening a panel closes the one already open, Close closes it, the app holds which panel is open as state; registration hides the panel, current() reconciles against panels that hide themselves, ChatPanel registered through its show()/hide() so opening it still marks the log read; LogoutFlow and ObjectContextMenu stay outside by design — mode / object at open time) — `include/linkpoint_oculus/xr_panel_manager.h` + `src/xr_panel_manager.cpp`, harness 6064 checks, 0 failures (110 new) — see docs/M11-PANEL-MANAGER.md. Pure shell state on the panels that already exist; the Filament leg drawing the panels is Windows-gated.
- [x] M11.6 mirror status voice line (Dec 4, 2026): the M7.3 block gains a sixth line — mic state (M10.2) + chat scope (M9.6) + speaking count from the M4 roster (`SocialRoster::speaking_count()`, `MirrorStatus::voice_line()`, three new optional trailing pointers on `MirrorStatus`) — harness 6116 checks, 0 failures (52 new) — see docs/M11-VOICE-LINE.md. Pure shell presentation; the Win32 leg painting the block is Windows-gated.
- [x] M11.7 teleport panel history rows (Dec 4, 2026): Back / Forward rows on the M7.5 panel from the M8.4 history — Home / landmark teleports record their departure, Back / Forward step it with their own event kinds (`kWentBack` / `kWentForward`), never recorded — `include/linkpoint_oculus/xr_teleport_panel.h` + `src/xr_teleport_panel.cpp`, harness 6245 checks, 0 failures (129 new) — see docs/M11-TELEPORT-HISTORY.md. Pure shell wiring between the panel and the history; the move stays local only until the core agent-update path exists. The Filament leg drawing the panel is Windows-gated. **The M11 queue is now complete.**

## In scope for M12 (the app that owns the wiring)

M11 is complete. M12 is the queue that finishes the wiring job: the VrApp object that owns the session lifecycle and the per-frame heartbeat, so main.cpp and the Win32 leg stop driving five subsystems in the right order by hand and the app itself knows what each frame did. Full queue in docs/M12-APP.md.

- [x] M12.1 VrApp session lifecycle + per-frame tick (Dec 4, 2026): `VrApp` (the play-time session + idle tracker required, the resumer / panel manager / mirror status optional — `start_session()` / `stop_session()` in the M7.4 teardown order, `tick()` as the per-frame heartbeat with away / returned forwarded as the app's events, `status_block()` reading the mirror block live) — `include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`, harness 6354 checks, 0 failures (109 new) — see docs/M12-APP-LIFECYCLE.md. Pure shell lifecycle on subsystems that already exist. The Win32 leg calling tick() once per frame and the frame-loop leg are Windows-gated.
- [x] M12.2 per-frame input routing (Dec 4, 2026): `FrameInput` — one tick joining the M3 input seam, the M11.1 router, the M3 laser-pointer UI, the M5.1 picker, and the M3 rig (one router decision per hand, executed by the subsystem that owns it, the seam's raw teleport fire masked to the router's decision, one teleport per frame) — `include/linkpoint_oculus/xr_frame_input.h` + `src/xr_frame_input.cpp`, harness 6545 checks, 0 failures (191 new) — see docs/M12-INPUT-ROUTING.md. Pure shell routing on state the seams already produce; the Filament leg feeding the real aim ray is Windows-gated.
- [x] M12.3 keyboard submit dispatch (Dec 4, 2026): `KeyboardDispatch` — one submit target per keyboard opening (chat draft vs search query), the submitted text dispatched to the chat log or the chat filter, never both, never neither — `include/linkpoint_oculus/xr_keyboard_dispatch.h` + `src/xr_keyboard_dispatch.cpp`, harness 6674 checks, 0 failures (129 new) — see docs/M12-KEYBOARD-DISPATCH.md. Pure shell dispatch; sending chat waits on the `lp_*` chat surface.
- [x] M12.4 new chat message → toast (Dec 4, 2026): `ChatToastNotifier` (incoming non-self messages post M8.1 toasts, truncated like panel rows, stamp-anchored seen tracking, `missed_messages()` latch, `resync()`), harness 6828 checks, 0 failures (154 new) — see docs/M12-CHAT-TOAST.md. Pure shell presentation; the Filament leg drawing the toasts is Windows-gated.
- [x] M12.5 onboarding gate at startup (Dec 4, 2026): `OnboardingGate` (fail-closed until `startup()` decides; a Skip opens the gate for the session only, the next launch offers onboarding again; completion persisted across restarts) — `include/linkpoint_oculus/xr_onboarding_gate.h` + `src/xr_onboarding_gate.cpp`, harness 6923 checks, 0 failures (95 new) — see docs/M12-ONBOARDING-GATE.md. Pure shell lifecycle on the M7.6 flow + the M1 ToS record; the Win32 leg asking the gate before login is Windows-gated.
- [x] M12.6 diagnostics flush at logout (Dec 4, 2026): the
  M7.4 teardown gains the M1 flush — both teardown owners
  request it last via the hook pattern
  (`LogoutFlow::confirm()` step `diagnostics_flushed`,
  `VrApp::stop_session()` event
  `kDiagnosticsFlushRequested`), on the background thread
  the shell already uses at launch; harness 6992 checks, 0
  failures (69 new) — see docs/M12-DIAGNOSTICS-FLUSH.md.
  Delivery still waits on the ingest endpoint; the Win32
  leg wiring the hooks to `flush_reports_async()` is the
  next chunk.
- [x] M12.7 mirror status live assembly per frame (Dec 4,
  2026): the app refreshes the M7.3 block (including the
  M11.6 voice line) once per tick and hands the mirror
  window the fresh block — `VrApp::cached_status_block()`
  / `status_block_time_s()`, the refresh once per
  successful tick, a block refusal keeping the last good
  block, a live read never moving the cache, a successful
  stop clearing it — harness 7037 checks, 0 failures
  (45 new) — see docs/M12-MIRROR-STATUS-LIVE.md. Pure
  shell presentation; the Win32 leg painting the cached
  block is Windows-gated. **The M12 queue is now
  complete.**

## In scope for M13 (the app owns the session)

M12 is complete. M13 finishes the wiring job: the app
owns the remaining session wiring — the pieces the app
still does not drive and main.cpp (or the Win32 leg)
still would have to join by hand. Full queue in
docs/M13-APP.md.

- [x] M13.1 session summary at logout (Dec 4, 2026):
  `VrApp` owns the M10.6 session summary — it forwards
  the session's events (chat messages, gestures played,
  genuine new teleports) to the summary, and a
  successful stop snapshots the summary's block while
  the clock is still running and keeps it as the
  post-logout block for the mirror window, then resets
  the counters so the next session starts at 0 —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7112 checks, 0 failures (75 new)
  — see docs/M13-SESSION-SUMMARY.md. Pure shell lifecycle on
  subsystems that already exist. The Win32 leg printing
  the stopped block at logout is Windows-gated.
- [x] M13.2 friends panel → avatar details open chain
  (Dec 4, 2026): when the M8.3 friends panel emits
  kFaced, the app opens the M9.2 avatar details panel
  for that avatar through the panel manager — the
  details panel is the one panel that opens for a
  specific avatar, so the app carries the id across
  the open the way the M11.1 router carries the
  object across the menu — `include/linkpoint_oculus/
  xr_app.h` + `src/xr_app.cpp`, harness 7202 checks,
  0 failures (90 new) — see
  docs/M13-AVATAR-DETAILS-CHAIN.md. The face turn
  stays local only until the core agent-update path
  exists; the mute toggle on the details panel is
  local only until the `lp_*` presence surface
  exists. The Filament leg drawing the panels is
  Windows-gated.
- [x] M13.3 panel registration owned by the app
  (Dec 4, 2026): the app registers the thirteen plain
  in-VR panels it knows with the panel manager at
  session start — chat through the show/hide form, so
  opening it still marks the log read — so the one-open
  invariant holds from the first frame; a panel already
  registered is skipped, so a stop / start registers
  nothing twice; the details panel wired only through
  the struct fills the open chain too —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7293 checks, 0 failures
  (91 new) — see docs/M13-PANEL-REGISTRATION.md.
  LogoutFlow and ObjectContextMenu stay outside by
  design. The Win32 leg painting the panels is
  Windows-gated.
- [x] M13.4 VrApp startup: onboarding gate before first
  session (Dec 4, 2026): the app owns `startup()` — it runs
  the M12.5 onboarding gate, and `start_session` refuses
  until the gate is open (fail-closed until `startup()`
  decides), so the Win32 leg cannot start a session past an
  unanswered first-run walkthrough by calling `start_session`
  first; a Skip opens the gate for the session only, the next
  launch offers onboarding again, a persisted completion means
  startup skips straight to login —
  `include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`,
  harness 7370 checks, 0 failures (77 new) — see
  docs/M13-STARTUP.md. The gate's `update()` after flow clicks
  is still caller-driven (a follow-up); the Win32 leg calling
  the app's `startup()` at launch is Windows-gated.
- [x] M13.5 per-frame chat-toast polling (Dec 4, 2026):
  the app owns the M12.4 notifier's poll — `tick()` drains
  the chat log into the toast queue once per frame, the
  toasts it posted are forwarded as the app's own
  kToastPosted events, and the notifier's
  missed_messages() latch is visible through
  `missed_chat_messages()`; a poll refusal never fails a
  frame — `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7452 checks, 0 failures (82
  new) — see docs/M13-CHAT-TOAST-POLL.md. The app does
  not resync the notifier at session start (a follow-up);
  the Win32 leg calling `tick()` once per frame and the
  mirror window printing the latch are Windows-gated.
- [x] M13.6 keyboard openings owned by the app (Dec 5, 2026):
  the app owns the M6 keyboard's openings — opening for a
  chat draft (the M9.1 Type row) or a search query (the
  M11.4 Search row) arms the M12.3 dispatch target and
  shows the keyboard in one call, and closing it disarms
  the target without routing, so the panel rows stop arming
  the dispatch by hand and a submit can never land on the
  wrong target because the last opener forgot to re-arm it;
  a stop disarms the opening too, so a stale target never
  survives logout — `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7582 checks, 0 failures (130
  new) — see docs/M13-KEYBOARD-OPENINGS.md. The submit
  itself stays the dispatch's, driven by the keyboard's
  kSubmitted event; the Filament leg drawing the keyboard
  panel is Windows-gated. **The M13 queue is now complete.**

## In scope for M14 (the app owns the leftovers)

M13 is complete. M14 is the queue of follow-ups the
earlier queues explicitly deferred: the pieces the app
still does not drive and main.cpp (or the Win32 leg)
still would have to join by hand. Full queue in
docs/M14-APP.md.

- [x] M14.1 chat-toast resync at session start
  (Dec 5, 2026): `start_session` resyncs the wired
  M12.4 notifier, so the toast stream starts fresh at
  the log's current end — a log that already holds
  history never toasts old chat as if it just arrived,
  and a missed-messages latch from the last session is
  cleared instead of surviving into the new one —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7620 checks, 0 failures
  (38 new) — see docs/M14-RESYNC.md. Pure shell
  lifecycle on a subsystem that already exists. The
  mirror window printing the cleared latch is
  Windows-gated.
- [x] M14.2 onboarding gate update driven by the app:
  `tick()` calls the wired M12.5 gate's `update()` once
  per tick that passes validation — before the session
  check, so the frame loop's ticks during onboarding
  drive the gate open the moment the flow hides, and
  once per successful tick while a session runs; a
  refused update never fails a frame, the way a refused
  notifier poll never does. The Win32 leg calling
  `tick()` once per frame is Windows-gated — see
  docs/M14-GATE-UPDATE.md. Harness 7676 checks, 0
  failures (56 new).
- [x] M14.3 chat search clear owned by the app
  (Dec 5, 2026): `VrApp::clear_chat_search()` clears
  the M10.5 filter on the chat panel and, when the
  keyboard is open for a search, closes the M13.6
  opening too, so the in-VR clear path is one app call;
  a clear while the keyboard is open for a chat draft
  leaves the keyboard alone — the in-VR clear gesture
  itself is still not designed, this is the
  app-callable path the gesture will call —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7750 checks, 0 failures
  (74 new) — see docs/M14-SEARCH-CLEAR.md.
- [x] M14.4 mic state owned by the app (Dec 5, 2026):
  `VrApp` takes an optional trailing `MicState*` and
  owns the M10.2 mic — mute toggle, talk-button hold,
  and mode switch as app calls, the mic's own events
  forwarded as the app's. The calls do not require a
  session running and never move the app's clock floor:
  the mic is process state, not session state, and a
  stop never touches it — `include/linkpoint_oculus/
  xr_app.h` + `src/xr_app.cpp`, harness 7845 checks, 0
  failures (95 new) — see docs/M14-MIC-STATE.md. No
  audio capture; the transport stays a base/core
  question (M5.6).
- [x] M14.5 chat scope owned by the app (Dec 5, 2026):
  `VrApp` takes an optional trailing `ChatScopeSelector*`
  (the panel already registers through `VrAppPanels`) and
  owns the M9.6 scope — set / read / `ready_to_send()` as
  app calls, the change emitted as the app's own
  `kChatScopeChanged` / `kChatScopeTargetChanged` event
  (the selector's `set_*` paths emit nothing themselves);
  the sets require a session running, the reads never do,
  and a stop never resets the scope — `include/
  linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`, harness
  7954 checks, 0 failures (109 new) — see
  docs/M14-CHAT-SCOPE.md. Sending with a scope still
  waits on the `lp_*` chat surface in linkpoint-base.
- [x] M14.6 gesture play owned by the app (Dec 5, 2026):
  `VrApp` takes an optional trailing `GesturePlayer*` and
  owns the M9.4 player — play / stop at the app clock,
  driven from the M10.1 picker panel, and `tick()`
  advances the player so a one-shot gesture finishes
  on a frame and the finish is forwarded as the app's
  own event; since M17.4 the watch notes the play to
  the M10.6 summary (`play_gesture()` at call time,
  `tick()` for the panel-driven starts). A stop ends a
  gesture still playing. Sending a gesture to the grid
  still waits on the `lp_*` animation surface — `include/
  linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`, harness
  8063 checks, 0 failures (109 new) — see
  docs/M14-GESTURE-PLAY.md. **The M14 queue is now complete.**

## In scope for M15 (the app owns the session-adjacent state)

M14 is complete. M15 is the queue of the next layer of
follow-ups: the session-adjacent state the app still does
not drive — the readouts and panels whose state the app
already touches on the way through a session. Full queue in
docs/M15-APP.md.

- [x] M15.1 typing indicator owned by the app
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `TypingIndicator*` and owns the M9.5 indicator — the
  wearer's typing fed from the keyboard draft after every
  keystroke and after a submit / dismiss, the remote
  typers marked and cleared as app calls, `tick()`
  pruning the indicator once per frame so a remote typer
  expires on a frame at the exact expiry time, and a stop
  clearing the indicator silently so no typer survives
  into the next session — `include/linkpoint_oculus/
  xr_app.h` + `src/xr_app.cpp`, harness 8170 checks, 0
  failures (107 new) — see docs/M15-TYPING.md. Pure shell
  lifecycle on a subsystem that already exists. The Win32
  leg feeding the local keystroke and the core typing
  feed are Windows-gated / base-gated.
- [x] M15.2 name-tag options owned by the app
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `NameTagOptionsStore*` and owns the M10.7 options
  through it — show / hide, the distance cutoff, and the
  speaking highlight as app calls, persisted
  write-through on every change, so the wearer's choices
  survive a relaunch; the calls need no session running
  and move no clock, and a stop never touches them —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 8259 checks, 0 failures (89
  new) — see docs/M15-NAMETAG.md. The queue text named a
  bare `NameTagOptions*`, but only the store's setters
  save, so the app takes the store. The Filament leg and
  the panel-to-store wiring are Windows-gated / leg
  follow-ups.
- [x] M15.3 canned phrases owned by the app
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `CannedPhrasesPanel*` and owns the M10.3 phrases —
  `use_canned_phrase()` applies a phrase row as an app
  call (draft insert or direct send to the log, per the
  panel's target), `set_canned_phrase_target()` switches
  the target as an app call (no session, no clock — a
  preference that survives logout), the panel's events
  are forwarded as the app's, and the panel fills from
  `VrAppPanels` when no trailing panel is given —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 8352 checks, 0 failures (93
  new) — see docs/M15-CANNED-PHRASES.md. Sending a
  phrase to the grid still waits on the `lp_*` chat
  surface.
- [x] M15.4 mute panel owned by the app (M9.3 panel —
  unmute one / unmute-all as app calls, no session
  required, no clock moved; direct panel actions, not
  row clicks, so they reach past-cap avatars and work
  while the panel is hidden — `include/linkpoint_oculus/
  xr_app.h` + `src/xr_app.cpp`, harness 8412 checks, 0
  failures (60 new) — see docs/M15-MUTE-PANEL.md.
  Grid-side block / mute still waits on the `lp_*`
  presence surface.
- [x] M15.5 voice level meter owned by the app (M9.7
  meter — the wearer's mic level fed as an app call,
  live levels read as one app call — `include/
  linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`,
  harness 8490 checks, 0 failures (78 new) — see
  docs/M15-VOICE-LEVELS.md. The levels themselves
  still wait on the `lp_*` voice surface.)
- [x] M15.6 diagnostics auto-send owned by the app (Dec 5,
  2026): `VrApp` takes optional trailing
  `DiagnosticsPrefs*` + `DiagnosticsReporter*` and owns
  the M1 toggle as an app call — one call moves the
  persisted choice (write-through) and the live reporter
  flag, `startup()` applies the persisted value to the
  reporter too; harness 8542 checks, 0 failures (52
  new) — see docs/M15-DIAGNOSTICS-AUTO-SEND.md. **The
  M15 queue is now complete.**

## In scope for M16 (the app owns the leftovers the earlier queues named)

M15 is complete. M16 is the queue of the layer after
that: the leftovers the earlier queues explicitly
deferred — the persistence one preference still lacks,
the panel whose clicks and the app's calls cannot be
wired at once, the custom phrases the fixed table never
held, and the three per-frame prunes the frame loop
still drives by hand. Full queue in docs/M16-APP.md.

- [x] M16.1 mic state persistence owned by the app
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `MicStateStore*` and owns the M10.2 follow-up —
  `mic_state.txt` on the M6.2 store pattern, `startup()`
  applying the persisted muted + mode to the wired mic,
  the app's mic set calls writing through on success;
  the talk hold is never persisted and a stop never
  touches the store — harness 8619 checks, 0 failures
  (77 new) — see docs/M16-MIC-PERSISTENCE.md.
  No audio capture; the transport stays a base/core
  question (M5.6).
- [x] M16.2 name-tag panel wired to the store (the
  M15.2 follow-up: the panel takes a
  `NameTagOptionsStore*`, so a panel click persists
  exactly like an app call — harness 8649 checks, 0
  failures (30 new) — see
  docs/M16-NAMETAG-PANEL.md).
- [x] M16.3 custom canned phrases (Dec 5, 2026 — the
  M10.3 follow-up: the wearer's own phrases in a
  `CustomPhrasesStore` on the M6.2 pattern, merged with
  the fixed eight on the M10.3 panel, added / renamed /
  removed as app calls through the panel, persisted
  write-through — harness 8804 checks, 0 failures
  (155 new) — see docs/M16-CUSTOM-PHRASES.md).
- [x] M16.4 toast queue expiry owned by the app
  (Dec 5, 2026 — `tick()` ticks the wired notifier's
  queue once per frame, so an expired toast leaves on a
  frame; a refused queue tick never fails a frame —
  harness 8840 checks, 0 failures (36 new) — see
  docs/M16-TOAST-EXPIRY.md).
- [x] M16.5 chat log retention prune owned by the app
  (Dec 5, 2026 — `tick()` prunes the wired notifier's
  log once per frame, so the M4 300 s window actually
  runs; the poll ran first, so a pruned line was already
  drained, and the missed-messages latch now fires on a
  retention drop the way it did on the cap — harness
  8880 checks, 0 failures (40 new) — see
  docs/M16-CHAT-LOG-PRUNE.md).
- [x] M16.6 roster staleness prune owned by the app
  (Dec 5, 2026 — `tick()` prunes the wired roster
  once per frame; the fill rule is the item's own
  landing decision — it fills from the first wired
  panel that holds one, in `VrAppPanels` order:
  friends, then mute, then the scope selector, then
  the avatar details panel, trailing argument wins;
  the meter's roster never fills (const) — harness
  8952 checks, 0 failures (72 new) — see
  docs/M16-ROSTER-PRUNE.md). **The M16 queue is now
  complete.**

## In scope for M17 (the app owns the last joins the earlier queues named)

M16 is complete. M17 is the queue of the layer after
that: the leftovers the earlier queues explicitly
deferred — the radar refresh the rig-wiring follow-up
left open, the toast decision the chat-toast poll left
open, the three summary watches the session summary
left open, and the mute toggle the friends panel
deferred. Full queue in docs/M17-APP.md.

- [x] M17.1 radar refresh owned by the app
  (Dec 5, 2026): `VrApp` takes optional trailing
  `AvatarRig*` + `NearbyRadar*` and `tick()` refreshes
  the wired radar once per frame with the rig's head
  pose, after the roster prune; the rig fills from the
  first wired panel that holds one, in `VrAppPanels`
  order (teleport, friends, region, scope selector,
  avatar details), trailing wins, the radar never
  fills; a refused refresh never fails a frame —
  harness 9019 checks, 0 failures (67 new) — see
  docs/M17-RADAR-REFRESH.md.
- [x] M17.2 toast suppression while the chat panel is
  open (Dec 5, 2026): the M13.5 follow-up decision —
  suppress, the wearer is already reading the chat,
  so the poll marks new lines seen instead of posting
  them — harness 9116 checks, 0 failures (97 new) —
  see docs/M17-TOAST-SUPPRESSION.md.
- [x] M17.3 session summary chat watch owned by the
  app (Dec 5, 2026 — the M13.1 follow-up: `tick()` notes
  newly-seen log lines into the wired summary, so the
  caller stops calling `note_message()` by hand; the
  watch keeps a stamp watermark of its own because the
  queue text's `seen_count()` tail breaks on the resync
  branch — harness 9273 checks, 0 failures (157 new) —
  see docs/M17-SUMMARY-CHAT-WATCH.md).
- [x] M17.4 session summary gesture watch owned by
  the app (Dec 5, 2026 — the second M13.1 watch:
  `tick()` notes gestures from the player events it
  already forwards, so the caller stops calling
  `note_gesture()` by hand; the watch has two halves
  because the queue text's sketch breaks on
  panel-driven starts, which never reach the app's
  forwarded events — `play_gesture()` notes at call
  time and `tick()` notes the panel-driven starts from
  the player's leftover events — harness 9357 checks,
  0 failures (84 new) — see
  docs/M17-SUMMARY-GESTURE-WATCH.md).
- [x] M17.5 session summary teleport watch owned by
  the app (Dec 20, 2026 — the third M13.1 watch:
  `tick()` drains the wired teleport panel's events
  and notes a genuine teleport into the summary, so
  the caller stops calling `note_teleport()` by hand;
  the watch consumes the buffer via the new
  `clear_events()`, so an identical repeat teleport
  still counts — harness 9427 checks, 0 failures
  (70 new) — see docs/M17-SUMMARY-TELEPORT-WATCH.md).
- [x] M17.6 friends panel mute toggle (Dec 20, 2026
  — the M8.3 deferred decision, landed on the details
  panel the friends click opens, not a u-zone split
  of the friends row: the click carries the release
  u/v, not the press; `toggle_mute()` /
  `mute_avatar()` drive the details subject and
  forward `kAvatarMuted` / `kAvatarUnmuted` —
  harness 9476 checks, 0 failures (49 new) — see
  docs/M17-FRIENDS-MUTE-TOGGLE.md). **M17 is now
  complete.**

## In scope for M18 (the last app-ownable gap)

M17 is complete. The M18 survey found the
named-follow-up well nearly dry — everything left is
base-gated, Windows/leg-gated, or Joe's call — so M18
is one item long, stated plainly. Full queue in
docs/M18-APP.md.

- [x] M18.1 play-time line on the mirror status
  block (Dec 20, 2026): `MirrorStatus` takes an
  optional trailing `SessionClock*`; `block()` gains
  a seventh line, last after voice (`play: in-world
  1:23:45, total 5:01:03`, `play: no data` unwired),
  never a warning — harness 9483 checks, 0 failures
  (7 new) — see docs/M18-PLAY-TIME-LINE.md.

## In scope for M19 (the first Windows build runs in CI)

M18 is complete. The first Windows build never needed a
Rift, only MSVC — GitHub Actions has that, so M19 stops
treating it as hardware-gated and prepares everything
for it. Full queue in docs/M19-CI.md.

- [x] M19.1 CI: Windows + Linux build and harness
  (Dec 20, 2026): `.github/workflows/ci.yml` builds the
  real viewer on `windows-latest` (MSVC) and the console
  entry on `ubuntu-latest`, runs the probe harness
  through ctest on both, and uploads the Windows
  executable as an artifact. Audit fixes in the same
  commit: the mock base builds on every platform and
  ctest passes its path on Windows too (four harness
  blocks read `argv[1]` unguarded and now skip honestly
  without it), `WINDOWS_EXPORT_ALL_SYMBOLS` on the mock
  so its `lp_*` symbols resolve from a Windows DLL, and
  `UNICODE`/`_UNICODE` on the viewer target so the MSVC
  linker picks the `wWinMain` entry. No OpenXR SDK, no
  Rift and no real DLL on the runner —
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand; a green Windows job retires
  UNVERIFIED-ON-WINDOWS for compilation and the harness
  only.
- [x] M19.2 OpenXR SDK in CI (Dec 20, 2026): the
  workflow builds the Khronos loader from the pinned,
  sha256-verified 1.1.65 SDK source and configures
  with `LINKPOINT_OCULUS_REQUIRE_OPENXR=ON`, so the
  real `xr_probe.cpp` path compiles and links on both
  runners and a silent fallback to the stub fails
  configure. CMake copies `openxr_loader.dll` beside
  the Windows executables and the artifact ships it.
  Local Linux proof against the same SDK: harness
  9481/0, probe honestly absent with no runtime.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.
- [x] M19.3 stereo capability probe (Dec 20, 2026):
  a present probe now also enumerates what M2 session
  creation needs — view configurations (primary-stereo
  selected, mono-only reported, never faked), the
  stereo configuration's per-view recommended/max
  image rects, its environment blend modes (opaque
  selected), and whether `XR_KHR_vulkan_enable` is
  offered — and the mirror status line carries the
  summary. Reporting only: no extension enabled, no
  session created. Pure selection/summary helpers are
  harness-pinned in both builds; the enumerations
  compile against the pinned SDK locally and in CI
  and answer honestly absent with no runtime.
  UNVERIFIED-ON-HEADSET stands until a Rift runtime
  answers them — see docs/M19-CI.md.
- [x] M19.4 Vulkan graphics requirements (Dec 20,
  2026): when `XR_KHR_vulkan_enable` is offered the
  probe instance enables it and
  `xrGetVulkanGraphicsRequirementsKHR` reports the
  runtime's Vulkan API version range — the call the
  spec requires before a Vulkan session, and the last
  capability leg M2 session creation was missing.
  `probe_ready_for_vulkan_session` is the gate: every
  leg (stereo, two views, opaque, extension, reported
  requirements) must be runtime-answered. Still no
  session created. UNVERIFIED-ON-HEADSET stands —
  see docs/M19-CI.md.
- [x] M19.5 Vulkan required-extension lists (Dec 20,
  2026): the probe also fetches the runtime's required
  Vulkan instance/device extension lists
  (`xrGetVulkanInstanceExtensionsKHR` /
  `xrGetVulkanDeviceExtensionsKHR`, two-call, bounded,
  each list independently reported-or-named-failed).
  `probe_ready_for_vulkan_session` now requires both
  lists reported as well — M2 must enable exactly what
  the runtime names on its VkInstance/VkDevice, so
  "not asked" blocks the gate and "answered: none"
  passes it. Still no Vulkan instance, no session.
  UNVERIFIED-ON-HEADSET stands — see docs/M19-CI.md.
- [x] M19.6 Vulkan session plan (Dec 20, 2026): the pure
  `vulkan_session_plan` module turns a gate-passing probe
  into M2's exact session inputs — requested Vulkan API
  version (preferred 1.3 clamped into the runtime range,
  out-of-shell-window ranges block by name), merged
  required+shell extension lists (deduped, invalid names
  named), graphics queue family (dedicated graphics
  preferred over universal), per-eye swapchain extents
  (recommended clamped to reported max) — or names every
  blocker, gate legs individually. No Vulkan instance, no
  session yet. UNVERIFIED-ON-HEADSET stands — see
  docs/M19-CI.md.

- [x] M19.7 Vulkan loader probe (Dec 20, 2026): the
  system Vulkan loader (`vulkan-1.dll` / `libvulkan.so.1`,
  dynamically loaded, no Vulkan headers) is enumerated for
  its instance API version and instance extensions, and
  the M19.6 plan is evaluated against it — absent loader,
  too-old loader API, and each missing instance extension
  named before `vkCreateInstance` can fail opaquely on a
  headset PC. Startup reports the loader line beside the
  XR/base lines. No instance created yet; device
  extensions need a physical device. UNVERIFIED-ON-HEADSET
  stands — see docs/M19-CI.md.

- [x] M19.8 Vulkan instance probe (Dec 20, 2026): the
  M19.6 plan + M19.7 loader evaluation now feed a real
  `vkCreateInstance` — dynamically loaded, no Vulkan headers,
  create-info structs spelled locally with size asserts —
  created and destroyed immediately as a probe, only when
  the plan is ready and the loader evaluation is clear;
  blocked inputs are named and never attempted, `VkResult`
  failures reported by name/number. Startup reports the
  outcome (today: not attempted, no ready plan). No physical
  device, `VkDevice`, session, or swapchain yet.
  UNVERIFIED-ON-HEADSET stands — see docs/M19-CI.md.
- [x] M19.9 Vulkan physical-device selection probe
  (Dec 21, 2026): breaks the M19.8 chicken-and-egg — the
  plan blocks on unreported queue families until a device is
  enumerated, but enumeration needs an instance. The device
  probe builds instance inputs tolerating ONLY that blocker
  (every other plan/loader blocker still blocks, named),
  creates the instance, enumerates physical devices with
  properties/queue families/device extensions (bounded,
  structs spelled locally, no Vulkan headers), and selects
  the best device for the plan — graphics queue family, API
  at least the plan's, every required device extension
  present; discrete over integrated over virtual/CPU/other,
  ties earliest, every rejection named — then destroys the
  instance. Startup reports the outcome beside the instance
  line. Still no `VkDevice`, session, or swapchain; the
  selection feeds the next leg's ready plan.
  UNVERIFIED-ON-HEADSET stands — see docs/M19-CI.md.


- [x] M19.10 Vulkan logical-device creation probe
  (Dec 21, 2026): extends the M19.9 `vulkan_device_probe`
  module one leg further — from the selected physical device
  + graphics queue family it builds the exact
  `VkDeviceCreateInfo` inputs (one queue at priority 1.0,
  exactly the plan's device extensions, no layers, no
  enabled features; both create-info structs spelled locally
  with 40/72-byte size asserts, no Vulkan headers), resolving
  `vkCreateDevice`/`vkDestroyDevice`/`vkGetDeviceQueue`
  alongside the M19.9 six before creating anything. Only a
  selected device with ready create inputs reaches
  `vkCreateDevice`; queue 0 of the graphics family is
  obtained and recorded, then device and instance are
  destroyed (RAII, device before instance). Blocked inputs,
  no usable device, and an unloadable loader are named, not
  attempted; a `VK_SUCCESS` with a null device handle is
  malformed, not success. Startup reports the outcome beside
  the physical-device line. Still no session or swapchain;
  next is the `xrCreateSession` leg consuming instance +
  device + queue (with the `xrGetVulkanGraphicsDeviceKHR`
  cross-check), the Filament seam, and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand
  — see docs/M19-CI.md.
- [x] M19.11 OpenXR Vulkan session probe (Dec 21, 2026):
  the `xrCreateSession` leg consuming every prior input alive
  together — XrInstance with `XR_KHR_vulkan_enable` + HMD
  system, the spec-required
  `xrGetVulkanGraphicsRequirementsKHR` on that instance, then
  the M19.10 device probe driven with an observer:
  `xrGetVulkanGraphicsDeviceKHR` cross-checks the runtime's
  graphics device against the selected physical device before
  `vkCreateDevice` (mismatch/unreported/not-enumerated blocks
  by name, both devices named; no reselection guessed), and
  with the VkDevice alive the session is created from an
  `XrGraphicsBindingVulkanKHR` mirror (48 B, type 1000025000)
  chained into `XrSessionCreateInfo` (32 B), then destroyed —
  teardown session, device, VkInstance, XrInstance. Pure
  inputs builder/cross-check/summary harness-pinned; startup
  reports the outcome beside the logical-device line (today
  not attempted: no runtime). Still no swapchain or frame
  loop; next is swapchain enumeration/creation, the Filament
  seam, and the `lp_*` surfaces. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.
- [x] M19.12 swapchain enumeration/creation probe (Dec 21,
  2026): inside the M19.11 session (new session-observer hook;
  empty = M19.11 unchanged), bounded two-call
  `xrEnumerateSwapchainFormats`, format chosen only via
  `choose_swapchain_format` over `kPreferredFormats` (runtime
  is the authority; no preferred format enumerated blocks by
  name, creation not attempted), `xrCreateSwapchain` once per
  eye from the plan extents (`valid_extent`-checked) and
  recommended sample counts clamped to the reported maximum,
  image counts enumerated (bounded), swapchains destroyed in
  reverse order before session teardown. Mirrors:
  `XrSwapchainCreateInfo` 64 B / type 9,
  `XrSwapchainImageVulkanKHR` 24 B / type 1000025001 (pinned
  1.1.65 headers). Startup reports the outcome beside the
  session line (today not attempted: no runtime). Still no
  frame loop or acquire/wait/release; next is the frame loop
  / Filament seam and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand
  — see docs/M19-CI.md.

- [x] M19.13 bounded frame cycle probe (Dec 21, 2026):
  inside the M19.12 swapchains (new swapchain-observer hook;
  empty = M19.12 unchanged; session live handles now carry the
  XrInstance for `xrPollEvent`), session-state events are
  polled with a hard bound (50 polls x 10 ms per phase — a
  startup probe never hangs waiting for a wearer),
  `xrBeginSession` runs only on READY with the primary-stereo
  configuration, then exactly one frame cycle: `xrWaitFrame`,
  `xrBeginFrame`, per-eye `xrAcquireSwapchainImage` +
  `xrWaitSwapchainImage` (finite 1 s timeout) +
  `xrReleaseSwapchainImage` only when `shouldRender`, and
  `xrEndFrame` with zero layers on every path after begin
  (nothing rendered yet — the projection layer is the
  Filament seam's). Exit is orderly and bounded:
  `xrRequestExitSession`, STOPPING makes `xrEndSession` legal,
  otherwise the session is destroyed begun and that is named.
  Mirrors verified against the pinned 1.1.65 headers
  (begin-info 24 B, frame-state 40 B, frame-end 40 B,
  acquire/wait/release 16/24/16 B, state-changed event 40 B).
  Startup reports the outcome beside the swapchain line
  (today not attempted: no runtime). Next is the Filament
  seam / projection layer and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand
  — see docs/M19-CI.md.

- [x] M19.14 reference space + xrLocateViews probe (Dec 21,
  2026): inside the M19.13 begun frame (new frame-observer
  hook; empty = M19.13 unchanged), reference spaces are
  enumerated (bounded, cap 16), LOCAL is preferred with VIEW
  as the named fallback (neither enumerated blocks by name,
  offered set listed; STAGE is not guessed), the space is
  created with the identity pose, and `xrLocateViews` runs
  for primary-stereo at the predicted display time. Views are
  validated (exactly two, orientation-valid flag, finite
  position, finite normalized orientation, finite FOV with
  left<right and down<up) and the space is destroyed before
  `xrEndFrame`/session teardown on every path. Mirrors
  verified against the pinned 1.1.65 headers
  (reference-space-create-info 48 B / type 37, view-locate-info
  40 B / 6, view-state 24 B / 11, view 64 B / 7, pose 28 B).
  Startup reports the outcome beside the frame line (today
  not attempted: no runtime). Still zero layers submitted,
  nothing rendered; next is the projection layer / Filament
  seam and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand
  — see docs/M19-CI.md.


- [x] M19.15 projection layer construction probe (Dec 21,
  2026): inside the M19.14 begun frame (new located-views
  observer hook; empty = M19.14 unchanged; frame live handles
  now carry the per-eye swapchains/extents/image counts), the
  `XrCompositionLayerProjection` is built live from the
  validated located views — per eye the located pose/FOV plus
  a sub-image naming that eye's swapchain at its full extent,
  offset 0,0, array index 0, layer flags 0 (opaque, matching
  the M19.3 blend selection). Pure builder blocks by name on
  a null space, non-two/invalid views (M19.14 validation
  re-run), non-two/null/duplicate swapchains, and zero or
  `XrRect2Di`-overflowing extents. Mirrors verified against
  the pinned 1.1.65 headers (rect 16 B, sub-image 32 B,
  projection-view 96 B / type 48, projection layer 48 B /
  type 35). The layer is deliberately NOT submitted: the
  swapchain images have never been written, and undefined
  contents do not go in front of a wearer — the Vulkan clear
  leg (image handles + device/queue plumbing) is next, then
  `xrEndFrame` carries the layer. Startup reports the outcome
  beside the locate line (today not attempted: no runtime).
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand
  — see docs/M19-CI.md.


- [x] M19.16 swapchain clear plumbing probe (Dec 21,
  2026): the handles a Vulkan clear needs now travel the
  whole live-handle chain — `VkDevice`/`VkQueue`/graphics
  queue family (device -> session -> swapchain -> frame;
  the queue handle itself is new in the device live
  handles) and the per-eye `VkImage` lists behind the
  `XrSwapchain`s (kept from enumeration, not just counted).
  Swapchains are now created with colour-attachment +
  transfer-dst usage (`XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT`
  0x10, verified against the pinned 1.1.65 headers;
  `vkCmdClearColorImage` is a transfer write). Inside the
  M19.14 begun frame the new `xr_swapchain_clear_probe`
  builds and validates the clear inputs (non-null
  device/queue, named family, both usage bits, chosen
  format, two eyes with non-null unrepeated image handles,
  positive extents, finite opaque clear colour) — and
  deliberately does NOT clear: the frame observer runs
  before `xrAcquireSwapchainImage`, and clearing an image
  the runtime has not handed over is invalid. Next leg
  moves the write between acquire/wait and release, then
  `xrEndFrame` carries the M19.15 layer. Startup reports
  the outcome beside the projection line (today not
  attempted: no runtime). 19 new harness checks; stub
  9752/0, SDK 9750/0. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.


- [x] M19.17 swapchain clear write probe (Dec 21, 2026):
  the write itself. New acquired-images observer hook in the
  frame leg (forwarded through locate-views; empty = earlier
  behaviour unchanged) runs only after BOTH eyes are acquired
  and waited and before either is released — a partial
  acquire never reaches it. There the clear probe records one
  command buffer (barrier UNDEFINED -> TRANSFER_DST_OPTIMAL,
  `vkCmdClearColorImage` per eye with the M19.16 colour,
  barrier TRANSFER_DST_OPTIMAL ->
  COLOR_ATTACHMENT_OPTIMAL for release), submits it on the
  graphics queue with a fence, and waits the fence (bounded
  1 s) before returning so release never races the clear;
  `images_cleared` counts only after the fence signals, and
  a fence timeout names itself and deliberately leaks the
  pool/fence rather than destroying in-use objects. Pure
  write-plan builder selects the acquired image per eye and
  blocks by name on blocked inputs, non-two/out-of-range
  indices, or both eyes selecting one image; Vulkan mirrors
  size-asserted (barrier 72 B, submit 72 B, pool/allocate/
  begin/fence 24/32/32/24 B), entry points resolved from the
  dynamically loaded loader before anything is created.
  Still zero layers submitted — next leg puts the M19.15
  projection layer in `xrEndFrame` over the cleared images,
  then the Filament seam / `lp_*` surfaces. Startup reports
  the outcome beside the projection line (today not
  attempted: no runtime). 8 new harness checks; stub
  9760/0, SDK 9758/0. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.

- [x] M19.18 projection layer submission probe (Dec 21,
  2026): the joined leg. In ONE frame, located views build
  the M19.15 layer while the reference space is kept alive
  past the locate observer (deferred `xrDestroySpace`, only
  on the validated path), the M19.17 clear writes both
  acquired images and waits its fence, both images are
  released, and the frame leg's new frame-end layer provider
  hands the layer to `xrEndFrame`; the space is destroyed
  in the provider cleanup after the `xrEndFrame` attempt on
  every path. Submission is gated by a pure decision
  builder — layer built, space alive, shouldRender, both
  images cleared with the fence signalled, both released —
  anything less ends the frame with zero layers and every
  blocker named; a null layer pointer likewise blocks.
  `layers_submitted` counts only a successful `xrEndFrame`
  carrying the layer. Startup reports the outcome beside
  the clear line (today not attempted: no runtime). 12 new
  harness checks; stub 9772/0, SDK 9770/0. Next is the
  Filament seam (real scene content over the clear) and
  the `lp_*` surfaces. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.
- [x] M19.19 bounded multi-frame submitted loop (Dec 21,
  2026): the M19.18 joined leg sustained. The frame leg
  takes a bounded loop target (1..90, pure-validated;
  default 1 keeps every earlier leg single-frame), drains
  events between frames, and stops early by name if the
  session leaves the running states or a frame call fails;
  aggregates count frames waited/begun/ended, shouldRender
  frames, images, and layers across the loop, while the
  provider now receives per-frame (not cumulative) release
  counts. Locate/clear/submit thread the target through
  with per-frame state resets, so no frame can inherit an
  earlier frame's validated views, clear fence, layer, or
  dead reference space. Startup sustains the submitted
  clear for 30 frames. 7 new harness checks; stub
  9779/0, SDK 9777/0. Next is the Filament seam (real
  scene content over the clear) and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.
- [x] M19.20 Filament seam plan (Dec 21, 2026): the
  least-proven seam settled against the pinned Filament
  1.81 headers. Texture import is OpenGL/Metal only (no
  VkImage import); the route is a custom
  VulkanPlatform subclass + VulkanSharedContext on the
  shell's VkDevice, one Filament swapchain per eye over
  the OpenXR images, acquire returning the shell-acquired
  index, present a no-op (xrEndFrame presents),
  platform-owned depth. New filament_seam_probe builds/
  validates that plan from the live handles inside the
  begun frame (VkInstance/VkPhysicalDevice/queue count
  now thread through the live-handle chain); the platform
  subclass shape is pinned in filament_platform.h
  (compiled only when Filament is linked; the 1.81
  release tarballs lack bluevk/BlueVK.h, so subclassing
  needs a Filament source build — named, not assumed).
  No Engine is created yet: Filament not linked blocks
  by name. Startup reports the seam line. 12 new harness
  checks; stub 9791/0, SDK 9789/0. Next is linking
  Filament (source build in CI) + Engine creation on the
  shared context, then scene content over the clear and
  the `lp_*` surfaces. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.
- [x] M19.21 Filament swapchain registry (Dec 21, 2026):
  the per-eye swapchain state machine behind the M19.20
  platform subclass, always compiled and harness-tested
  without Filament headers. The registry adopts a ready
  seam plan's bundles (a blocked plan configures nothing),
  creates exactly one live swapchain per eye (monotonic
  never-reused handles, extent must match the OpenXR
  images), hands Filament's acquire exactly the index the
  shell acquired from OpenXR once, requires present to
  name that index, surfaces an OpenXR recreation as
  hasResized/recreate (blocked while an image is pending),
  and keeps stale handles stale forever; every refusal
  names its blocker and changes nothing. Mutex-guarded
  for the shell/backend thread hand-off.
  XrFilamentPlatform is now a thin translation layer over
  it (eye token as the native-window pointer, bundle copy,
  null image-ready semaphore since the shell already
  waited the image, VK_ERROR_OUT_OF_DATE_KHR when
  resized, finished-drawing semaphore handed to the shell
  exactly once, no present-layout transition — xrEndFrame
  presents), syntax-checked against the pinned 1.81
  headers with a local bluevk stub. No Engine yet;
  Filament still not linked. 18 new harness checks; stub
  9809/0, SDK 9807/0. Next is linking Filament (source
  build in CI) + Engine creation on the shared context,
  then scene content and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.
- [x] M19.22 Filament Engine plan + lifecycle (Dec 21,
  2026): the Engine-creation leg's shell-owned half.
  filament_engine_plan builds/validates everything
  Engine::Builder will take from a seam plan + the
  registry — Vulkan backend, VulkanSharedContext fields
  (feature bools stay false until a leg proves the shell
  enabled them), shell-owned platform that must outlive
  the Engine (the 1.81 Engine.h lifetime rule), per-eye
  swapchain creation left-then-right, teardown
  swapchains -> Engine -> platform -> shell
  VkDevice/session — with every blocker named (blocked
  seam carries through incl. not-linked, null handles,
  queue family/index sanity, non-two eyes, registry not
  configured, live swapchains or a pending image
  preventing a build; hand-built seam plans are
  re-validated, not trusted). FilamentEngineLifecycle
  refuses double-create, destroy-without-create, partial
  swapchain creation, and destroy with live swapchains
  or a pending acquired image, changing nothing; a
  failed build() rolls back for retry. The
  Filament-facing XrFilamentEngine wrapper (compiled
  only under LINKPOINT_OCULUS_HAVE_FILAMENT) calls
  Builder().backend(VULKAN).platform(...).sharedContext
  (...).build(), per-eye createSwapChain with the eye
  tokens, and Engine::destroy in teardown order,
  syntax-checked against the pinned 1.81 headers with a
  local bluevk stub. CMake gains
  LINKPOINT_OCULUS_FILAMENT_DIR (default empty = today's
  not-linked behaviour; set-but-missing-headers fails
  configure loudly). Engine creation itself is not
  exercised — no Filament-linked build with a runtime
  has run. 17 new harness checks; stub 9826/0, SDK
  9824/0. Next is the Filament source build in CI
  (release tarballs lack bluevk) so the wrapper links
  and runs, then scene content and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.
- [x] M19.23 Filament-linked Windows CI (Dec 21, 2026):
  the wrapper now compiles and links against real
  Filament in CI, without a Filament source build. The
  new filament-windows job fetches the pinned 1.81.0
  Windows release tarball (sha256-verified, include/ +
  lib/ extracted) and supplements the prefix with
  libs/bluevk/include sparse-checked-out from the same
  v1.81.0 source tag — the bluevk + vendored vulkan/
  headers the release tarball omits (M19.20 finding) —
  then configures with LINKPOINT_OCULUS_FILAMENT_DIR
  alongside the OpenXR SDK, so XrFilamentPlatform and
  XrFilamentEngine compile against the real headers
  and link the real static libraries, and the harness
  runs in that build. CMake now also requires
  include/bluevk/BlueVK.h in the prefix (an
  unsupplemented release prefix fails configure naming
  it), searches release-nested library layouts, and
  links the Win32 system libraries bluegl needs. The
  harness references XrFilamentEngine under
  LINKPOINT_OCULUS_HAVE_FILAMENT (2 checks, that build
  only) so the linker cannot discard the wrapper object
  and skip resolving Filament symbols; stub 9826/0, SDK
  9824/0 stand. Engine creation itself is still not
  exercised — no Vulkan device/runtime on the runner —
  and the Linux release libraries are libc++ ABI, so
  no ubuntu Filament job yet. Next is scene content
  over the clear and the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.24 Filament scene skeleton (Dec 21, 2026):
  the first scene-content leg on the M19.22 Engine.
  filament_scene_plan builds/validates everything the
  scene creation will take — Renderer + shared Scene +
  constant-colour Skybox, one View + Camera per eye at
  the swapchain extent, post-processing off and opaque
  blend (direct into the OpenXR image), spike left/right
  clears carried by both Skybox colour and Renderer
  ClearOptions, camera frustum from the located OpenXR
  FOV (tan(angle) * near, near 0.05 / far 512) — with
  every blocker named (Engine not swapchains-live,
  blocked seam incl. not-linked, invalid SceneConfig,
  non-two/unordered/non-finite FOV, bad near/far).
  FilamentSceneLifecycle enforces create-once, left-then-
  right eye sequencing, beginFrame-refusal skip (no
  endFrame, eye not counted drawn), abort between eyes,
  and destroy refused mid-eye or half-frame.
  XrFilamentScene (compiled only under
  LINKPOINT_OCULUS_HAVE_FILAMENT) creates/configures the
  objects, renders an eye beginFrame -> render ->
  endFrame into its Filament swapchain, and destroys in
  plan order before swapchains/Engine; syntax-checked
  against the pinned 1.81 headers and referenced by the
  harness link check so the filament-windows job links
  it. Camera pose stays identity (head-pose wiring next,
  named in the plan); no cube/material yet (compiled
  material package is its own leg). 16 new harness
  checks; stub 9842/0, SDK 9840/0. Scene creation/
  rendering not exercised — no runtime. Next is wiring
  engine+scene into the submitted frame leg (shell-
  acquired index -> Filament render -> present ->
  release) and head pose, then cube content and the
  `lp_*` surfaces. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.

- [x] M19.25 Filament frame wiring + head pose
  (Dec 21, 2026): the M19.22 Engine and M19.24 scene
  join the submitted frame leg. Session hooks around
  the frame loop create the Engine on the shared
  VkDevice while both swapchains are alive (before the
  READY wait) and destroy scene-then-Engine on every
  path before the device/session die (still-pending
  image after the teardown flush leaks by name). The
  pure coordinator (filament_frame_plan) sequences
  located views -> readiness -> shell-acquired index
  hand-off -> render_eye per eye with the located head
  pose on the camera (OpenXR and Filament camera axes
  agree: right-handed, +x right, +y up, -z forward, so
  the model matrix is the located pose verbatim; SL's
  z-up world rotation belongs to the content leg) ->
  flushAndWait + finished-drawing semaphore wait +
  present verification -> release -> submit decision.
  The clear leg gains an external-write window: the
  Filament sequence runs first in the acquired-images
  observer and suppresses the clear only on a proven
  write; any shortfall after the flush falls back to
  the M19.17 clear in the same window and marks the
  Engine broken, a flush that never completes
  suppresses the clear too (no racing unproven GPU
  work, zero layers by name), and a beginFrame pacing
  refusal withdraws the shell-acquired index (new
  registry operation) and falls back cleanly. Without
  Filament linked every frame is the M19.18/M19.19
  submitted clear, blocker named. Startup sustains the
  leg for 30 frames and reports it. 19 new harness
  checks; stub 9861/0, SDK 9859/0. Engine/scene
  creation and rendering still not exercised — no
  runtime; bundle depth still null (platform-owned
  depth its own leg), which the first hardware run
  proves or refutes via the named fallback. Next is
  cube content / platform depth / the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.26 Platform-owned depth image
  (Dec 21, 2026): per-eye depth VkImage at swapchain
  extent wired into the Filament SwapChainBundle —
  depth + depthFormat no longer null when created.
  Pure filament_depth_plan: format preference
  D32_SFLOAT > D24_UNORM_S8_UINT >
  D32_SFLOAT_S8_UINT > D16_UNORM, chosen only from
  live vkGetPhysicalDeviceFormatProperties support
  (optimal-tiling depth-stencil attachment; none
  supported blocks by name), device-local memory type
  required, single-sample plan at the swapchain
  extent, teardown decision (destroy after the Engine;
  pending/unflushed leaks by name). Live owner creates/
  allocates/binds via the dynamically loaded Vulkan
  loader, all entry points resolved first, partial
  creation rolled back. Engine creation sequences
  registry configure -> depth create + registry attach
  (refused under a live swapchain) -> Engine build ->
  eye swapchains; teardown swapchains -> Engine ->
  depth -> platform -> device/session. Depth failure
  fails Engine creation by name, frame leg falls back
  to the named clear; same-extent bundle recreation
  carries depth, extent change blocks until depth is
  recreated. 18 new harness checks; stub 9879/0, SDK
  9877/0. Depth creation/rendering not exercised — no
  runtime. Next is cube content / the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.27 Cube content (Dec 21, 2026): the M2
  spike cube joins the Filament scene over the M19.26
  depth. Pure filament_cube_plan expands the mesh to
  24 vertices / 36 indices with per-face flat-shaded
  vertex colours (ambient 0.35 + diffuse 0.65 bake
  against a fixed SL light), converts positions
  SL z-up -> OpenXR/Filament y-up ((x,y,z) ->
  (-y,z,-x); determinant +1, outward winding pinned
  by harness), and builds the column-major world
  matrix per frame (centre (0, 1.7, -1.5) — eye
  height, 1.5 m ahead — spin from completed-frame
  count, both eyes identical). materials/cube.mat is
  unlit (uColor = cube colour, times vertex colour);
  CMake compiles it with the prefix's matc (desktop +
  Vulkan; missing matc fails configure loudly) and
  embeds the package as a generated header — no loose
  .filamat beside the exe. CI filament-windows also
  extracts bin/matc.exe from the pinned
  tarball. Scene create adds material/instance/
  vertex+index buffers/renderable to the Scene
  (shadows off, bounding box = half extent); destroy
  removes the cube first, in plan order. Frame probe
  records cube_created and names the spike cube in
  its summary. 10 new harness checks. Cube creation/
  rendering not exercised — no runtime. Next is the
  `lp_*` surfaces / first hardware run.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.28 Sustained VR run option (Dec 21, 2026):
  `--vr` sustains the Filament frame leg 5400 frames
  (~60 s at 90 Hz; `--vr-frames N`, cap 54000), skipping
  the redundant startup probe legs (named skipped line)
  with a 30 s bounded READY wait; no args keeps the
  30-frame probe startup, bad args are named errors
  falling back to probe. Pure parser in xr_frame_probe.
  13 new harness checks; stub 9902/0, SDK 9900/0.
  Sustained rendering not exercised — no runtime. Next
  is the first hardware run / the `lp_*` surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.29 Touch controller action set (Dec 21,
  2026): the M3 xr_input seam wired to real OpenXR
  actions. Pure touch action plan — one action set
  (`linkpoint_touch`), nine actions covering
  ControllerState (aim pose, thumbstick vector2, trigger
  + squeeze floats, thumbstick click, A/B right-only,
  X/Y left-only), 14 suggested bindings for
  /interaction_profiles/oculus/touch_controller
  (profile table verified; it has no trigger/click, so
  kButtonTrigger is derived from the analog value at a
  named 0.75 threshold in conversion) — re-validated
  before use (crossed hands, duplicate bindings, and
  component-shape mismatches refuse by name). Live leg
  rides the frame cycle: session hooks create/attach
  before the READY wait, aim action spaces + LOCAL/VIEW
  reference space alongside; the frame observer
  xrSyncActions + per-hand reads + xrLocateSpace inside
  each begun frame, converts OpenXR axes to SL z-up
  (position (-z,-x,y), orientation basis-conjugated;
  identity and yaw-left pinned), and feeds an
  InputSession. Teardown destroys reference space, aim
  spaces, actions (reverse) and the action set on every
  path; partial setup rolls back by name. Startup probe
  runs print the Touch line; sustained `--vr` keeps
  skipping it (named in the skipped-legs line) until
  input joins the sustained Filament leg itself. 18 new
  harness checks; stub 9920/0, SDK 9918/0. No runtime
  here, so creation/sync/reads not exercised. Next is
  joining Touch sync/reads into the sustained `--vr`
  Filament leg / first hardware run.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.30 Touch joined into the Filament frame leg
  (Dec 21, 2026): sustained `--vr` now syncs/reads Touch
  in its own session instead of skipping it. The M19.29
  live leg is refactored into a reusable `XrTouchSession`
  component (pimpl handles, SDK-free header; setup /
  sync_frame / teardown, state + InputSession exposed;
  stub build methods are named no-ops, and the standalone
  Touch probe leg keeps identical behaviour/summary by
  wiring the same component into its frame cycle). The
  Filament frame leg owns one: setup attaches pre-READY
  unconditionally (input syncs even on the clear
  fallback), the located-views observer syncs/reads
  inside each begun frame at the predicted display time,
  and teardown runs first in the teardown hook — Touch
  spaces/actions die before the session ends and no
  Filament leak-by-name path can skip it. Converted
  frames with non-zero locomotion intent (move, snap
  turn, teleport fired) are counted and named in the
  Filament summary, which now names the Touch outcome
  in every shape; intent is recorded, NOT yet applied
  to camera or cube. The sustained skipped-legs line no
  longer lists touch. 8 new harness checks stub / 7 SDK;
  stub 9928/0, SDK 9925/0. No runtime here, so attach/
  sync/reads in the joined session not exercised. Next
  is applying locomotion intent to camera/content /
  first hardware run.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.31 Touch locomotion applied to the Filament
  camera (Dec 21, 2026): each converted frame's
  LocomotionIntent now moves the camera in the joined
  leg. Pure FilamentLocomotionState (filament_frame_plan)
  accumulates an OpenXR-reference-space offset —
  ground-plane position + snap-turn yaw (positive =
  right) — and the frame plan composes offset *
  located pose per eye, so stereo separation and head
  tracking ride on top; zero intent composes exactly
  identity. It deliberately does not reuse AvatarRig:
  the rig's SL seam calls +y "right" while the cube
  SL->XR conversion and the Touch conversion read SL
  +y as left, so rig + conversion would invert strafe
  and snap visually — sign conventions are harness-
  pinned instead (forward -z, strafe right +x, snap
  +45 gaze right). dt comes from predicted display
  times between converted frames; first frame /
  non-advancing / non-finite dt defaults by name
  (1/90 s), absurd dt clamps to 0.25 s, non-finite
  intent refuses by name untouched. A fired teleport
  is stripped and counted (no aim target wired yet),
  never refusing move/snap. Summary names applied
  frames, final offset/yaw, and teleport-not-applied
  count in every shape; not-attempted shapes name
  locomotion not applied. The cube stays put — the
  camera moves around it; local view only, no grid
  traffic. 14 new harness checks; stub 9942/0, SDK
  9939/0. No runtime here, so stick-to-camera motion
  not exercised. Next is teleport aim target / first
  hardware run.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.32 Teleport aim target lands (Dec 21, 2026):
  a fired teleport now moves the camera.
  LocomotionIntent names the firing hand (both firing
  = left, one per frame; FrameInput's masked intent
  likewise). The located observer builds the aim from
  the firing hand's SL ray converted to XR space plus
  the located views' head midpoint
  (filament_teleport_aim_from_input, refusals named);
  FilamentLocomotionState carries the ray by the
  pre-frame offset, intersects y = 0, and lands the
  head's ground projection on the target under the
  post-snap yaw (move superseded, snap kept).
  Upward/behind/past-max-distance (10 m default)/
  non-finite/non-unit/absent aims strip and count by
  name, move/snap still applying. Summary names
  teleport applied vs not applied with the last
  blocker. Local view only, no grid traffic. 13 new
  harness checks; stub 9955/0, SDK 9952/0. No runtime
  here, so squeeze-trigger-to-landing not exercised.
  Next is first hardware run / lp_* surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.33 Optional lp_* pure surfaces in the bridge
  (Dec 21, 2026): BaseBridge now also resolves
  lp_login_describe_failure, lp_grid_terms_url, and
  lp_login_effective_version when the loaded DLL exports
  them. They are optional per-symbol — an older DLL
  without them still loads and logs in, and each call
  reports kNotLinked instead of faking the base's
  answer (grid_terms_url distinguishes absent-symbol
  from kOk-with-empty-URL). optional_surfaces_summary
  names present/absent surfaces for diagnostics. The
  mock base implements all three per the
  linkpoint_base.h contract (eight known failure
  reasons, critical label + grid text, unknown =
  grid verbatim, terms table, trim/truncate-32/fallback
  version) so the path is harness-exercised; the local
  ToS table stays as fallback. 18 new harness checks;
  stub 9973/0, SDK 9970/0. Not exercised against a real
  DLL. Next is first hardware run / further lp_*
  surfaces. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see docs/M19-CI.md.

- [x] M19.34 Optional surfaces consumed in the login
  path (Dec 21, 2026): LoginController sends the base's
  effective viewer version when lp_login_effective_version
  is exported (verbatim for an older DLL) and the outcome
  names what was sent; mfa_required derives from
  lp_login's already-described error_code — never
  re-described as a raw grid reason. terms_url_for is
  bridge-first (lp_grid_terms_url wins verbatim including
  empty; local ToS table only for an older DLL) and the
  mirror window uses it; startup's base line names the
  optional surfaces present/absent. Mock login failure
  aligned to the header contract (bad_credentials).
  12 new harness checks; stub 9985/0, SDK 9982/0. Next
  is first hardware run / further lp_* surfaces.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.35 Controller aim rays rendered (Dec 21,
  2026): the M3 laser pointer is visible in the
  Filament scene — one thin stretched box per hand
  (3 m, 1 cm, left cyan / right amber) from the Touch
  aim pose along its forward. Pure filament_ray_plan:
  SL aim converted to XR with the cube/teleport map,
  then carried by the locomotion offset exactly as
  the camera is (offset * located; the hand is part
  of the rig, the cube stays world-fixed), basis +
  scale matrix column-major, refusals named
  (absent/invalid aim, non-finite, non-unit).
  FilamentLocomotionState exposes the carry
  (carry_reference_point/direction) so ray, camera,
  and teleport share one composition. Scene creates
  both rays out of scene (shared cube material, own
  instance per hand); the frame leg builds the ray
  plan per converted frame, feeds it before the eyes
  render, hides both on a non-converted frame, and
  counts shown/hidden only on present-verified
  rendered frames. Summary names the ray outcome in
  every shape. 18 new harness checks; stub 10003/0,
  SDK 10000/0. No runtime here, so ray rendering not
  exercised. Next is first hardware run.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
  stand — see docs/M19-CI.md.

- [x] M19.36 Laser-pointer panel interaction
  (Dec 21, 2026): the aim rays get something to
  point at — one world-fixed quad panel in XR space
  (centre (-1.2, 1.5, -2.0), 0.9 x 0.6 m, facing
  +z toward the user, clear of the spike cube;
  translation-only world matrix, centred vertices,
  front face CCW from +z, single-sided). Pure
  filament_panel_plan; interaction reuses the M3
  UiPointer per hand (no hit-testing reimplemented):
  the panel converts XR->SL (inverse cube map,
  centre (2.0, 1.2, 1.5), orientation (0,0,1,0) so
  u runs along XR +x and v up — known-ray u/v
  harness-pinned), each hand feeds its post-offset
  ray converted XR->SL with its kButtonTrigger bit,
  a hidden ray goes through update_no_ray(trigger),
  a non-converted frame update_no_ray(false) both
  hands. Panel colour state idle slate / hover /
  pressed (press outstanding beats hover) on its
  own instance of the shared cube material; created
  in scene, always visible, torn down before the
  cube material dies. Frame leg counts hover frames
  per hand and presses/clicks only on
  present-verified rendered frames; summary names
  the panel outcome in every shape. 21 new harness
  checks; stub 10024/0, SDK 10021/0. No runtime
  here, so panel rendering/hover feel not
  exercised. Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.37 Panel buttons (Dec 21, 2026): the
  panel gets content — three toggle buttons on its
  front (columns left-to-right: cube spin teal, aim
  rays amber, cube visible orange; 0.24 x 0.36 m
  quads 1 cm in front of the face, shared buffers,
  own instance/entity each, created in scene, torn
  down before the panel). All default on; a click
  on a button flips its toggle, a gap click flips
  nothing. Button colour: full hue on, dark off,
  brightened hover, green pressed. Applied per
  frame: spin frame advances only while spin is on
  (cube freezes at its angle), rays hide in the
  scene while off (pointer still works, so they
  click back on; shown/hidden counts follow the
  scene truth), cube entity leaves/joins the scene.
  No text yet — position, colour, and the summary
  line name them. Frame summary names per-button
  clicks + final toggles on rendered frames. 11 new
  harness checks; stub 10035/0, SDK 10032/0. No
  runtime here, so button rendering/click feel not
  exercised. Next is first hardware run / panel
  text. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.38 Panel text labels (Dec 21, 2026):
  SPIN / RAYS / CUBE on the buttons and a LINKPOINT
  title above them, drawn as geometry from a
  built-in 5x7 bitmap font (no font asset): one
  quad per lit pixel, all four strings merged into
  one buffer/entity sharing the cube material
  (dark vertex shade on the bright buttons, white
  title), labels 5 mm in front of the button faces,
  created last / torn down first. Pure plan carries
  glyph coverage (only the 15 needed letters;
  anything else refused), per-string quad counts,
  bounds inside buttons/panel, CCW winding. 6 new
  harness checks; stub 10041/0, SDK 10038/0. No
  runtime here, so label legibility not exercised.
  Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.39 Teleport target marker (Dec 21, 2026):
  while a teleport is squeeze-armed but not fired, a
  flat green ring (0.22/0.30 m radii, 32 segments,
  2 cm over the ground plane, top face CCW from
  above) marks the exact landing spot in the
  Filament scene. The preview resolves through the
  ONE shared target computation the fired teleport
  uses (extracted from apply_intent;
  preview_teleport_target mutates nothing, preview
  aim builder mirrors the fired one, armed hand
  named in the intent with the left-wins tie rule),
  so preview == fired landing by construction,
  harness-pinned exact. The marker is world-fixed
  (target already carries the locomotion offset; no
  second carry, unlike the aim rays) and the frame
  leg builds it against the pre-frame offset
  snapshot, the state a same-frame fire resolves
  against. Invalid aim (not pointing at the ground,
  behind the controller, past max distance,
  non-finite/non-unit, absent pose) hides it with
  the fired path's blocker names; not-armed, fired,
  refused-intent, and non-converted frames hide it
  too. Scene creates it last out of scene (shared
  cube material, own green instance), torn down /
  rolled back first; shown/hidden counted only on
  present-verified rendered frames, summary names
  the marker outcome in every shape. 11 new harness checks; stub 10052/0, SDK 10049/0
  No runtime here, so marker rendering/legibility
  not exercised. Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.40 Ground grid (Dec 21, 2026): a
  world-fixed grid of thin flat quads (1 m spacing
  over +/-8 m, 17 lines per direction, 2 cm lines /
  4 cm axis lines, 5 mm over y = 0 — below the
  teleport marker ring's 2 cm so the ring draws
  over it, top face CCW from above) gives the scene
  a floor reference, so locomotion/teleport/snap
  turns are perceptible on the first hardware run
  instead of cube/panel/rays/marker floating over
  nothing. Slate ordinary lines, red x axis, blue
  z axis (vertex colours, white uColor, shared cube
  material, own buffers/entity), in the scene from
  creation with no toggle and no per-frame update;
  created before the teleport marker so the marker
  stays last-created / first-torn-down. Pure plan
  refuses bad parameters by name (non-finite /
  non-positive extent or spacing, extent not a
  whole number of spacings, line width swallowing
  the spacing, sunk height, empty material).
  Summary names the grid in every shape. 6 new
  harness checks; stub 10058/0, SDK 10055/0. No
  runtime here, so grid legibility not exercised.
  Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.41 Controller grip proxies (Dec 21,
  2026): a visible grip box per hand
  (0.05 x 0.05 x 0.16 m, unit-box geometry, white
  vertex colours, darker shades of the ray colours
  — left dark cyan, right dark amber — shared cube
  material, own buffers/instance/entity per hand,
  created out of scene) so the aim rays do not
  emanate from nowhere on the first hardware run.
  The frame plan builds from the finished ray plan
  (post-offset origin/direction, ray basis columns
  reused): a grip is visible exactly when its ray
  is, hidden copies the ray blocker, centre =
  origin - direction * 0.04 m so the tip lands
  0.04 m ahead of the origin and the back 0.12 m
  behind it. The frame leg builds grips from the
  original ray plan, not the rays-toggle-hidden
  scene copy — toggling rays off hides the lasers,
  not the hands. Created after the ground grid and
  before the teleport marker (marker stays
  last-created / first-torn-down), torn down /
  rolled back right after the marker, before the
  grid. Pure plan refuses by name (empty material,
  non-finite origin/direction, non-unit direction
  outside the [0.9, 1.1] band, ray basis not
  matching the direction, null pointers).
  Shown/hidden counted only on present-verified
  rendered frames; summary names the grips in
  every shape. 11 new harness checks; stub
  10069/0, SDK 10066/0. No runtime here, so grip
  rendering/legibility not exercised. Next is
  first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.42 Thumbstick-click recenter (Dec 21,
  2026): either hand's thumbstick-click press edge
  sets `recenter_requested` on the locomotion
  intent (held click never re-fires; other buttons
  never request it). The Filament frame leg honours
  it before rays/panel/camera compose: offset and
  yaw reset to identity, that frame's move/snap/
  teleport intent superseded (no aim built, marker
  hidden as "recentered this frame"), display-time
  memory cleared so the next dt defaults by name.
  Recenter frames counted and named in the summary
  in every shape; a recenter counts as a locomotion
  intent frame in the Touch session. 8 new harness
  checks; stub 10077/0, SDK 10074/0. No runtime
  here, so the gesture feel is not exercised. Next
  is first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.43 Origin / north marker (Dec 21, 2026):
  a flat ground arrow at the world origin pointing
  north (-z, the initial forward) so snap turns,
  teleports, and recenter have a heading reference
  the grid's axis lines alone do not give. Shaft
  quad x in [-0.06, 0.06], z from +0.5 to -0.7;
  triangular head tip (0, -1.2), base x = +/-0.25
  at z = -0.7; height 1 cm — above the grid's
  5 mm, below the teleport marker ring's 2 cm —
  top face CCW from above. Yellow shaft, orange
  head (vertex colours, white uColor, shared cube
  material, own buffers/entity), in the scene from
  creation with no toggle and no per-frame update;
  created after the ground grid and before the
  controller grips so the teleport marker stays
  last-created / first-torn-down, torn down after
  the grips, before the grid. Pure plan refuses bad
  parameters by name (non-finite / non-positive
  half widths, head not wider than the shaft,
  shaft/head z order not running north, sunk
  height, empty material). Summary names the
  origin marker in every shape. 8 new harness
  checks; stub 10085/0, SDK 10082/0. No runtime
  here, so arrow legibility not exercised. Next is
  first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.44 Distance rings (Dec 21, 2026): flat
  annulus rings on the ground centred at the world
  origin at radii 2/4/6/8 m — inside the grid's
  +/-8 m span, short of the 10 m teleport maximum —
  so teleport aim and locomotion have a distance
  scale readable in any direction. Thin strips
  0.04 m wide centred on each radius, 96 segments
  per ring, height 7 mm — above the grid's 5 mm,
  below the origin marker's 1 cm — top face CCW
  from above. Muted blue-grey brightening outwards
  (vertex colours, white uColor, shared cube
  material, own buffers/entity), in the scene from
  creation with no toggle and no per-frame update;
  created after the origin marker and before the
  controller grips so the teleport marker stays
  last-created / first-torn-down, torn down after
  the grips, before the origin marker. Pure plan
  refuses bad parameters by name (no radii,
  non-finite / non-positive / non-increasing radii,
  width at least the smallest radius, overlapping
  neighbours, segment count too low, sunk height,
  empty material); custom radii supported. Summary
  names the distance rings in every shape. 8 new
  harness checks; stub 10093/0, SDK 10090/0. No
  runtime here, so ring legibility not exercised.
  Next is first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.45 Cardinal pillars (Dec 21, 2026): four
  vertical box pillars at the grid-edge cardinal
  points — north (0, -8), east (8, 0), south
  (0, 8), west (-8, 0) — so heading has a
  reference visible above the ground plane after
  a snap turn or teleport, where the flat arrow
  and rings leave the view. Each 0.18 x 0.18 m
  footprint, 1.6 m tall from y = 0, all faces
  outward-wound. North orange (the origin marker
  head's), east teal, south muted purple, west
  amber (vertex colours, white uColor, shared
  cube material, own buffers/entity), in the
  scene from creation with no toggle and no
  per-frame update; created after the distance
  rings and before the controller grips so the
  teleport marker stays last-created /
  first-torn-down, torn down after the grips,
  before the distance rings. Pure plan refuses
  bad parameters by name (non-finite /
  non-positive distance, footprint, or height,
  footprint at least the distance, sunk base,
  empty material); custom parameters supported.
  Summary names the cardinal pillars in every
  shape. 8 new harness checks; stub 10101/0, SDK
  10098/0. No runtime here, so pillar legibility
  not exercised. Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.46 Compass letters (Dec 21, 2026): one
  5x7 bitmap letter (N / E / S / W) floats above
  each cardinal pillar, so heading has a name as
  well as a colour. Each letter is centred over
  its pillar at centre height 1.95 m (above the
  1.6 m pillar top), glyph pixels 0.06 m
  (letter 0.30 x 0.42 m), lit-pixel quads from
  the panel's built-in glyphs (W added to that
  table). Each plane faces the world origin,
  wound CCW from the origin side so the letter
  reads unmirrored from inside the grid. Each
  letter wears its pillar's colour (vertex
  colours, white uColor, shared cube material,
  own buffers/entity), in the scene from
  creation with no toggle and no per-frame
  update; created after the cardinal pillars and
  before the controller grips so the teleport
  marker stays last-created / first-torn-down,
  torn down after the grips, before the cardinal
  pillars. Pure plan refuses bad parameters by
  name (non-finite / non-positive distance or
  pixel, centre not above the pillar top or
  non-finite, unsupported glyph, empty
  material); custom parameters supported.
  Summary names the compass letters in every
  shape. 8 new harness checks; stub 10109/0, SDK
  10106/0. No runtime here, so letter legibility
  not exercised. Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.47 Boundary corner posts (Dec 21,
  2026): four short vertical box posts at the
  grid corners (+/-8, +/-8) in XZ (NE / SE /
  SW / NW), so the boundary extent reads
  diagonally where the cardinal pillars and
  compass letters do not mark it, and the
  teleport/locomotion limit has an upright
  marker at the corners too. Each post is
  0.14 x 0.14 m footprint, 1.1 m tall from
  y = 0 — shorter and slimmer than the 1.6 m
  cardinal pillars so the hierarchy reads —
  all faces outward-wound, one uniform pale
  slate colour (vertex colours, white uColor,
  shared cube material, own buffers/entity),
  in the scene from creation with no toggle
  and no per-frame update; created after the
  compass letters and before the controller
  grips so the teleport marker stays
  last-created / first-torn-down, torn down
  after the grips, before the compass letters.
  Pure plan refuses bad parameters by name
  (non-finite / non-positive half-extent,
  footprint, or height, footprint at least
  twice the half-extent, sunk base, empty
  material); custom parameters supported.
  Summary names the corner posts in every
  shape. 8 new harness checks; stub 10117/0,
  SDK 10114/0. No runtime here, so post
  legibility not exercised. Next is first
  hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.48 Boundary edge rails (Dec 21,
  2026): four horizontal box rails connecting
  the M19.47 corner posts along the grid
  perimeter edges (north z = -8, east x = +8,
  south z = +8, west x = -8), so the
  boundary / teleport limit reads as a
  continuous perimeter, not just corner and
  cardinal points. Each rail spans corner to
  corner (2 * half-extent + post footprint =
  16.14 m, centred on its edge, ends meeting /
  overlapping the posts), 0.10 m wide x 0.10 m
  tall cross-section with its top at the
  corner-post top 1.1 m (y in [1.0, 1.1]),
  all faces outward-wound, one uniform pale
  slate colour matching the posts (vertex
  colours, white uColor, shared cube material,
  own buffers/entity), in the scene from
  creation with no toggle and no per-frame
  update; created after the corner posts and
  before the controller grips so the teleport
  marker stays last-created / first-torn-down,
  torn down after the grips, before the corner
  posts. Pure plan refuses bad parameters by
  name (non-finite / non-positive half-extent,
  width, height, or top, width at least twice
  the half-extent, height above the top so the
  rail sinks below y = 0, empty material);
  custom parameters supported. Summary names
  the edge rails in every shape. 8 new harness
  checks; stub 10125/0, SDK 10122/0. No runtime
  here, so rail legibility not exercised. Next
  is first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.49 Boundary floor strips (Dec 21,
  2026): four flat amber strips on the ground
  along the grid perimeter edges (north
  z = -8, east x = +8, south z = +8, west
  x = -8), under the M19.48 edge rails, so the
  boundary / teleport limit also reads looking
  down at your feet, not only at the top rails.
  Each strip is a flat quad centred on its edge,
  length corner to corner (2 * half-extent +
  strip width = 16.18 m, ends meeting /
  overlapping at the corners, covering the
  corner-post footprint area), 0.18 m wide, at
  y = 0.008 m (above the grid's 0.005 and the
  distance rings' 0.007, below the origin
  marker's 0.01), CCW wound seen from above,
  one uniform amber warning colour (vertex
  colours, white uColor, shared cube material,
  own buffers/entity), in the scene from
  creation with no toggle and no per-frame
  update; created after the edge rails and
  before the controller grips so the teleport
  marker stays last-created / first-torn-down,
  torn down after the grips, before the edge
  rails. Pure plan refuses bad parameters by
  name (non-finite / non-positive half-extent,
  width, or height, width at least twice the
  half-extent, height at or above the origin
  marker height, empty material); custom
  parameters supported. Summary names the
  floor strips in every shape. 8 new harness
  checks; stub 10133/0, SDK 10130/0. No runtime
  here, so strip legibility not exercised. Next
  is first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.50 Boundary corner caps (Dec 21,
  2026): four flat amber box caps centred atop
  the M19.47 corner posts at the grid corners
  (NE/SE/SW/NW creation order, matching the
  posts), so each corner where the M19.48 edge
  rails and M19.49 floor strips meet carries a
  visible cap at post-top height. Each cap is
  a 0.22 x 0.22 m box (overhanging the 0.14 m
  post on every side), 0.06 m tall sitting on
  the post top (y in [1.1, 1.16]), outward-
  wound, one uniform amber warning colour
  matching the floor strips (vertex colours,
  white uColor, shared cube material, own
  buffers/entity), in the scene from creation
  with no toggle and no per-frame update;
  created after the floor strips and before
  the controller grips so the teleport marker
  stays last-created / first-torn-down, torn
  down after the grips, before the floor
  strips. Pure plan refuses bad parameters by
  name (non-finite / non-positive half-extent,
  size, height, or base height, size at least
  twice the half-extent, size no wider than
  the post footprint, height at least the base
  height, empty material); custom parameters
  supported. Summary names the corner caps in
  every shape. 8 new harness checks; stub
  10141/0, SDK 10138/0. No runtime here, so cap
  legibility not exercised. Next is first
  hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.51 Teleport max-range ring (Dec 21,
  2026): a flat dashed muted-red ring at radius
  10 m centred at the origin, so the teleport
  maximum itself is visible — the M19.44 distance
  rings mark 2/4/6/8 m, but the actual reach
  limit was not drawn. The strip is 0.08 m wide
  centred on the radius (inner 9.96, outer
  10.04), dashed (128 segments, alternate ones
  present, 64 dashes, CCW from above), at height
  0.0085 m (above the distance rings' 0.007 and
  the floor strips' 0.008, below the origin
  marker's 0.01), one uniform muted red colour
  (vertex colours, white uColor, shared cube
  material, own buffers/entity), in the scene
  from creation with no toggle and no per-frame
  update; created after the corner caps and
  before the controller grips so the teleport
  marker stays last-created / first-torn-down,
  torn down after the grips, before the corner
  caps. Pure plan refuses bad parameters by name
  (non-finite / non-positive radius, strip width,
  or height, strip width at least the radius,
  height at or above the origin marker height,
  segment count too low or odd, empty material);
  custom parameters supported. Summary names the
  teleport range ring in every shape. 8 new
  harness checks; stub 10149/0, SDK 10146/0. No
  runtime here, so ring legibility not
  exercised. Next is first hardware run.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.52 Distance numerals (Dec 21, 2026):
  flat ground labels "2" / "4" / "6" / "8" just
  inside the M19.44 distance rings and "10" just
  inside the M19.51 teleport range ring, all on
  the north side, so each ring's radius is named
  rather than counted from spawn. Digits 0/1/2/
  4/6/8 added to the built-in 5x7 glyph table
  (existing glyphs unchanged); one quad per lit
  pixel (89 quads), pixel 0.05 m (digit 0.25 x
  0.35 m, "10" 0.55 m wide), readable from the
  origin looking north (glyph top toward -z,
  left-to-right toward +x, CCW from above),
  centres offset +0.45 m east of the north axis
  at z = -(radius - 0.30 m clearance), height
  0.009 m (above the range ring's 0.0085, below
  the origin marker's 0.01), one uniform pale
  blue-grey colour (vertex colours, white
  uColor, shared cube material, own
  buffers/entity), in the scene from creation
  with no toggle and no per-frame update;
  created after the teleport range ring and
  before the controller grips so the teleport
  marker stays last-created / first-torn-down,
  torn down after the grips, before the range
  ring. Pure plan refuses bad parameters by name
  (non-finite / non-positive pixel, height,
  clearance, or offset, height at or below the
  range ring or at or above the origin marker,
  glyph top or corner crossing its ring, label
  depth reaching the next ring in, offset
  crossing the north axis, empty material);
  custom parameters supported. Summary names the
  distance labels in every shape. 8 new harness
  checks; stub 10157/0, SDK 10154/0. No runtime
  here, so label legibility not exercised. Next
  is first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.53 Eye-height ruler pole (Dec 21,
  2026): a vertical banded scale pole so the
  first hardware run can judge eye height and
  world scale at a glance — horizontal scale was
  named (grid, rings, numerals) but nothing
  vertical near spawn. Centre x = +1.2, z = -2.0
  (east of the cube, mirroring the panel at
  x = -1.2 on the same z plane), square
  cross-section 0.08 x 0.08 m, total height
  2.0 m in stacked box bands of 0.25 m (8 bands)
  alternating pale warm white and muted
  slate-blue, the band spanning 1.5–1.75 m in
  the north pillar's orange so the 1.5 m
  boundary is found at a glance. Outward-wound
  boxes, vertex colours, white uColor, shared
  cube material, own buffers/entity, in the
  scene from creation with no toggle and no
  per-frame update; created after the distance
  labels and before the controller grips so the
  teleport marker stays last-created /
  first-torn-down, torn down after the grips,
  before the distance labels. Pure plan refuses
  bad parameters by name (non-finite centre;
  non-finite / non-positive footprint, band
  height, or total height; total not an integer
  multiple of the band height; band count
  outside 2..64; sunk base; accent height
  non-finite, off a band boundary, or with no
  band above it; footprint crossing the +/-8 m
  grid edge; pole inside the panel footprint or
  the spinning cube's swept footprint; empty
  material); custom parameters supported.
  Summary names the height ruler in every shape.
  8 new harness checks; stub 10165/0, SDK
  10162/0. No runtime here, so pole rendering /
  legibility not exercised. Next is first
  hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.54 Height numerals beside the ruler
  pole (Dec 21, 2026): the M19.53 pole has bands
  but no numbers, so eye height still had to be
  counted. Flat vertical glyph labels "1" / "2"
  from the built-in 5x7 glyph table (digits from
  M19.52, existing glyphs unchanged; 24 glyph
  quads), pixel 0.03 m (digit 0.15 x 0.21 m,
  legible at the pole's 2.33 m from spawn),
  placed just east of the pole face (left edge
  x = 1.28, plane z = -1.96) facing the origin
  (+z, unmirrored, CCW from the front). "1" is
  centred on the 1.0 m band boundary; "2" is
  top-aligned with the 2.0 m pole top rather
  than centred on it, so it does not overhang
  and claim height the pole does not have.
  Vertex colours (the distance numerals' pale
  blue-grey), white uColor, shared cube
  material, own buffers/entity, in the scene
  from creation with no toggle and no per-frame
  update; created after the height ruler and
  before the controller grips so the teleport
  marker stays last-created / first-torn-down,
  torn down after the grips, before the height
  ruler. Pure plan refuses bad parameters by
  name (non-finite / non-positive pixel or gap
  east of the pole, so the label would cross
  the pole footprint; label heights non-finite,
  off a band boundary, below the ground, above
  the pole top, or overlapping; crossing the
  +/-8 m grid edge; inside the panel footprint
  or the spinning cube's swept footprint; empty
  material); custom parameters supported.
  Summary names the height labels in every
  shape. 8 new harness checks; stub 10173/0,
  SDK 10170/0. No runtime here, so label
  rendering / legibility not exercised. Next is
  first hardware run. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.55 `--help` / `-h` usage (Dec 22,
  2026): the first Windows run can now check
  invocation without starting anything. The
  pure argument parser recognises `--help` /
  `-h`; help wins over `--vr` / `--vr-frames`
  (asking how to run never starts the run it
  describes), a duplicate help flag or any
  other parse error clears help and keeps the
  named probe fallback, and the summary names
  "help requested (no probe or VR run)".
  `vr_run_usage_text()` names every accepted
  argument, the 5400-frame default, the
  1..54000 frame bounds, and the error
  fallback. The console entry prints it and
  exits 0 before diagnostics, probing, or DLL
  loading; the Windows GUI entry shows the
  same text in a message box and exits 0 at
  the same point. 8 new harness checks; stub
  and SDK counts in docs/M19-CI.md. Console
  `--help` exercised locally; the Windows
  message box is compile/link proof only.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.56 `--version` / `-V` (Dec 22,
  2026): the first Windows run can now name its
  build without starting anything, the sibling
  of M19.55. The pure parser recognises
  `--version` / `-V`; version wins over
  `--vr` / `--vr-frames`, help wins over
  version, and a duplicate version flag or any
  other parse error clears version and keeps
  the named probe fallback; the summary names
  "version requested (no probe or VR run)".
  `vr_run_version_text()` is one line,
  "linkpoint-oculus <version>", reading the
  single `kLinkpointOculusVersion` constant
  (matching the CMake project VERSION) that
  diagnostics reporting now also reads, so a
  report and `--version` name the same build.
  Usage text names the new flag. The console
  entry prints it and exits 0 before
  diagnostics, probing, or DLL loading; the
  Windows GUI entry shows the same text in a
  message box (shared text-box helper with
  `--help`) and exits 0 at the same point.
  8 new harness checks; stub and SDK counts
  in docs/M19-CI.md. Console `--version`
  exercised locally; the Windows message box
  is compile/link proof only.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.57 `--vr-frames=N` equals form
  (Dec 22, 2026): the common equals invocation
  is now the same flag as `--vr-frames N`
  instead of an unknown argument silently
  falling back to the 30-frame probe run —
  sustained at N (1..54000, both bounds
  accepted), explicit count wins over `--vr`,
  help/version win over it, duplicates counted
  across both forms, and empty/zero/
  non-numeric/over-cap equals values keep the
  named probe fallback. Usage text and the
  unknown-argument error name both forms.
  8 new harness checks; stub and SDK counts
  in docs/M19-CI.md. Console
  `--vr-frames=60` exercised locally
  (sustained, 60 frames; no runtime here).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.58 `--probe` explicit probe run
  (Dec 22, 2026): a hardware-run script can now
  name the short run instead of relying on no
  arguments meaning it. `--probe` is the same
  30-frame probe run, summary "VR run: probe,
  30 frames (--probe)" distinct from the
  no-argument "(no --vr)"; combining it with
  `--vr` / `--vr-frames` (either form, either
  order) is a named conflict with probe
  fallback rather than a guess at which run was
  meant, duplicate `--probe` or any other parse
  error clears it, and help/version still win
  over it. Usage text and the unknown-argument
  error name it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--probe` exercised locally (summary in the
  startup log; no runtime here).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.59 `--vr-seconds N` duration form
  (Dec 22, 2026): a hardware-run script can
  now ask for minutes instead of doing frame
  arithmetic. `--vr-seconds N` (or
  `--vr-seconds=N`, the same flag, duplicates
  counted across both forms) is a sustained
  run at N x 90 frames (1..600 s; the cap is
  the frame cap, 600 x 90 = 54000), summary
  "VR run: sustained, 5400 frames
  (--vr-seconds 60 at 90 Hz)" naming the
  conversion — the frame count is what is
  bounded, so an 80 Hz Rift S runs
  proportionally longer in wall time. It may
  combine with `--vr` (explicit count wins);
  combining it with `--vr-frames` (two
  explicit counts) or `--probe` is a named
  conflict with probe fallback, help/version
  still win over it, and empty/zero/
  non-numeric/over-cap values keep the named
  probe fallback. Usage text and the
  unknown-argument error name it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `--vr-seconds=2`
  exercised locally (sustained, 180 frames;
  no runtime here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.60 `--vr-minutes N` duration form
  (Dec 22, 2026): whole-minute granularity for
  the sustained run. `--vr-minutes N` (or
  `--vr-minutes=N`, the same flag, duplicates
  counted across both forms) is a sustained run
  at N x 60 x 90 frames (1..10 min; the cap is
  the frame cap, 10 x 60 x 90 = 54000), summary
  "VR run: sustained, 5400 frames
  (--vr-minutes 1 at 90 Hz)" naming the
  conversion. It may combine with `--vr`
  (explicit count wins); combining it with
  `--vr-frames`, `--vr-seconds`, or `--probe`
  is a named conflict with probe fallback,
  help/version still win over it, and
  empty/zero/non-numeric/over-cap values keep
  the named probe fallback. Usage text and the
  unknown-argument error name it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `--vr-minutes=1`
  exercised locally (sustained, 5400 frames;
  no runtime here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.61 `--` end-of-options terminator
  (Dec 22, 2026): a bare `--` ends option
  parsing, the conventional form wrappers and
  launchers pass. Every argument after it is
  ignored, never parsed as an option and never
  an unknown-argument error, so `-- --vr` is a
  probe run (not sustained), `-- --help` shows
  no help, a second `--` is just a trailing
  argument, and `--` alone is the same
  30-frame probe as no arguments, summary
  "VR run: probe, 30 frames (no --vr)".
  Options before `--` keep their effect
  (`--vr --` sustained at the default,
  `--vr-frames 60 -- anything` sustained at
  60); an error before `--` keeps the named
  probe fallback and help/version before it
  still win. Usage text and the
  unknown-argument error name it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `--`, `-- --vr`
  (probe summary in the startup log),
  `--vr --` (sustained, 5400 frames), and
  `--help` exercised locally (no runtime
  here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.62 sustained-run summary names its
  source flag (Dec 22, 2026): `--vr` and
  `--vr-frames N` summaries now end
  "(--vr)" / "(--vr-frames N)", like the
  `--vr-seconds` / `--vr-minutes` forms
  already did, so a hardware-run startup log
  says which invocation chose the count —
  including 5400 by frames vs 5400 by `--vr`,
  and a combined `--vr` naming the winning
  explicit count. Options record the source
  (`vr` / `vr_frames`); errors and
  help/version clear it, probe summaries
  unchanged. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-frames=60` exercised locally
  (sustained, 60 frames (--vr-frames 60);
  no runtime here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.63 unknown-argument suggestion
  (Dec 22, 2026): a typo'd flag now names the
  flag it probably meant. An unknown argument
  within edit distance 1 of a short known long
  flag (2 for longer names) adds "(did you mean
  '--vr'?)" to the named error — equals values
  are stripped first, so `--vr-frame=60`
  suggests `--vr-frames`, and duration/help/
  version/probe typos suggest their flags; far
  unknowns (`--bogus`, `--xx`, `-x`) suggest
  nothing. The suggestion never runs the flag
  it names: probe fallback still applies, and
  a typo after `--` stays ignored. Usage text
  names the behaviour. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vrr` exercised locally (probe
  fallback naming the suggestion; no runtime
  here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.64 combined short flags (Dec 22,
  2026): `-hV` is `-h -V`, the conventional
  cluster form for the only two short flags.
  Help still wins over version either order
  and over `--vr`; a repeated letter (`-hh`,
  `-VV`) or a cluster duplicating a long form
  is the same named duplicate error with probe
  fallback; any other letter (`-hx`) makes the
  whole argument unknown, never partially
  honoured; a cluster after `--` stays ignored.
  Usage text names the form. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console `-hV` (usage) and
  `-hx` (named probe fallback) exercised
  locally (no runtime here).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.65 equals value on a no-value flag
  (Dec 22, 2026): `--vr=true` (and `--help=x`,
  `--version=1`, `--probe=yes`, `--vr=`) is a
  named takes-no-value error with probe
  fallback, never honoured. Before this it
  fell through to unknown-argument and the
  M19.63 suggestion logic, stripping the
  value, answered the nonsense "did you mean
  '--vr'?" for a flag already spelled right.
  The value flags keep their equals form
  (`--vr-frames=60` etc.); an equals form
  after `--` stays ignored. Usage text names
  it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr=true` exercised locally (named probe
  fallback; no runtime here).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.66 case-mangled flag suggestion
  (Dec 22, 2026): flags are case-sensitive, so
  `--VR` (also `--Help`, `--PROBE`,
  `--Vr-Frames=60`, `-H`, `-v`) stays an
  unknown argument with probe fallback, never
  honoured — but the M19.63 suggestion now
  names the exact known spelling instead of
  measuring case flips as edits (`--VR` is two
  edits from `--vr`, past the short-name
  limit, and got no hint). A case-mangled flag
  after `--` stays ignored; a far unknown
  still suggests nothing. Usage text names
  case sensitivity. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--VR` exercised locally (named
  probe fallback; no runtime here).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.67 unambiguous long-flag
  abbreviation (Dec 22, 2026): a long flag may
  be typed as an unambiguous prefix —
  `--vr-f=60` is `--vr-frames=60`, `--vr-s 2`,
  `--vr-m=1`, `--hel`, `--vers`, `--prob` —
  instead of falling back to the probe run.
  An exact flag always wins (`--vr` is itself,
  not an abbreviation of the value flags); an
  ambiguous prefix (`--vr-`, `--v`) is a named
  error listing the candidates, with probe
  fallback, never a guess. Expansion precedes
  dispatch, so a duplicate across abbreviated
  and full forms and `--hel=x` (takes no
  value, naming `--help`) behave as the full
  spelling; case still matters (`--VR-F=60`
  stays unknown) and an abbreviation after
  `--` stays ignored. This supersedes the
  M19.63 suggestion for `--vr-frame=60` /
  `--vr-second` / `--vr-minute`: unambiguous
  prefixes are honoured, not suggested.
  Usage text names it.
  8 new harness checks; stub and SDK counts
  in docs/M19-CI.md. Console `--vr-f=60`
  exercised locally (sustained, 60 frames; no
  runtime here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.68 missing value before an option
  (Dec 22, 2026): a value flag followed by
  another option (`--vr-frames --help`, also
  `--vr-seconds --vr`, `--vr-minutes --`,
  abbreviated `--vr-f --hel`, `-h`/`-V`, even an
  unknown `--bogus`) is a named missing value
  with probe fallback — "needs a frame count
  (1..54000), got '--help' instead" — instead
  of reporting the next flag as a bad count.
  The option after it is not honoured either;
  a negative number (`-5`) is not option-like
  and keeps its not-a-count error, and a real
  value followed by `--help` still shows help.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-frames --help` exercised
  locally (named probe fallback; no runtime
  here). UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.69 positional argument named as such
  (Dec 22, 2026): a bare word, number, filename,
  `-`, or empty argument is a positional, and none
  are accepted — it is named "unexpected argument
  'vr' (no positional arguments are accepted; did
  you mean '--vr'?)" with probe fallback, instead
  of the generic unknown-option error that sent
  the reader hunting a flag typo. A bare flag name
  (`vr`, `help`, `version`, `probe`, `vr-frames`,
  `h`/`V`) suggests the flag it plainly meant and
  never runs it; a bare number or filename
  suggests nothing. A positional after `--vr` /
  `--help` clears them like any parse error; after
  `--` it stays ignored, and a value consumed by a
  value flag is unaffected. Usage text names it.
  8 new harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `vr` exercised locally
  (named probe fallback; no runtime here).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.70 Windows command-line splitter pinned
  (Dec 22, 2026): the wWinMain command-line splitter
  moved out of the Windows-only entry point into the
  pure `split_vr_run_command_line`, so its quoting
  rules are harness-pinned on every platform instead
  of only exercised on a real Windows box. Semantics
  unchanged: space/tab separate, double quotes group
  (an empty pair is an empty argument, which the
  parser names), adjacent quotes join one argument,
  an unterminated quote groups to the end, backslash
  is ordinary, and any non-ASCII character becomes
  '?' so it is named as unknown, never silently
  dropped. Usage text names the quoting. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `--help` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.71 Windows backslash-quote rules
  (Dec 22, 2026): the splitter's backslash handling
  now follows the Windows CommandLineToArgvW rules
  instead of treating backslash as ordinary (M19.70
  pinned the old behaviour): 2n backslashes before a
  quote are n literal backslashes and the quote
  still groups, 2n+1 are n literal backslashes and
  a literal quote that does not group, and
  backslashes before anything else (a path, the end
  of the line) stay literal, all of them. An
  escaped quote typed the standard Windows way
  (`\"--vr\"`) is now one argument naming the
  literal quotes, instead of toggling grouping and
  leaving stray backslashes the error then named.
  Usage text names it. 8 new harness checks; stub
  and SDK counts in docs/M19-CI.md. Console
  `--help` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.72 Windows slash-form flags
  (Dec 22, 2026): the Windows slash form of a known
  flag is the same flag — `/vr`, `/vr-frames=60`,
  `/?` for help, `/h`, `/V`, `/hV` — instead of an
  unexpected positional falling back to the probe
  run. Conversion precedes abbreviation expansion
  and dispatch, so duplicates across forms,
  conflicts, help/version precedence, the ambiguous
  prefix error, and the takes-no-value error all see
  the full spelling, and a slash option after a
  value flag is a named missing value. `/VR`
  converts to `--VR` and stays unknown with its
  suggestion, never honoured; a slash word that is
  no flag (`/tmp`) keeps its positional error; after
  `--` a slash flag is ignored like everything else.
  Usage text names it. 8 new harness checks; stub
  and SDK counts in docs/M19-CI.md. Console `/?`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.73 Windows colon-form values
  (Dec 22, 2026): the colon form of a value flag is
  the same flag as the equals form —
  `--vr-frames:60` and `/vr-frames:60` are
  `--vr-frames=60` (likewise seconds/minutes) —
  instead of an unknown/positional fallback to the
  probe run. Conversion precedes abbreviation
  expansion and dispatch, so duplicates across
  forms, the ambiguous prefix error, and the
  takes-no-value error (`--vr:true`, `/h:x`) all see
  the full spelling, and a colon option after a
  value flag is a named missing value. `--VR:60`
  stays unknown with its suggestion, never honoured;
  a colon word that is no flag (`12:30`, `/tmp:60`)
  keeps its positional error; after `--` a colon
  flag is ignored like everything else. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr-frames:60` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.74 Single-dash long flags
  (Dec 22, 2026): the single-dash form of a long
  flag is the same flag — `-vr`, `-help`,
  `-vr-frames=60`, `-vr-frames:60` are the
  double-dash forms (likewise seconds/minutes) —
  instead of an unknown-cluster fallback to the
  probe run. Conversion precedes abbreviation
  expansion and dispatch, so duplicates across
  forms, the ambiguous prefix error, and the
  takes-no-value error (`-vr:true`, `-h:x`) all see
  the full spelling, and a single-dash option after
  a value flag is a named missing value. `-VR`
  stays unknown with its suggestion, never
  honoured; a single-dash word that is no flag
  (`-bogus`) keeps its unknown error and `-hV`
  still combines the short flags; after `--` a
  single-dash flag is ignored like everything
  else. Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md. Console
  `-vr-frames=60` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.75 Underscore-form long flags
  (Dec 22, 2026): the underscore spelling of a long
  flag is the same flag — `--vr_frames=60`,
  `--vr_seconds 2`, `--vr_minutes:1` are the hyphen
  forms (likewise `-vr_frames` and `/vr_frames`) —
  instead of an unknown-argument fallback to the
  probe run. Only a name that is a known flag with
  underscores substituted for hyphens, a prefix of
  one, or a case-mangling of one converts;
  conversion precedes the colon conversion,
  abbreviation expansion, and dispatch, so
  duplicates across forms, the ambiguous prefix
  error, and a missing value before an underscore
  option all see the full spelling (no
  takes-no-value flag has a hyphen, so none has an
  underscore form). `--VR_FRAMES` stays unknown
  with its suggestion, never honoured; a word with
  underscores that is no flag (`--bogus_name`)
  keeps its unknown error and a bare `vr_frames`
  suggests the flag; after `--` an underscore flag
  is ignored like everything else. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr_frames=60` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.76 Thousands-grouped counts
  (Dec 22, 2026): a count may group thousands with
  commas or underscores — `--vr-frames=54,000` and
  `--vr-frames=54_000` are the sustained cap,
  likewise the space/colon/slash/single-dash forms —
  instead of a not-a-count fallback to the probe run.
  Grouping is strict (one separator kind, never
  mixed; first group 1-3 digits, later groups exactly
  3): a misgrouped count (`54,00`, `,5400`, `5400,`,
  `54,,000`, `1,234_567`) stays not-a-count, never a
  guess; grouped over-cap (`54,001`, seconds
  `1,000`) keeps the named cap error and grouped
  zero (`0,000`) the named zero error, naming the
  value as typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in docs/M19-CI.md.
  Console `--vr-frames=5,400` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.77 Plus-signed counts
  (Dec 22, 2026): a count may carry one leading
  plus sign — `--vr-frames=+60`, the space/colon/
  slash/single-dash forms, and grouped `+54,000`
  are the same counts (likewise seconds/minutes) —
  instead of a not-a-count fallback to the probe
  run. Only one plus, only before a digit: `+`
  alone, `++60`, `+,5400`, a trailing `60+`, and
  any minus (`-60`, `+-60`) stay not-a-count;
  plus-signed over-cap (`+54001`) and zero (`+0`)
  keep their named errors naming the value as
  typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in docs/M19-CI.md.
  Console `--vr-frames=+60` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.78 Whitespace-padded counts
  (Dec 22, 2026): spaces/tabs padding a count are
  trimmed — `--vr-frames= 60 `, a quoted `" 60"`,
  and padded plus/grouped ` +54,000 ` are the same
  counts (likewise seconds/minutes and the colon/
  slash/single-dash forms) — instead of a
  not-a-count fallback to the probe run. Interior
  whitespace (`6 0`, `+ 60`, `54 ,000`) and a
  padding-only value stay not-a-count; padded
  over-cap and zero keep their named errors naming
  the value as typed, padding included. Plain
  digits unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr-frames= 60 ` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.79 Unit-suffixed counts
  (Dec 22, 2026): a count may carry its own unit —
  `--vr-frames=60f`, `--vr-seconds=60s`,
  `--vr-minutes=1m`, and the long forms
  `frames`/`seconds`/`minutes` (any case, likewise
  the space/colon/slash/single-dash forms) — instead
  of a not-a-count fallback to the probe run. Only
  the flag's own unit converts: a mismatched unit
  (`--vr-frames=60s`, `--vr-minutes=60s`) is never
  converted and stays not-a-count, as do a suffix
  alone and a doubled suffix; spaces/tabs between
  the count and the suffix are trimmed, so padded
  plus/grouped ` +54,000 frames ` works. Suffixed
  over-cap and zero keep their named errors naming
  the value as typed. Plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=60s` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.80 Fractional counts
  (Dec 22, 2026): a count may carry a decimal
  fraction — `--vr-minutes=0.5`, `--vr-seconds=1.5`,
  and `--vr-frames=60.0` (likewise the space/colon/
  slash/single-dash forms, with plus/grouping/
  padding/unit suffix) — instead of a not-a-count
  fallback to the probe run. Only a fraction landing
  on a whole frame converts: a fraction of a frame
  (`60.5` frames, `0.01` seconds) stays not-a-count,
  never rounded, as do a trailing/leading point,
  more than three fractional digits, and a second
  point. Fractional over-cap and zero keep their
  named errors naming the value as typed; the
  summary names the fraction as typed. Plain digits
  unchanged; after `--` ignored. Usage text names
  it. 8 new harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `--vr-minutes=0.5`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.81 Exponent counts
  (Dec 22, 2026): a count may carry a decimal
  exponent — `--vr-frames=5.4e4` is the cap,
  `--vr-seconds=1.5e1`, and `--vr-minutes=15e-1`
  (likewise the space/colon/slash/single-dash
  forms, with plus/grouping/padding/unit suffix)
  — instead of a not-a-count fallback to the probe
  run. The exponent only shifts the exact
  thousandths: a result below one thousandth
  (`1e-4` minutes) or off a whole frame (`605e-1`
  frames) stays not-a-count, never rounded, as do
  `e` alone, `1e`, `1e+`, and a second exponent.
  A huge exponent is the named over-cap error,
  never an overflow; exponent over-cap and zero
  keep their named errors naming the value as
  typed; the summary names the converted count.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks; stub
  and SDK counts in docs/M19-CI.md. Console
  `--vr-frames=5.4e4` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.82 Hexadecimal counts
  (Dec 22, 2026): a count may be hexadecimal —
  `--vr-frames=0xD2F0` is the cap,
  `--vr-seconds=0x3c`, and `--vr-minutes=0x1`
  (likewise the space/colon/slash/single-dash
  forms, with plus/padding/unit suffix) — instead
  of a not-a-count fallback to the probe run. Hex
  digits consume a trailing `f` (a digit, not the
  frames unit; `0x3c f` or the long unit still
  works), underscores may separate hex digits, and
  no fraction/exponent follows a hex count. `0x`
  alone, a non-hex letter, leading/trailing/doubled
  underscores, and a second `x` stay not-a-count. A
  huge hex count is the named over-cap error, never
  an overflow; hex over-cap and zero keep their
  named errors naming the value as typed. Plain
  digits unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr-frames=0x3c` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.83 Binary counts
  (Dec 22, 2026): a count may be binary —
  `--vr-frames=0b1101001011110000` is the cap,
  `--vr-seconds=0b111100`, and `--vr-minutes=0b1`
  (likewise the space/colon/slash/single-dash
  forms, with plus/padding/unit suffix) — instead
  of a not-a-count fallback to the probe run.
  Underscores may separate binary digits, and no
  fraction/exponent follows a binary count. `0b`
  alone, a digit past 1, leading/trailing/doubled
  underscores, and a second `b` stay not-a-count. A
  huge binary count is the named over-cap error,
  never an overflow; binary over-cap and zero keep
  their named errors naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks; stub
  and SDK counts in docs/M19-CI.md. Console
  `--vr-frames=0b111100` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.84 Octal counts
  (Dec 22, 2026): a count may be octal —
  `--vr-frames=0o151360` is the cap,
  `--vr-seconds=0o74`, and `--vr-minutes=0o1`
  (likewise the space/colon/slash/single-dash
  forms, with plus/padding/unit suffix) — instead
  of a not-a-count fallback to the probe run. A
  leading zero alone stays decimal (`074` is 74),
  never silently octal. Underscores may separate
  octal digits, and no fraction/exponent follows
  an octal count. `0o` alone, a digit past 7,
  leading/trailing/doubled underscores, and a
  second `o` stay not-a-count. A huge octal count
  is the named over-cap error, never an overflow;
  octal over-cap and zero keep their named errors
  naming the value as typed. Plain digits
  unchanged; after `--` ignored. Usage text names
  it. 8 new harness checks; stub and SDK counts
  in docs/M19-CI.md. Console `--vr-frames=0o74`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.85 Explicit decimal counts
  (Dec 22, 2026): a count may name decimal
  explicitly — `--vr-frames=0d54000` is the cap,
  `--vr-seconds=0d60`, and `--vr-minutes=0d1`
  (likewise the space/colon/slash/single-dash
  forms, with plus/padding/unit suffix) — instead
  of a not-a-count fallback to the probe run, so a
  generated invocation never has to guess whether
  a leading zero meant octal. Underscores may
  separate decimal digits, and no fraction,
  exponent, or comma grouping follows the prefix
  (plain digits keep those). `0d` alone, a letter,
  leading/trailing/doubled underscores, and a
  second `d` stay not-a-count. A huge decimal
  count is the named over-cap error, never an
  overflow; decimal over-cap and zero keep their
  named errors naming the value as typed. Plain
  digits unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-frames=0d60` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.86 Ratio counts
  (Dec 22, 2026): a count may be a ratio of two
  plain decimal integers — `--vr-minutes=1/2` is
  half a minute, `--vr-seconds=3/2` is 1.5
  seconds, and `--vr-frames=120/2` is 60 frames
  (likewise the space/colon/slash/single-dash
  forms, with plus/padding/unit suffix) — instead
  of a not-a-count fallback to the probe run.
  Only a ratio exact to a thousandth of the unit
  converts; `1/3` of a minute, a zero
  denominator, a missing side, a second slash,
  interior whitespace, and any non-digit side
  stay not-a-count, never rounded. A huge ratio
  is the named over-cap error, never an
  overflow; ratio over-cap and zero keep their
  named errors naming the value as typed. Plain
  digits unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-minutes=1/2` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.87 Percent-of-cap counts
  (Dec 22, 2026): a count may be a percentage of
  its flag's cap — `--vr-frames=50%` is half the
  sustained cap, `--vr-seconds=10%` is 60
  seconds, and `--vr-minutes=10%` is 1 minute
  (likewise the space/colon/slash/single-dash
  forms, with plus/padding/unit suffix) — instead
  of a not-a-count fallback to the probe run.
  The percentage is a plain decimal (grouping, at
  most three fractional digits; no ratio, radix,
  or exponent before the `%`), and only one exact
  to a thousandth of the unit converts; `0.001%`
  of a minute, `%` alone, a second `%`, interior
  whitespace, and a trailing point stay
  not-a-count, never rounded. Past `100%` is the
  named over-cap error, never an overflow,
  however large the literal; `0%` keeps its named
  zero error naming the value as typed. Plain
  digits unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=10%` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.88 Clock-duration counts
  (Dec 22, 2026): a duration count may be clock
  form — `--vr-seconds=1:30` is 90 seconds,
  `--vr-minutes=1:30` is 1.5 minutes, and `10:00`
  is either cap (likewise the space/colon/slash/
  single-dash forms, with plus/padding/unit
  suffix) — instead of a not-a-count fallback to
  the probe run. Minutes and exactly two second
  digits (00–59), with an optional fraction of at
  most three digits after the seconds; only the
  duration flags convert — a colon count on
  `--vr-frames` stays not-a-count, never guessed
  as time. Only a clock exact to a thousandth of
  the unit converts; `0:01` of a minute, a second
  colon, one or three second digits, seconds past
  59, a missing side, interior whitespace, and a
  trailing point stay not-a-count, never rounded.
  Past the cap is the named over-cap error, never
  an overflow, however large the minute side;
  `0:00` keeps its named zero error naming the
  value as typed. Plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console `--vr-seconds=1:30`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.
- [x] M19.89 ISO 8601 duration counts
  (Dec 22, 2026): a duration count may be an
  ISO 8601 duration — `--vr-seconds=PT1M30S` is
  90 seconds, `--vr-minutes=PT1M30S` is 1.5
  minutes, and `PT10M` is either cap (likewise
  the space/colon/slash/single-dash forms, with
  plus/padding) — instead of a not-a-count
  fallback to the probe run. Time part only
  (`PT...`), hours then minutes then seconds,
  each at most once and in that order,
  case-insensitive, with an optional fraction
  (point or comma, at most three digits) on the
  last component only; only the duration flags
  convert — an ISO duration on `--vr-frames`
  stays not-a-count, never guessed as time.
  Only a duration exact to a thousandth of the
  unit converts; `PT1S` of a minute, a date part
  (`P1D`), `PT` alone, a repeated or
  out-of-order component, a missing designator,
  interior whitespace, and a trailing point stay
  not-a-count, never rounded. Past the cap is
  the named over-cap error, never an overflow,
  however large a component; `PT0S` keeps its
  named zero error naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=PT1M30S` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.90 compound duration counts
  (Dec 22, 2026): a duration count may be
  compound units — `--vr-seconds=1m30s` is
  90 seconds, `--vr-minutes=1m30s` is 1.5
  minutes, `10m` is either cap, and
  `--vr-seconds=2m` is 120 seconds (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding) — instead of a not-a-count
  fallback to the probe run. Hours then
  minutes then seconds, each at most once and
  in that order, case-insensitive, long unit
  words too (h/hr/hrs/hour/hours,
  m/min/mins/minute/minutes,
  s/sec/secs/second/seconds), with an
  optional fraction (point, at most three
  digits) on the last component only; only
  the duration flags convert — a compound
  duration on `--vr-frames` stays
  not-a-count, never guessed as time. A lone
  own-unit suffix keeps the M19.79 parse and
  a lone seconds suffix on `--vr-minutes`
  stays its mismatched suffix (`60s` there
  is still not-a-count; `0m30s` is the
  compound half minute). Only a duration
  exact to a thousandth of the unit
  converts; `0m1s` of a minute, a repeated
  or out-of-order component, a missing unit
  or number, a fraction before the last
  component, interior whitespace, and a
  trailing point stay not-a-count, never
  rounded. Past the cap is the named
  over-cap error, never an overflow,
  however large a component (`999999h`);
  `0m0s` keeps its named zero error naming
  the value as typed. Plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=1m30s` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.91 millisecond compound durations
  (Dec 22, 2026): a compound duration may end
  in milliseconds — `--vr-seconds=500ms` is
  half a second, `--vr-seconds=1m30s500ms`
  is 90.5 seconds, `--vr-minutes=30000ms` is
  half a minute, and `600000ms` is either cap
  (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding) — instead of a not-a-count
  fallback to the probe run. Milliseconds come
  after seconds, at most once, case-insensitive,
  long unit words too
  (ms/msec/msecs/millisecond/milliseconds);
  only the duration flags convert —
  milliseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a millisecond
  (`1.5ms`), `500ms` of a minute, a
  millisecond count landing off a whole frame
  (`10ms`), a repeated or out-of-order
  component, a missing unit, and interior
  whitespace stay not-a-count, never rounded.
  Past the cap is the named over-cap error,
  never an overflow, however large the
  component (`999999ms`); `0ms` keeps its
  named zero error naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1m30s500ms` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.92 microsecond compound durations
  (Dec 22, 2026): a compound duration may end
  in microseconds — `--vr-seconds=500000us` is
  half a second, `--vr-seconds=1s500000us`
  is 1.5 seconds, `--vr-minutes=30000000us` is
  half a minute, and `600000000us` is either cap
  (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding) — instead of a not-a-count
  fallback to the probe run. Microseconds come
  after milliseconds, at most once,
  case-insensitive, long unit words too
  (us/usec/usecs/microsecond/microseconds);
  only the duration flags convert —
  microseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a microsecond
  (`1.5us`), a microsecond count not a whole
  millisecond (`1500us`), `500000us` of a
  minute, a count landing off a whole frame
  (`10000us`), a repeated or out-of-order
  component, a missing unit, and interior
  whitespace stay not-a-count, never rounded.
  Past the cap is the named over-cap error,
  never an overflow, however large the
  component (`999999999us`); `0us` keeps its
  named zero error naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1s500000us` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.93 nanosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in nanoseconds — `--vr-seconds=500000000ns`
  is half a second,
  `--vr-seconds=1s500000000ns` is 1.5 seconds,
  `--vr-minutes=30000000000ns` is half a minute,
  and `600000000000ns` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding) —
  instead of a not-a-count fallback to the probe
  run. Nanoseconds come after microseconds, at
  most once, case-insensitive, long unit words
  too (ns/nsec/nsecs/nanosecond/nanoseconds);
  only the duration flags convert — nanoseconds
  on `--vr-frames` stay not-a-count, never
  guessed as time. Only a duration exact to a
  thousandth of the unit converts; a fraction
  of a nanosecond (`1.5ns`), a nanosecond count
  not a whole millisecond (`1500000ns`),
  `500000000ns` of a minute, a count landing
  off a whole frame (`10000000ns`), a repeated
  or out-of-order component, a missing unit,
  and interior whitespace stay not-a-count,
  never rounded. Past the cap is the named
  over-cap error, never an overflow, however
  large the component (`999999000000ns`; the
  raised saturation bound saturates the total
  for huge hour components too); `0ns` keeps
  its named zero error naming the value as
  typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s500000000ns` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.94 picosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in picoseconds — `--vr-seconds=500000000000ps`
  is half a second,
  `--vr-seconds=1s500000000000ps` is 1.5
  seconds, `--vr-minutes=30000000000000ps` is
  half a minute, and `600000000000000ps` is
  either cap (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Picoseconds come
  after nanoseconds, at most once,
  case-insensitive, long unit words too
  (ps/psec/psecs/picosecond/picoseconds); only
  the duration flags convert — picoseconds on
  `--vr-frames` stay not-a-count, never guessed
  as time. Only a duration exact to a
  thousandth of the unit converts; a fraction
  of a picosecond (`1.5ps`), a picosecond count
  not a whole millisecond (`1500000000ps`),
  `500000000000ps` of a minute, a count landing
  off a whole frame (`10000000000ps`), a
  repeated or out-of-order component, a missing
  unit, and interior whitespace stay
  not-a-count, never rounded. Past the cap is
  the named over-cap error, never an overflow,
  however large the component
  (`999999000000000ps`; the raised saturation
  bound saturates the total for huge hour
  components too); `0ps` keeps its named zero
  error naming the value as typed. Plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr-seconds=1s500000000000ps` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.95 femtosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in femtoseconds —
  `--vr-seconds=500000000000000fs` is half a
  second, `--vr-seconds=1s500000000000000fs`
  is 1.5 seconds,
  `--vr-minutes=30000000000000000fs` is half
  a minute, and `600000000000000000fs` is
  either cap (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Femtoseconds come
  after picoseconds, at most once,
  case-insensitive, long unit words too
  (fs/fsec/fsecs/femtosecond/femtoseconds);
  only the duration flags convert —
  femtoseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a femtosecond
  (`1.5fs`), a femtosecond count not a whole
  millisecond (`1500000000000fs`),
  `500000000000000fs` of a minute, a count
  landing off a whole frame
  (`10000000000000fs`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. Past the cap is the named over-cap
  error, never an overflow, however large the
  component (`999999000000000000fs`; the
  saturation bound raised past the femtosecond
  cap stays inside uint64_t and the
  millisecond total saturates, so huge hour
  components saturate too); `0fs` keeps its
  named zero error naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1s500000000000000fs`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.96 attosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in attoseconds —
  `--vr-seconds=500000000000000000as` is half a
  second, `--vr-seconds=1s500000000000000000as`
  is 1.5 seconds,
  `--vr-minutes=30000000000000000000as` is half
  a minute, and `600000000000000000000as` is
  either cap (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Attoseconds come
  after femtoseconds, at most once,
  case-insensitive, long unit words too
  (as/asec/asecs/attosecond/attoseconds);
  only the duration flags convert —
  attoseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of an attosecond
  (`1.5as`), an attosecond count not a whole
  millisecond (`1500000000000as`),
  `500000000000000000as` of a minute, a count
  landing off a whole frame
  (`10000000000000000as`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. The cap count itself overflows
  uint64_t, so this component converts from
  its digit string (exactness is the last
  fifteen digits all zero; the millisecond
  quotient saturates past the cap): past the
  cap is the named over-cap error, never an
  overflow, however large the component
  (`999999000000000000000000as`); `0as` keeps
  its named zero error naming the value as
  typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s500000000000000000as`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.97 zeptosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in zeptoseconds —
  `--vr-seconds=500000000000000000000zs` is half
  a second, `--vr-seconds=1s500000000000000000000zs`
  is 1.5 seconds,
  `--vr-minutes=30000000000000000000000zs` is
  half a minute, and
  `600000000000000000000000zs` is either cap
  (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Zeptoseconds come
  after attoseconds, at most once,
  case-insensitive, long unit words too
  (zs/zsec/zsecs/zeptosecond/zeptoseconds);
  only the duration flags convert —
  zeptoseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a zeptosecond
  (`1.5zs`), a zeptosecond count not a whole
  millisecond (`1500000000000000000zs`),
  `500000000000000000000zs` of a minute, a
  count landing off a whole frame
  (`10000000000000000000zs`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. The cap count itself overflows
  uint64_t, so this component converts from
  its digit string (exactness is the last
  eighteen digits all zero; the millisecond
  quotient saturates past the cap): past the
  cap is the named over-cap error, never an
  overflow, however large the component
  (`999999000000000000000000000zs`); `0zs`
  keeps its named zero error naming the value
  as typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s500000000000000000000zs`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.98 yoctosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in yoctoseconds —
  `--vr-seconds=500000000000000000000000ys` is half
  a second, `--vr-seconds=1s500000000000000000000000ys`
  is 1.5 seconds,
  `--vr-minutes=30000000000000000000000000ys` is
  half a minute, and
  `600000000000000000000000000ys` is either cap
  (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Yoctoseconds come
  after zeptoseconds, at most once,
  case-insensitive, long unit words too
  (ys/ysec/ysecs/yoctosecond/yoctoseconds);
  only the duration flags convert —
  yoctoseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a yoctosecond
  (`1.5ys`), a yoctosecond count not a whole
  millisecond (`1500000000000000000000ys`),
  `500000000000000000000000ys` of a minute, a
  count landing off a whole frame
  (`10000000000000000000000ys`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. The cap count itself overflows
  uint64_t, so this component converts from
  its digit string (exactness is the last
  twenty-one digits all zero; the millisecond
  quotient saturates past the cap): past the
  cap is the named over-cap error, never an
  overflow, however large the component
  (`999999000000000000000000000000ys`); `0ys`
  keeps its named zero error naming the value
  as typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s500000000000000000000000ys`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.99 rontosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in rontoseconds —
  `--vr-seconds=500000000000000000000000000rs` is half
  a second, `--vr-seconds=1s500000000000000000000000000rs`
  is 1.5 seconds,
  `--vr-minutes=30000000000000000000000000000rs` is
  half a minute, and
  `600000000000000000000000000000rs` is either cap
  (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Rontoseconds come
  after yoctoseconds, at most once,
  case-insensitive, long unit words too
  (rs/rsec/rsecs/rontosecond/rontoseconds);
  only the duration flags convert —
  rontoseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a rontosecond
  (`1.5rs`), a rontosecond count not a whole
  millisecond (`1500000000000000000000000rs`),
  `500000000000000000000000000rs` of a minute, a
  count landing off a whole frame
  (`10000000000000000000000000rs`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. The cap count itself overflows
  uint64_t, so this component converts from
  its digit string (exactness is the last
  twenty-four digits all zero; the millisecond
  quotient saturates past the cap): past the
  cap is the named over-cap error, never an
  overflow, however large the component
  (`999999000000000000000000000000000rs`); `0rs`
  keeps its named zero error naming the value
  as typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s500000000000000000000000000rs`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.100 quectosecond compound durations
  (Dec 22, 2026): a compound duration may end
  in quectoseconds —
  `--vr-seconds=500000000000000000000000000000qs` is half
  a second, `--vr-seconds=1s500000000000000000000000000000qs`
  is 1.5 seconds,
  `--vr-minutes=30000000000000000000000000000000qs` is
  half a minute, and
  `600000000000000000000000000000000qs` is either cap
  (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Quectoseconds come
  after rontoseconds, at most once,
  case-insensitive, long unit words too
  (qs/qsec/qsecs/quectosecond/quectoseconds);
  only the duration flags convert —
  quectoseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a fraction of a quectosecond
  (`1.5qs`), a quectosecond count not a whole
  millisecond (`1500000000000000000000000000qs`),
  `500000000000000000000000000000qs` of a minute, a
  count landing off a whole frame
  (`10000000000000000000000000000qs`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. The cap count itself overflows
  uint64_t, so this component converts from
  its digit string (exactness is the last
  twenty-seven digits all zero; the millisecond
  quotient saturates past the cap): past the
  cap is the named over-cap error, never an
  overflow, however large the component
  (`999999000000000000000000000000000000qs`); `0qs`
  keeps its named zero error naming the value
  as typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s500000000000000000000000000000qs`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.101 decisecond compound durations
  (Dec 22, 2026): a compound duration may carry
  deciseconds — `--vr-seconds=5ds` is half a
  second, `--vr-seconds=1s5ds` is 1.5 seconds,
  `--vr-minutes=300ds` is half a minute, and
  `6000ds` is either cap (likewise the
  space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding) —
  instead of a not-a-count fallback to the
  probe run. Deciseconds come after seconds
  and before milliseconds, at most once,
  case-insensitive, long unit words too
  (ds/dsec/dsecs/decisecond/deciseconds); only
  the duration flags convert — deciseconds on
  `--vr-frames` stay not-a-count, never guessed
  as time. Only a duration exact to a
  thousandth of the unit converts; a decisecond
  fraction below a whole millisecond
  (`1.001ds`), `5ds` of a minute, a count
  landing off a whole frame (`0.1ds`), a
  repeated or out-of-order component, a missing
  unit, and interior whitespace stay
  not-a-count, never rounded. Past the cap is
  the named over-cap error, never an overflow,
  however large the component (`999999ds`);
  `0ds` keeps its named zero error naming the
  value as typed. Plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1s5ds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.102 centisecond compound durations
  (Dec 22, 2026): a compound duration may carry
  centiseconds — `--vr-seconds=50cs` is half a
  second, `--vr-seconds=1s50cs` is 1.5 seconds,
  `--vr-minutes=3000cs` is half a minute, and
  `60000cs` is either cap (likewise the
  space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding) —
  instead of a not-a-count fallback to the
  probe run. Centiseconds come after
  deciseconds and before milliseconds, at most
  once, case-insensitive, long unit words too
  (cs/csec/csecs/centisecond/centiseconds);
  only the duration flags convert —
  centiseconds on `--vr-frames` stay
  not-a-count, never guessed as time. Only a
  duration exact to a thousandth of the unit
  converts; a centisecond fraction below a
  whole millisecond (`1.001cs`), `50cs` of a
  minute, a count landing off a whole frame
  (`0.1cs`), a repeated or out-of-order
  component, a missing unit, and interior
  whitespace stay not-a-count, never rounded.
  Past the cap is the named over-cap error,
  never an overflow, however large the
  component (`999999cs`); `0cs` keeps its
  named zero error naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1s50cs` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.103 day compound durations
  (Dec 22, 2026): a compound duration may carry
  days — `--vr-seconds=0.001d` is 86.4 seconds,
  `--vr-seconds=0d1m30s` is 90 seconds,
  `--vr-minutes=0.005d` is 7.2 minutes (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding) —
  instead of a not-a-count fallback to the
  probe run. Days come before hours, at most
  once, case-insensitive, long unit words too
  (d/day/days); only the duration flags convert
  — days on `--vr-frames` stay not-a-count,
  never guessed as time. A day fraction exact
  to a thousandth converts; a fraction before a
  finer component (`0.001d30s`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. The explicit-decimal prefix keeps
  its parse (`0d60` is still decimal 60), while
  `0d` alone is now the named zero error. Past
  the cap is the named over-cap error, never an
  overflow, however large the component
  (`999999d`, `1d`); `0d` keeps its named zero
  error naming the value as typed. Plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr-seconds=0d1m30s` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.104 week compound durations
  (Dec 22, 2026): a compound duration may carry
  weeks — `--vr-seconds=0w1m30s` is 90 seconds,
  `--vr-minutes=0w0d1m30s` is 1.5 minutes
  (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding) — instead of a not-a-count
  fallback to the probe run. Weeks come before
  days, at most once, case-insensitive, long
  unit words too (w/week/weeks); only the
  duration flags convert — weeks on
  `--vr-frames` stay not-a-count, never guessed
  as time. The smallest nonzero week fraction
  exact to a thousandth (`0.001w`, 604.8 s) is
  already past either cap, so it is the named
  over-cap error, never rounded down; a fraction
  before a finer component (`0.001w30s`), a
  repeated or out-of-order component, a missing
  unit, and interior whitespace stay
  not-a-count, never rounded. Past the cap is
  the named over-cap error, never an overflow,
  however large the component (`999999w`, `1w`);
  `0w` keeps its named zero error naming the
  value as typed. Plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=0w1m30s` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.105 fortnight compound durations
  (Dec 22, 2026): a compound duration may carry
  fortnights — `--vr-seconds=0fn1m30s` is 90
  seconds, `--vr-minutes=0fn0w0d1m30s` is 1.5
  minutes (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Fortnights (exactly
  14 days; a month/year has no fixed length, so
  neither is guessed) come before weeks, at most
  once, case-insensitive, long unit words too
  (fn/fortnight/fortnights); only the duration
  flags convert — fortnights on `--vr-frames`
  stay not-a-count, never guessed as time. The
  smallest nonzero fortnight fraction exact to a
  thousandth (`0.001fn`, 1209.6 s) is already
  past either cap, so it is the named over-cap
  error, never rounded down; a fraction before a
  finer component (`0.001fn30s`), a repeated or
  out-of-order component, a missing unit, and
  interior whitespace stay not-a-count, never
  rounded. Past the cap is the named over-cap
  error, never an overflow, however large the
  component (`999999fn`, `1fn`); `0fn` keeps its
  named zero error naming the value as typed.
  Plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=0fn1m30s` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.106 ISO 8601 date-part durations
  (Dec 22, 2026): an ISO 8601 duration may carry
  a date part — `--vr-seconds=P0DT1M30S` is 90
  seconds, `--vr-minutes=P0W0DT1M30S` is 1.5
  minutes (likewise the space/colon/slash/
  single-dash/underscore/abbreviation forms,
  with plus/padding) — instead of a not-a-count
  fallback to the probe run. Weeks then days
  before the `T`, fixed lengths only (week 7
  days, day 24 h); years and months have no
  fixed length, so neither is guessed (`P1Y`,
  date-part `P1M` stay not-a-count; `M` after
  `T` is minutes as before). Each component at
  most once, in order, case-insensitive,
  fraction (point/comma, at most three digits)
  on the last component only; only the duration
  flags convert — a date part on `--vr-frames`
  stays not-a-count, never guessed as time.
  `P0.001D` is 86.4 seconds and converts; the
  smallest nonzero week fraction (`P0.001W`,
  604.8 s) is already past either cap, so it is
  the named over-cap error, never rounded down;
  a fraction before a finer component
  (`P0.001DT30S`), `T` with no time components
  (`P0DT`), `P` alone, a repeated or
  out-of-order component, a missing designator
  or number, interior whitespace, and a
  trailing point stay not-a-count, never
  rounded. Past the cap is the named over-cap
  error, never an overflow, however large the
  component (`P999999W`, `P1D`, `P1W`); `P0W`
  keeps its named zero error naming the value
  as typed. Plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=P0DT1M30S` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.107 Clock hours durations
  (Dec 22, 2026): a clock duration may carry
  hours — `--vr-seconds=0:01:30` is 90 seconds,
  `--vr-minutes=0:01:30` is 1.5 minutes,
  `0:10:00` is either cap (likewise the space/
  colon/slash/single-dash/underscore/abbreviation
  forms, with plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. Hours
  any digits, then exactly two minute digits and
  two second digits, each 00-59, optional
  fraction (at most three digits) after the
  seconds; only the duration flags convert — an
  hours clock on `--vr-frames` stays not-a-count,
  never guessed as time. Only a clock exact to a
  thousandth of the unit converts (`0:00:01` of a
  minute stays not-a-count, never rounded); a
  third colon, one/three minute or second digits,
  minutes/seconds past 59, a missing side,
  interior whitespace, and a trailing point stay
  not-a-count. Past the cap is the named over-cap
  error, never an overflow, however large the
  hour side (`999999:00:00`, `1:00:00`); `0:00:00`
  keeps its named zero error naming the value as
  typed. The M19.88 harness check that pinned
  `1:30:00` as malformed now pins a third colon
  there, with `1:00:00` covered as over-cap in
  the new checks. Plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=0:01:30` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.108 Clock days durations
  (Dec 22, 2026): a clock duration may carry
  days — `--vr-seconds=0:00:01:30` is 90 seconds,
  `--vr-minutes=0:00:01:30` is 1.5 minutes,
  `0:00:10:00` is either cap (likewise the space/
  colon/slash/single-dash/underscore/abbreviation
  forms, with plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. Days
  any digits, then exactly two hour digits
  00-23, two minute digits and two second
  digits each 00-59, optional fraction (at most
  three digits) after the seconds; only the
  duration flags convert — a days clock on
  `--vr-frames` stays not-a-count, never guessed
  as time. Only a clock exact to a thousandth
  of the unit converts (`0:00:00:01` of a minute
  stays not-a-count, never rounded); a fourth
  colon, one/three hour, minute or second
  digits, hours past 23, minutes/seconds past
  59, a missing side, interior whitespace, and a
  trailing point stay not-a-count. Past the cap
  is the named over-cap error, never an
  overflow, however large the day side
  (`999999:00:00:00`, `1:00:00:00`);
  `0:00:00:00` keeps its named zero error naming
  the value as typed. The M19.107 harness check
  that pinned `0:01:30:00` as a third colon now
  pins a fourth colon there, with that value a
  days clock past the cap. Plain digits and the
  M:SS / H:MM:SS forms unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=0:00:01:30` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.109 Clock weeks durations
  (Dec 22, 2026): a clock duration may carry
  weeks — `--vr-seconds=0:00:00:01:30` is 90
  seconds, `--vr-minutes=0:00:00:01:30` is 1.5
  minutes, `0:00:00:10:00` is either cap
  (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with plus/
  padding/unit) — instead of a not-a-count
  fallback to the probe run. Weeks any digits,
  then exactly two day digits 00-06, two hour
  digits 00-23, two minute digits and two
  second digits each 00-59, optional fraction
  (at most three digits) after the seconds;
  only the duration flags convert — a weeks
  clock on `--vr-frames` stays not-a-count,
  never guessed as time. Only a clock exact to
  a thousandth of the unit converts
  (`0:00:00:00:01` of a minute stays
  not-a-count, never rounded); a fifth colon,
  one/three day, hour, minute or second digits,
  days past 6, hours past 23, minutes/seconds
  past 59, a missing side, interior whitespace,
  and a trailing point stay not-a-count. Past
  the cap is the named over-cap error, never an
  overflow, however large the week side
  (`999999:00:00:00:00`, `1:00:00:00:00`);
  `0:00:00:00:00` keeps its named zero error
  naming the value as typed. The M19.108
  harness checks that pinned `0:00:01:30:00` as
  a fourth colon now pin a fifth colon there,
  with that value a weeks clock past the cap.
  Plain digits and the M:SS / H:MM:SS /
  D:HH:MM:SS forms unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=0:00:00:01:30` exercised
  locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.110 Clock fortnights durations
  (Dec 22, 2026): a clock duration may carry
  fortnights — `--vr-seconds=0:00:00:00:01:30`
  is 90 seconds, `--vr-minutes=0:00:00:00:01:30`
  is 1.5 minutes, `0:00:00:00:10:00` is either
  cap (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with plus/
  padding/unit) — instead of a not-a-count
  fallback to the probe run. Fortnights any
  digits (exactly 14 days; month/year not
  guessed), then exactly two week digits 00-01,
  two day digits 00-06, two hour digits 00-23,
  two minute digits and two second digits each
  00-59, optional fraction (at most three
  digits) after the seconds; only the duration
  flags convert — a fortnights clock on
  `--vr-frames` stays not-a-count, never guessed
  as time. Only a clock exact to a thousandth
  of the unit converts (`0:00:00:00:00:01` of a
  minute stays not-a-count, never rounded); a
  sixth colon, one/three week, day, hour, minute
  or second digits, weeks past 1, days past 6,
  hours past 23, minutes/seconds past 59, a
  missing side, interior whitespace, and a
  trailing point stay not-a-count. Past the cap
  is the named over-cap error, never an
  overflow, however large the fortnight side
  (`999999:00:00:00:00:00`,
  `1:00:00:00:00:00`); `0:00:00:00:00:00`
  keeps its named zero error naming the value
  as typed. The M19.109 harness checks that
  pinned `0:00:00:01:30:00` as a fifth colon
  now pin a sixth colon there, with that value
  a fortnights clock past the cap. Plain digits
  and the M:SS / H:MM:SS / D:HH:MM:SS /
  W:DD:HH:MM:SS forms unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=0:00:00:00:01:30` exercised
  locally. The first CI run on this step failed
  both Windows jobs with fatal error C1128
  (probe_harness.cpp crossed the COFF section
  limit); CMake now compiles the harness with
  /bigobj under MSVC. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.111 Space-separated compound durations
  (Dec 22, 2026): a compound duration may
  separate its components with spaces/tabs —
  `--vr-seconds=1m 30s` is 90 seconds,
  `--vr-minutes=1m 30s` is 1.5 minutes,
  `10m 0s` is either cap (likewise the space/
  colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. One or more spaces/tabs between
  components only: after a unit, before the
  next component's digits; never between a
  number and its unit (`1 m30s`, `1m 30 s` stay
  not-a-count), and a separator with no
  following component is not an empty
  component. All compound rules stand (order,
  at most once, fraction on the last component
  only, exact to a thousandth); only the
  duration flags convert — a spaced compound
  on `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h 0m`); `0m 0s`
  keeps its named zero error naming the value
  as typed. The earlier harness checks that
  pinned spaced compounds as malformed now pin
  a space inside a component there. Joined
  compound and plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1m 30s` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.112 Fully spaced compound durations
  (Dec 22, 2026): spaces/tabs may also sit
  between a compound component's number and
  its unit — `--vr-seconds=1 minute 30 seconds`
  is 90 seconds, `--vr-minutes=1 m 30 s` is 1.5
  minutes, `10 m 0 s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run; a lone own-unit suffix already
  allowed the space. One or more spaces/tabs
  after the number (fraction included, `1.5 m`
  on the last component) and before the unit
  word only: never inside the digits or before
  the fraction point (`1 0m30s`, `1 .5m` stay
  not-a-count), and a separator with no unit
  after it (`1 m 30`, `1 30 s`) is not an empty
  unit. All compound rules stand (order, at
  most once, fraction on the last component
  only, exact to a thousandth); only the
  duration flags convert — a fully spaced
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999 h 0 m`);
  `0 m 0 s` keeps its named zero error naming
  the value as typed. The earlier harness
  checks that pinned a space before a unit as
  malformed now pin a space inside the digits
  there. Joined/component-spaced compound and
  plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1 minute 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.113 Conjoined compound durations
  (Dec 22, 2026): compound components may be
  joined by the conjunction "and" —
  `--vr-seconds=1 minute and 30 seconds` is 90
  seconds, `--vr-minutes=1m and 30s` is 1.5
  minutes, `10m and 0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The conjunction sits between
  components only, case-insensitive, with one
  or more spaces/tabs on each side and a
  component after it: a leading, trailing, or
  doubled "and", "and" glued to a number or
  unit (`1mand 30s`, `1m and30s`), and "and"
  with no following component stay not-a-count.
  All compound rules stand (order, at most
  once, fraction on the last component only,
  exact to a thousandth); only the duration
  flags convert — a conjoined compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h and 0m`);
  `0m and 0s` keeps its named zero error naming
  the value as typed. Joined/spaced compound
  and plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute and 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.114 Comma-separated compound
  durations (Dec 22, 2026): compound
  components may be separated by a comma,
  optionally followed by "and" (Oxford style)
  — `--vr-seconds=1 minute, 30 seconds` is 90
  seconds, `--vr-minutes=1m, and 30s` is 1.5
  minutes, `10m, 0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The comma sits between components
  only: after a unit, before the next
  component, spaces/tabs allowed around the
  comma and around the optional "and", but
  "and" still needs spaces/tabs on each side.
  A leading, trailing, or doubled comma, a
  comma glued inside a component (between
  number and unit, `1, m30s`), a comma with
  no following component, and comma+"and" with
  no following component stay not-a-count; a
  comma inside the digits stays thousands
  grouping (`54,000`), never a separator. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — a comma compound on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow, however large a component
  (`999999h, 0m`); `0m, 0s` keeps its named
  zero error naming the value as typed.
  Joined/spaced/conjoined compound and plain
  digits unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks; stub
  and SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=1 minute, 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.115 Plus-separated compound
  durations (Dec 22, 2026): compound
  components may be separated by a plus sign
  — `--vr-seconds=1 minute + 30 seconds` is 90
  seconds, `--vr-minutes=1m+30s` is 1.5
  minutes, `10m+0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The plus sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading plus stays the value's
  sign, never a separator; a trailing or
  doubled plus, a plus glued inside a
  component (between number and unit,
  `1+ m30s`), a plus with no following
  component, and plus mixed with comma or
  "and" stay not-a-count. All compound rules
  stand (order, at most once, fraction on the
  last component only, exact to a thousandth);
  only the duration flags convert — a plus
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h+0m`);
  `0m+0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma compound and plain digits unchanged;
  after `--` ignored. Usage text names it. 8
  new harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute + 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.116 Semicolon-separated compound
  durations (Dec 22, 2026): compound
  components may be separated by a semicolon
  — `--vr-seconds=1 minute; 30 seconds` is 90
  seconds, `--vr-minutes=1m;30s` is 1.5
  minutes, `10m;0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The semicolon sits between
  components only: after a unit, before the
  next component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  semicolon, a semicolon glued inside a
  component (between number and unit,
  `1; m30s`), a semicolon with no following
  component, and semicolon mixed with comma,
  plus, or "and" stay not-a-count. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — a semicolon compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h;0m`); `0m;0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus compound and plain digits unchanged;
  after `--` ignored. Usage text names it. 8
  new harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute; 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.117 Ampersand-separated compound
  durations (Dec 22, 2026): compound
  components may be separated by an ampersand
  — `--vr-seconds=1 minute & 30 seconds` is 90
  seconds, `--vr-minutes=1m&30s` is 1.5
  minutes, `10m&0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The ampersand sits between
  components only: after a unit, before the
  next component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  ampersand, an ampersand glued inside a
  component (between number and unit,
  `1& m30s`), an ampersand with no following
  component, and ampersand mixed with comma,
  plus, semicolon, or "and" stay not-a-count.
  All compound rules stand (order, at most
  once, fraction on the last component only,
  exact to a thousandth); only the duration
  flags convert — an ampersand compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h&0m`); `0m&0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon compound and plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=1 minute & 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.118 Pipe-separated compound
  durations (Dec 22, 2026): compound
  components may be separated by a pipe
  — `--vr-seconds=1 minute | 30 seconds` is 90
  seconds, `--vr-minutes=1m|30s` is 1.5
  minutes, `10m|0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The pipe sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  pipe, a pipe glued inside a component
  (between number and unit, `1| m30s`), a pipe
  with no following component, and pipe mixed
  with comma, plus, semicolon, ampersand, or
  "and" stay not-a-count. All compound rules
  stand (order, at most once, fraction on the
  last component only, exact to a thousandth);
  only the duration flags convert — a pipe
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h|0m`);
  `0m|0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand compound and
  plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1 minute | 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.119 Hyphen-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a hyphen
  — `--vr-seconds=1 minute - 30 seconds` is 90
  seconds, `--vr-minutes=1m-30s` is 1.5
  minutes, `10m-0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The hyphen sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading hyphen stays the
  value's sign, never a separator; a trailing
  or doubled hyphen, a hyphen glued inside a
  component (between number and unit,
  `1- m30s`), a hyphen with no following
  component, and hyphen mixed with comma,
  plus, semicolon, ampersand, pipe, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth); only
  the duration flags convert — a hyphen
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h-0m`);
  `0m-0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe compound
  and plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute - 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.120 Slash-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a slash
  — `--vr-seconds=1 minute / 30 seconds` is 90
  seconds, `--vr-minutes=1m/30s` is 1.5
  minutes, `10m/0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The slash sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  slash, a slash glued inside a component
  (between number and unit, `1/ m30s`), a
  slash with no following component, and
  slash mixed with comma, plus, semicolon,
  ampersand, pipe, hyphen, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth); only
  the duration flags convert — a slash
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. A plain ratio
  (`3/2`, M19.86) has no unit before its slash
  and keeps its ratio meaning unchanged. Past
  the cap is the named over-cap error, never
  an overflow, however large a component
  (`999999h/0m`); `0m/0s` keeps its named zero
  error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen compound
  and plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new harness
  checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute / 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.121 Backslash-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a backslash
  — `--vr-seconds=1 minute \ 30 seconds` is 90
  seconds, `--vr-minutes=1m\30s` is 1.5
  minutes, `10m\0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The backslash sits between
  components only: after a unit, before the
  next component's digits, spaces/tabs allowed
  around it; before a digit it is literal
  under the Windows quoting rules (M19.71), so
  it reaches the value as typed. A leading,
  trailing, or doubled backslash, a backslash
  glued inside a component (between number
  and unit, `1\ m30s`), a backslash with no
  following component, and backslash mixed
  with comma, plus, semicolon, ampersand,
  pipe, hyphen, slash, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth); only
  the duration flags convert — a backslash
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h\0m`);
  `0m\0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/hyphen/
  slash compound and plain digits unchanged;
  after `--` ignored. Usage text names it.
  8 new harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute \ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.122 Colon-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a colon
  — `--vr-seconds=1 minute : 30 seconds` is 90
  seconds, `--vr-minutes=1m:30s` is 1.5
  minutes, `10m:0s` is either cap (likewise
  the space/colon/slash/single-dash/underscore/
  abbreviation forms, with plus/padding/unit)
  — instead of a not-a-count fallback to the
  probe run. The colon sits between
  components only: after a unit, before the
  next component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  colon, a colon glued inside a component
  (between number and unit, `1: m30s`), a
  colon with no following component, and
  colon mixed with comma, plus, semicolon,
  ampersand, pipe, hyphen, slash, backslash,
  or "and" stay not-a-count. All compound
  rules stand (order, at most once, fraction
  on the last component only, exact to a
  thousandth); only the duration flags convert
  — a colon compound on `--vr-frames` stays
  not-a-count, never guessed as time. A plain
  clock duration (`1:30`, M19.88) has no unit
  before its colon, so it keeps its clock
  meaning unchanged. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h:0m`);
  `0m:0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/hyphen/
  slash/backslash compound and plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=1 minute : 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.123 Underscore-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by an
  underscore — `--vr-seconds=1 minute _ 30
  seconds` is 90 seconds, `--vr-minutes=1m_30s`
  is 1.5 minutes, `10m_0s` is either cap
  (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  underscore sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled underscore,
  an underscore glued inside a component
  (between number and unit, `1_ m30s`), an
  underscore with no following component,
  and underscore mixed with comma, plus,
  semicolon, ampersand, pipe, hyphen, slash,
  backslash, colon, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — an
  underscore compound on `--vr-frames` stays
  not-a-count, never guessed as time.
  Underscore digit grouping in a plain count
  (`54_000`, M19.76) has no unit before its
  underscore, so it keeps its grouping meaning
  unchanged, and a misgrouped plain count
  (`6_0`) stays not-a-count; a plain clock
  duration (`1:30`, M19.88) is likewise
  unchanged. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h_0m`); `0m_0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon compound and plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=1 minute _ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.124 Tilde-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a tilde —
  `--vr-seconds=1 minute ~ 30 seconds` is
  90 seconds, `--vr-minutes=1m~30s` is 1.5
  minutes, `10m~0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  tilde sits between components only: after
  a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled tilde, a
  tilde glued inside a component (between
  number and unit, `1~ m30s`), a tilde with
  no following component, and tilde mixed
  with comma, plus, semicolon, ampersand,
  pipe, hyphen, slash, backslash, colon,
  underscore, or "and" stay not-a-count.
  All compound rules stand (order, at most
  once, fraction on the last component
  only, exact to a thousandth); only the
  duration flags convert — a tilde compound
  on `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h~0m`); `0m~0s`
  keeps its named zero error naming the
  value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/
  hyphen/slash/backslash/colon/underscore
  compound and plain digits unchanged;
  after `--` ignored. Usage text names it.
  8 new harness checks; stub and SDK counts
  in docs/M19-CI.md. Console
  `--vr-seconds=1 minute ~ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.125 Caret-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a caret —
  `--vr-seconds=1 minute ^ 30 seconds` is
  90 seconds, `--vr-minutes=1m^30s` is 1.5
  minutes, `10m^0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  caret sits between components only: after a
  unit, before the next component's digits,
  spaces/tabs allowed around it. A leading,
  trailing, or doubled caret, a caret glued
  inside a component (between number and
  unit, `1^ m30s`), a caret with no
  following component, and caret mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — a caret
  compound on `--vr-frames` stays
  not-a-count, never guessed as time. Past
  the cap is the named over-cap error, never
  an overflow, however large a component
  (`999999h^0m`); `0m^0s` keeps its named
  zero error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde compound
  and plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute ^ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.126 Asterisk-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by an
  asterisk —
  `--vr-seconds=1 minute * 30 seconds` is
  90 seconds, `--vr-minutes=1m*30s` is 1.5
  minutes, `10m*0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  asterisk sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled asterisk, an
  asterisk glued inside a component (between
  number and unit, `1* m30s`), an asterisk
  with no following component, and asterisk
  mixed with comma, plus, semicolon,
  ampersand, pipe, hyphen, slash, backslash,
  colon, underscore, tilde, caret, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — an
  asterisk compound on `--vr-frames` stays
  not-a-count, never guessed as time. Past
  the cap is the named over-cap error, never
  an overflow, however large a component
  (`999999h*0m`); `0m*0s` keeps its named
  zero error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret
  compound and plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute * 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.127 Percent-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a
  percent sign —
  `--vr-seconds=1 minute % 30 seconds` is
  90 seconds, `--vr-minutes=1m%30s` is 1.5
  minutes, `10m%0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  percent sign sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled percent sign, a
  percent sign glued inside a component (between
  number and unit, `1% m30s`), a percent sign
  with no following component, and percent sign
  mixed with comma, plus, semicolon,
  ampersand, pipe, hyphen, slash, backslash,
  colon, underscore, tilde, caret,
  asterisk, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — a
  percent compound on `--vr-frames` stays
  not-a-count, never guessed as time. Past
  the cap is the named over-cap error, never
  an overflow, however large a component
  (`999999h%0m`); `0m%0s` keeps its named
  zero error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk compound and plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute % 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.128 Hash-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a
  hash sign —
  `--vr-seconds=1 minute # 30 seconds` is
  90 seconds, `--vr-minutes=1m#30s` is 1.5
  minutes, `10m#0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  hash sign sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled hash sign, a
  hash sign glued inside a component (between
  number and unit, `1# m30s`), a hash sign
  with no following component, and hash sign
  mixed with comma, plus, semicolon,
  ampersand, pipe, hyphen, slash, backslash,
  colon, underscore, tilde, caret,
  asterisk, percent, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — a
  hash compound on `--vr-frames` stays
  not-a-count, never guessed as time. Past
  the cap is the named over-cap error, never
  an overflow, however large a component
  (`999999h#0m`); `0m#0s` keeps its named
  zero error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent compound and plain digits
  unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute # 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.129 At-sign-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by an
  at sign —
  `--vr-seconds=1 minute @ 30 seconds` is
  90 seconds, `--vr-minutes=1m@30s` is 1.5
  minutes, `10m@0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  at sign sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled at sign, an
  at sign glued inside a component (between
  number and unit, `1@ m30s`), an at sign
  with no following component, and at sign
  mixed with comma, plus, semicolon,
  ampersand, pipe, hyphen, slash, backslash,
  colon, underscore, tilde, caret,
  asterisk, percent, hash, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — an
  at-sign compound on `--vr-frames` stays
  not-a-count, never guessed as time. Past
  the cap is the named over-cap error, never
  an overflow, however large a component
  (`999999h@0m`); `0m@0s` keeps its named
  zero error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash compound and plain digits
  unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute @ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.130 Exclamation-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by an
  exclamation mark —
  `--vr-seconds=1 minute ! 30 seconds` is
  90 seconds, `--vr-minutes=1m!30s` is 1.5
  minutes, `10m!0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  exclamation mark sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  exclamation mark, one glued inside a
  component (between number and unit,
  `1! m30s`), one with no following
  component, and exclamation mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — an
  exclamation compound on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow, however large a
  component (`999999h!0m`); `0m!0s` keeps its
  named zero error naming the value as
  typed. Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign compound and
  plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1 minute ! 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.131 Question-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a
  question mark —
  `--vr-seconds=1 minute ? 30 seconds` is
  90 seconds, `--vr-minutes=1m?30s` is 1.5
  minutes, `10m?0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  question mark sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  question mark, one glued inside a
  component (between number and unit,
  `1? m30s`), one with no following
  component, and question mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, exclamation
  mark, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — a
  question compound on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow, however large a
  component (`999999h?0m`); `0m?0s` keeps its
  named zero error naming the value as
  typed. Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/
  exclamation compound and
  plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1 minute ? 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.132 Dollar-sign-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a
  dollar sign —
  `--vr-seconds=1 minute $ 30 seconds` is
  90 seconds, `--vr-minutes=1m$30s` is 1.5
  minutes, `10m$0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  dollar sign sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  dollar sign, one glued inside a
  component (between number and unit,
  `1$ m30s`), one with no following
  component, and dollar-sign mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, exclamation
  mark, question mark, or "and" stay
  not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth);
  only the duration flags convert — a
  dollar-sign compound on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow, however large a
  component (`999999h$0m`); `0m$0s` keeps its
  named zero error naming the value as
  typed. Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/
  exclamation/question compound
  and plain digits unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=1 minute $ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.133 Equals-sign-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by an
  equals sign —
  `--vr-seconds=1 minute = 30 seconds` is
  90 seconds, `--vr-minutes=1m=30s` is 1.5
  minutes, `10m=0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run.
  Only an equals sign inside the value
  counts: the flag's own "=" is split off
  at the first "=" before this parse. The
  equals sign sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  equals sign, one glued inside a
  component (between number and unit,
  `1= m30s`), one with no following
  component, and equals-sign mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, exclamation
  mark, question mark, dollar sign, or
  "and" stay not-a-count. All compound
  rules stand (order, at most once,
  fraction on the last component only,
  exact to a thousandth); only the duration
  flags convert — an equals-sign compound
  on `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h=0m`);
  `0m=0s` keeps its named zero error naming
  the value as typed. Joined/spaced/
  conjoined/comma/plus/semicolon/ampersand/
  pipe/hyphen/slash/backslash/colon/
  underscore/tilde/caret/asterisk/percent/
  hash/at-sign/exclamation/question/
  dollar-sign compound and plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and
  SDK counts in docs/M19-CI.md. Console
  `--vr-seconds=1 minute = 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.134 Less-than-sign-separated
  compound durations (Dec 23, 2026):
  compound components may be separated by
  a less-than sign —
  `--vr-seconds=1 minute < 30 seconds` is
  90 seconds, `--vr-minutes=1m<30s` is 1.5
  minutes, `10m<0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run.
  The less-than sign sits between
  components only: after a unit, before
  the next component's digits, spaces/tabs
  allowed around it. A leading, trailing,
  or doubled less-than sign, one glued
  inside a component (between number and
  unit, `1< m30s`), one with no following
  component, and less-than-sign mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, exclamation
  mark, question mark, dollar sign, equals
  sign, or "and" stay not-a-count. All
  compound rules stand (order, at most
  once, fraction on the last component
  only, exact to a thousandth); only the
  duration flags convert — a
  less-than-sign compound on `--vr-frames`
  stays not-a-count, never guessed as
  time. Past the cap is the named over-cap
  error, never an overflow, however large
  a component (`999999h<0m`); `0m<0s`
  keeps its named zero error naming the
  value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/
  hyphen/slash/backslash/colon/underscore/
  tilde/caret/asterisk/percent/hash/
  at-sign/exclamation/question/dollar-sign/
  equals-sign compound and plain digits
  unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console
  `--vr-seconds=1 minute < 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.135 Greater-than-sign-separated
  compound durations (Dec 23, 2026):
  compound components may be separated by
  a greater-than sign —
  `--vr-seconds=1 minute > 30 seconds` is
  90 seconds, `--vr-minutes=1m>30s` is 1.5
  minutes, `10m>0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run.
  The greater-than sign sits between
  components only: after a unit, before
  the next component's digits, spaces/tabs
  allowed around it. A leading, trailing,
  or doubled greater-than sign, one glued
  inside a component (between number and
  unit, `1> m30s`), one with no following
  component, and greater-than-sign mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, exclamation
  mark, question mark, dollar sign, equals
  sign, less-than sign, or "and" stay
  not-a-count. All compound rules stand (order, at most
  once, fraction on the last component
  only, exact to a thousandth); only the
  duration flags convert — a
  greater-than-sign compound on `--vr-frames`
  stays not-a-count, never guessed as
  time. Past the cap is the named over-cap
  error, never an overflow, however large
  a component (`999999h>0m`); `0m>0s`
  keeps its named zero error naming the
  value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/
  hyphen/slash/backslash/colon/underscore/
  tilde/caret/asterisk/percent/hash/
  at-sign/exclamation/question/dollar-sign/
  equals-sign/less-than-sign compound and
  plain digits unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console
  `--vr-seconds=1 minute > 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.136 Backtick-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a
  backtick —
  `` `--vr-seconds=1 minute ` 30 seconds` ``
  is 90 seconds,
  `` `--vr-minutes=1m`30s` `` is 1.5
  minutes, `` `10m`0s` `` is either cap
  (likewise the space/colon/slash/
  single-dash/underscore/abbreviation
  forms, with plus/padding/unit) —
  instead of a not-a-count fallback to
  the probe run. The backtick sits
  between components only: after a unit,
  before the next component's digits,
  spaces/tabs allowed around it. A
  leading, trailing, or doubled
  backtick, one glued inside a component
  (between number and unit,
  `` `1` m30s` ``), one with no following
  component, and backtick mixed with
  comma, plus, semicolon, ampersand,
  pipe, hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk,
  percent, hash, at sign, exclamation
  mark, question mark, dollar sign,
  equals sign, less-than sign,
  greater-than sign, or "and" stay
  not-a-count. All compound rules stand (order, at most
  once, fraction on the last component
  only, exact to a thousandth); only the
  duration flags convert — a backtick
  compound on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow, however
  large a component (`` `999999h`0m` ``);
  `` `0m`0s` `` keeps its named zero
  error naming the value as typed.
  Joined/spaced/conjoined/comma/plus/
  semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/
  caret/asterisk/percent/hash/at-sign/
  exclamation/question/dollar-sign/
  equals-sign/less-than-sign/
  greater-than-sign compound and plain
  digits unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console
  `` `--vr-seconds=1 minute ` 30 seconds` ``
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.137 Single-quote-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a double
  quote — `--vr-seconds=1 minute ' 30 seconds`
  is 90 seconds, `--vr-minutes=1m'30s` is 1.5
  minutes, `10m'0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  single quote sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled single quote,
  one glued inside a component (between
  number and unit, `1' m30s`), one with no
  following component, and single quote mixed
  with comma, plus, semicolon, ampersand,
  pipe, hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk, percent,
  hash, at sign, exclamation mark, question
  mark, dollar sign, equals sign, less-than
  sign, greater-than sign, backtick, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth); only
  the duration flags convert — a single-quote
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h'0m`);
  `0m'0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/hyphen/
  slash/backslash/colon/underscore/tilde/
  caret/asterisk/percent/hash/at-sign/
  exclamation/question/dollar-sign/equals-sign/
  less-than-sign/greater-than-sign/backtick
  compound and plain digits unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute ' 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.138 Double-quote-separated compound
  durations (Dec 23, 2026): compound
  components may be separated by a single
  quote — `--vr-seconds=1 minute " 30 seconds`
  is 90 seconds, `--vr-minutes=1m"30s` is 1.5
  minutes, `10m"0s` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  double quote sits between components only:
  after a unit, before the next component's
  digits, spaces/tabs allowed around it. A
  leading, trailing, or doubled double quote,
  one glued inside a component (between
  number and unit, `1" m30s`), one with no
  following component, and double quote mixed
  with comma, plus, semicolon, ampersand,
  pipe, hyphen, slash, backslash, colon,
  underscore, tilde, caret, asterisk, percent,
  hash, at sign, exclamation mark, question
  mark, dollar sign, equals sign, less-than
  sign, greater-than sign, backtick, single
  quote, or "and"
  stay not-a-count. All compound rules stand
  (order, at most once, fraction on the last
  component only, exact to a thousandth); only
  the duration flags convert — a double-quote
  compound on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is the
  named over-cap error, never an overflow,
  however large a component (`999999h"0m`);
  `0m"0s` keeps its named zero error naming
  the value as typed. Joined/spaced/conjoined/
  comma/plus/semicolon/ampersand/pipe/hyphen/
  slash/backslash/colon/underscore/tilde/
  caret/asterisk/percent/hash/at-sign/
  exclamation/question/dollar-sign/equals-sign/
  less-than-sign/greater-than-sign/backtick/
  single-quote compound and plain digits
  unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute " 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.139 Open-parenthesis-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by an open
  parenthesis — `--vr-seconds=1 minute ( 30
  seconds` is 90 seconds,
  `--vr-minutes=1m(30s` is 1.5 minutes,
  `10m(0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  open parenthesis sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  open parenthesis, one glued inside a
  component (between number and unit,
  `1( m30s`), one with no following
  component, and open parenthesis mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, or "and" stay not-a-count. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — an open-paren compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h(0m`); `0m(0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote compound and plain digits
  unchanged; after `--` ignored. Usage text
  names it. 8 new harness checks; stub and SDK
  counts in docs/M19-CI.md. Console
  `--vr-seconds=1 minute ( 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.140 Close-parenthesis-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by a close
  parenthesis — `--vr-seconds=1 minute ) 30
  seconds` is 90 seconds,
  `--vr-minutes=1m)30s` is 1.5 minutes,
  `10m)0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  close parenthesis sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  close parenthesis, one glued inside a
  component (between number and unit,
  `1) m30s`), one with no following
  component, and close parenthesis mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, open parenthesis, or
  "and" stay not-a-count. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — a close-paren compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h)0m`); `0m)0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote/open-paren compound
  and plain digits unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute ) 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.141 Open-bracket-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by an open
  bracket — `--vr-seconds=1 minute [ 30
  seconds` is 90 seconds,
  `--vr-minutes=1m[30s` is 1.5 minutes,
  `10m[0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  open bracket sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  open bracket, one glued inside a
  component (between number and unit,
  `1[ m30s`), one with no following
  component, and open bracket mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, open parenthesis, close
  parenthesis, or "and" stay not-a-count. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — an open-bracket compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h[0m`); `0m[0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote/open-paren/close-
  paren compound and plain digits
  unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute [ 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- ]x] M19.142 Close-bracket-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by a close
  bracket — `--vr-seconds=1 minute ] 30
  seconds` is 90 seconds,
  `--vr-minutes=1m]30s` is 1.5 minutes,
  `10m]0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  close bracket sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  close bracket, one glued inside a
  component (between number and unit,
  `1] m30s`), one with no following
  component, and close bracket mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, open parenthesis, close
  parenthesis, open bracket, or "and" stay not-a-count. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — a close-bracket compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h]0m`); `0m]0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote/open-paren/close-
  paren/open-bracket compound and plain digits
  unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute ] 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.143 Open-brace-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by an open
  brace — `--vr-seconds=1 minute { 30
  seconds` is 90 seconds,
  `--vr-minutes=1m{30s` is 1.5 minutes,
  `10m{0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  open brace sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  open brace, one glued inside a
  component (between number and unit,
  `1{ m30s`), one with no following
  component, and open brace mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, open parenthesis, close
  parenthesis, open bracket, close
  bracket, or "and" stay not-a-count. All
  compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — an open-brace compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h{0m`); `0m{0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote/open-paren/close-
  paren/open-bracket/close-bracket
  compound and plain digits
  unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute { 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.144 Close-brace-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by a close
  brace — `--vr-seconds=1 minute } 30
  seconds` is 90 seconds,
  `--vr-minutes=1m}30s` is 1.5 minutes,
  `10m}0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit) — instead of a
  not-a-count fallback to the probe run. The
  close brace sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it. A leading, trailing, or doubled
  close brace, one glued inside a
  component (between number and unit,
  `1} m30s`), one with no following
  component, and close brace mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, open parenthesis, close
  parenthesis, open bracket, close
  bracket, open brace, or "and" stay
  not-a-count. All compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — a close-brace compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h}0m`); `0m}0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote/open-paren/close-
  paren/open-bracket/close-bracket/
  open-brace compound and plain digits
  unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute } 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.145 Period-separated
  compound durations (Dec 23, 2026): compound
  components may be separated by a period
  — `--vr-seconds=1 minute . 30
  seconds` is 90 seconds,
  `--vr-minutes=1m.30s` is 1.5 minutes,
  `10m.0s` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  plus/padding/unit), completing the ASCII
  punctuation separators — instead of a
  not-a-count fallback to the probe run. The
  period sits between components
  only: after a unit, before the next
  component's digits, spaces/tabs allowed
  around it, never a decimal point (which
  stays inside a component's number). A
  leading, trailing, or doubled
  period, one glued inside a
  component (between number and unit,
  `1. m30s`), one with no following
  component, and period mixed with
  comma, plus, semicolon, ampersand, pipe,
  hyphen, slash, backslash, colon, underscore,
  tilde, caret, asterisk, percent, hash, at
  sign, exclamation mark, question mark, dollar
  sign, equals sign, less-than sign,
  greater-than sign, backtick, single quote,
  double quote, open parenthesis, close
  parenthesis, open bracket, close
  bracket, open brace, close brace, or "and" stay
  not-a-count. All compound rules stand (order, at most once,
  fraction on the last component only, exact
  to a thousandth); only the duration flags
  convert — a period compound on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow, however
  large a component (`999999h.0m`); `0m.0s`
  keeps its named zero error naming the value
  as typed. Joined/spaced/conjoined/comma/
  plus/semicolon/ampersand/pipe/hyphen/slash/
  backslash/colon/underscore/tilde/caret/
  asterisk/percent/hash/at-sign/exclamation/
  question/dollar-sign/equals-sign/less-than-
  sign/greater-than-sign/backtick/single-
  quote/double-quote/open-paren/close-
  paren/open-bracket/close-bracket/
  open-brace/close-brace compound and plain digits
  unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=1 minute . 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.146 Article-as-one durations
  (Dec 23, 2026): a duration component may
  use the article "a" or "an"
  (case-insensitive, either article before
  any unit) as the number one —
  `--vr-minutes=a minute` is 1 minute,
  `--vr-seconds=a minute` is 60 seconds,
  `a minute and 30 seconds` and
  `a minute 30 seconds` are 90,
  `1 minute and a second` is 61 (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  padding/unit) — instead of a not-a-count
  fallback to the probe run; `half a
  minute` was and stays not-a-count. The
  article stands where a component's digits
  would, spaces/tabs between it and its
  unit. An article with no unit (`a`,
  `an`), one glued to its unit
  (`aminute`), a doubled article
  (`a a minute`), one after a number
  (`1 a minute`), a fraction with it
  (`a.5 minute`), one before digits
  (`a 30 seconds`), and a leading plus
  before it (`+a minute`) stay
  not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — an article form on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the
  named over-cap error, never an overflow
  (`an hour` on either duration flag).
  Plain digits and the joined/spaced/
  conjoined/punctuated compounds
  unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console
  `--vr-seconds=a minute and 30 seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.147 Spelled-out number durations
  (Dec 23, 2026): a duration component may
  spell its number as a word, "one" through
  "twelve" (case-insensitive), beside the
  M19.146 article form —
  `--vr-seconds=one minute and ten seconds`
  is 70 seconds, `--vr-minutes=two minutes`
  is 2 minutes, `ten minutes` is either cap
  (likewise the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  padding/unit) — instead of a not-a-count
  fallback to the probe run; `half a minute`
  was and stays not-a-count. The word stands
  where a component's digits would,
  spaces/tabs between it and its unit. A word
  with no unit (`one`), one glued to its unit
  (`oneminute`), a doubled word (`one one
  minute`), one after a number (`1 one
  minute`), a fraction with it (`one.5
  minute`), one before digits (`one 30
  seconds`), a leading plus before it
  (`+one minute`), and words past twelve or
  for zero (`thirteen minutes`, `twenty
  seconds`, `zero minutes`) stay not-a-count.
  All compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a word form on
  `--vr-frames` stays not-a-count, never
  guessed as time. Past the cap is the named
  over-cap error, never an overflow (`eleven
  minutes`, `one hour`). Plain digits and the
  article/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console
  `--vr-seconds=one minute and ten seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.148 Teen word number durations
  (Dec 23, 2026): a duration component may
  spell its number as a teen word,
  "thirteen" through "nineteen"
  (case-insensitive), extending M19.147 —
  `--vr-seconds=one minute and thirteen
  seconds` is 73 seconds,
  `nineteen seconds` is 19 seconds,
  `ten minutes` is either cap (likewise the
  space/colon/slash/single-dash/underscore/
  abbreviation forms, with padding/unit) —
  instead of a not-a-count fallback to the
  probe run; `half a minute` stays
  not-a-count. The word stands where a
  component's digits would, spaces/tabs
  between it and its unit. A word with no
  unit (`thirteen`), one glued to its unit
  (`thirteenminutes`), a doubled word
  (`thirteen thirteen seconds`), one after
  a number (`1 thirteen seconds`), a
  fraction with it (`thirteen.5 seconds`),
  one before digits (`thirteen 30 seconds`),
  a leading plus before it (`+thirteen
  seconds`), and words past nineteen or for
  zero (`twenty seconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a teen form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`thirteen minutes`).
  Plain digits and the article/one-to-twelve/
  joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console
  `--vr-seconds=one minute and thirteen seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.149 Tens word number durations
  (Dec 23, 2026): a duration component may
  spell its number as a tens word,
  "twenty" through "ninety" in tens
  (case-insensitive), extending M19.148 —
  `--vr-seconds=one minute and thirty
  seconds` is 90 seconds, `ninety seconds`
  is 90 seconds, `ten minutes` is either
  cap (likewise the space/colon/slash/
  single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`thirty`),
  one glued to its unit (`thirtyminutes`),
  a doubled word (`thirty thirty
  seconds`), one after a number
  (`1 thirty seconds`), a fraction with it
  (`thirty.5 seconds`), one before digits
  (`thirty 30 seconds`), a leading plus
  before it (`+thirty seconds`), a tens
  word joined to a ones word
  (`twenty-one seconds`, `twenty one
  seconds`), and words past ninety or for
  zero (`hundred seconds`, `zero minutes`)
  stay not-a-count. All compound rules
  stand (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a tens form on `--vr-frames`
  stays not-a-count, never guessed as
  time. Past the cap is the named over-cap
  error, never an overflow (`twenty
  minutes`). Plain digits and the article/
  one-to-nineteen/joined/spaced/conjoined/
  punctuated compounds unchanged; after
  `--` ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one minute and thirty seconds`
  exercised locally. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.150 Tens-ones word number
  durations (Dec 23, 2026): a duration
  component may spell its number as a
  tens word joined to a ones word,
  "twenty-one" through "ninety-nine"
  (one hyphen or spaces/tabs between
  them, case-insensitive), extending
  M19.149 — `--vr-seconds=one minute and
  thirty-one seconds` is 91 seconds,
  `ninety-nine seconds` is 99 seconds,
  `ten minutes` is either cap (likewise
  the space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit
  (`twenty-one`), one glued to its unit
  or itself (`twentyone seconds`), a
  doubled word, one after a number, a
  fraction with it (`twenty-one.5
  seconds`), one before digits, a
  leading plus before it, a tens word
  joined to zero/ten/a teen word
  (`twenty-zero seconds`, `twenty-ten
  seconds`, `twenty-thirteen seconds`),
  a doubled or spaced hyphen
  (`twenty--one seconds`, `twenty- one
  seconds`, `twenty -one seconds`), a
  second ones word (`twenty-one-two
  seconds`), and words past ninety-nine
  or for zero (`hundred seconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a tens-ones
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow
  (`twenty-one minutes`). Plain digits
  and the article/one-to-nineteen/tens/
  joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one minute and thirty-one
  seconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.151 Hundred word number
  durations (Dec 23, 2026): a duration
  component may spell its number with a
  hundred word, "one hundred" through
  "nine hundred ninety-nine" (a ones word
  or the article joined to "hundred" by
  one hyphen or spaces/tabs, then an
  optional remainder "one" through
  "ninety-nine" after spaces/tabs, with
  or without "and"; case-insensitive),
  extending M19.150 —
  `--vr-seconds=one hundred and five
  seconds` is 105 seconds, `a hundred
  seconds` is 100 seconds, `six hundred
  seconds` is either cap (likewise the
  space/colon/slash/single-dash/
  underscore/abbreviation forms, with
  padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  hundred`), one glued to its unit or
  itself (`onehundred seconds`), a
  doubled word, one after a number, a
  fraction with it (`one hundred.5
  seconds`), one before digits, a leading
  plus before it, a bare or
  mis-multiplied hundred (`hundred
  seconds`, `zero hundred seconds`, `ten
  hundred seconds`), a hundred with a
  zero or missing remainder (`one hundred
  zero seconds`, `one hundred and
  seconds`), a doubled or spaced hyphen
  (`one--hundred seconds`, `one- hundred
  seconds`), a hyphen before the
  remainder (`one hundred-five seconds`),
  and words past nine hundred ninety-nine
  or for zero (`one thousand seconds`,
  `zero minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a hundred form
  on `--vr-frames` stays not-a-count,
  never guessed as time. Past the cap is
  the named over-cap error, never an
  overflow (`six hundred one seconds`).
  Plain digits and the
  article/one-to-ninety-nine/joined/
  spaced/conjoined/punctuated compounds
  unchanged; after `--` ignored. Usage
  text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=one hundred and
  five seconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.152 Thousand word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a thousand word,
  "one thousand" through "nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "thousand" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine"
  after spaces/tabs, with or without "and";
  case-insensitive), extending M19.151 —
  `--vr-seconds=ninety thousand
  milliseconds` is 90 seconds, `a thousand
  milliseconds` is 1 second, `six hundred
  thousand milliseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  thousand`), one glued to its unit or
  itself (`onethousand milliseconds`), a
  doubled word, one after a number, a
  fraction with it (`one thousand.5
  milliseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied thousand (`thousand
  milliseconds`, `zero thousand
  milliseconds`, `ten hundred thousand
  milliseconds`), a thousand with a zero,
  bare-hundred, article, or missing
  remainder (`one thousand zero
  milliseconds`, `one thousand hundred
  milliseconds`, `one thousand a hundred
  milliseconds`, `one thousand and
  milliseconds`), a doubled or spaced hyphen
  (`one--thousand milliseconds`, `one-
  thousand milliseconds`), a hyphen before
  the remainder (`one thousand-five hundred
  milliseconds`), and words past nine
  hundred ninety-nine thousand nine hundred
  ninety-nine or for zero (`one million
  milliseconds`, `zero minutes`) stay
  not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a thousand form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  thousand milliseconds`, `one thousand
  seconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety thousand
  milliseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.153 Million word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a million word,
  "one million" through "nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "million" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.152 —
  `--vr-seconds=ninety million
  microseconds` is 90 seconds, `a million
  microseconds` is 1 second, `six hundred
  million microseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  million`), one glued to its unit or
  itself (`onemillion microseconds`), a
  doubled word, one after a number, a
  fraction with it (`one million.5
  microseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied million (`million
  microseconds`, `ten hundred million
  microseconds`), a million with a zero,
  bare-hundred, article, or missing
  remainder (`one million zero
  microseconds`, `one million hundred
  microseconds`, `one million a thousand
  microseconds`, `one million and
  microseconds`), a doubled or spaced hyphen
  (`one--million microseconds`, `one-
  million microseconds`), a hyphen before
  the remainder (`one million-five hundred
  thousand microseconds`), and words past
  nine hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  billion microseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a million form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  million microseconds`, `one million
  milliseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-thousand/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety million
  microseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.154 Billion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a billion word,
  "one billion" through "nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "billion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.153 —
  `--vr-seconds=ninety billion
  nanoseconds` is 90 seconds, `a billion
  nanoseconds` is 1 second, `six hundred
  billion nanoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  billion`), one glued to its unit or
  itself (`onebillion nanoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one billion.5
  nanoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied billion (`billion
  nanoseconds`, `ten hundred billion
  nanoseconds`), a billion with a zero,
  bare-hundred, article, or missing
  remainder (`one billion zero
  nanoseconds`, `one billion hundred
  nanoseconds`, `one billion a million
  nanoseconds`, `one billion and
  nanoseconds`), a doubled or spaced hyphen
  (`one--billion nanoseconds`, `one-
  billion nanoseconds`), a hyphen before
  the remainder (`one billion-five hundred
  million nanoseconds`), and words past
  nine hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  trillion nanoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a billion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  billion nanoseconds`, `one billion
  microseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-billion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety billion
  nanoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.


- [x] M19.155 Trillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a trillion word,
  "one trillion" through "nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "trillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.154 —
  `--vr-seconds=ninety trillion
  picoseconds` is 90 seconds, `a trillion
  picoseconds` is 1 second, `six hundred
  trillion picoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  trillion`), one glued to its unit or
  itself (`onetrillion picoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one trillion.5
  picoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied trillion (`trillion
  picoseconds`, `ten hundred trillion
  picoseconds`), a trillion with a zero,
  bare-hundred, article, or missing
  remainder (`one trillion zero
  picoseconds`, `one trillion hundred
  picoseconds`, `one trillion a billion
  picoseconds`, `one trillion and
  picoseconds`), a doubled or spaced hyphen
  (`one--trillion picoseconds`, `one-
  trillion picoseconds`), a hyphen before
  the remainder (`one trillion-five hundred
  billion picoseconds`), and words past
  nine hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quadrillion picoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a trillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  trillion picoseconds`, `one trillion
  nanoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-trillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety trillion
  picoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.156 Quadrillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a quadrillion word,
  "one quadrillion" through "nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quadrillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.155 —
  `--vr-seconds=ninety quadrillion
  femtoseconds` is 90 seconds, `a quadrillion
  femtoseconds` is 1 second, `six hundred
  quadrillion femtoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quadrillion`), one glued to its unit or
  itself (`onequadrillion femtoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one quadrillion.5
  femtoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quadrillion (`quadrillion
  femtoseconds`, `ten hundred quadrillion
  femtoseconds`), a quadrillion with a zero,
  bare-hundred, article, or missing
  remainder (`one quadrillion zero
  femtoseconds`, `one quadrillion hundred
  femtoseconds`, `one quadrillion a trillion
  femtoseconds`, `one quadrillion and
  femtoseconds`), a doubled or spaced hyphen
  (`one--quadrillion femtoseconds`, `one-
  quadrillion femtoseconds`), a hyphen before
  the remainder (`one quadrillion-five hundred
  trillion femtoseconds`), and words past
  nine hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quintillion femtoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a quadrillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  quadrillion femtoseconds`, `one quadrillion
  picoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-quadrillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  Usage text names it. 8 new harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety quadrillion
  femtoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.157 Quintillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a quintillion word,
  "one quintillion" through "nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.156 —
  `--vr-seconds=ninety quintillion
  attoseconds` is 90 seconds, `a quintillion
  attoseconds` is 1 second, `six hundred
  quintillion attoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quintillion`), one glued to its unit or
  itself (`onequintillion attoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one quintillion.5
  attoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quintillion (`quintillion
  attoseconds`, `ten hundred quintillion
  attoseconds`), a quintillion with a zero,
  bare-hundred, article, or missing
  remainder (`one quintillion zero
  attoseconds`, `one quintillion hundred
  attoseconds`, `one quintillion a quadrillion
  attoseconds`, `one quintillion and
  attoseconds`), a doubled or spaced hyphen
  (`one--quintillion attoseconds`, `one-
  quintillion attoseconds`), a hyphen before
  the remainder (`one quintillion-five hundred
  quadrillion attoseconds`), and words past
  nine hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sextillion attoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a quintillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  quintillion attoseconds`, `one quintillion
  femtoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-quintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  A quintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quintillion one attoseconds`, `one
  quintillion one femtoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety quintillion
  attoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.158 Sextillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a sextillion word,
  "one sextillion" through "nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sextillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.157 —
  `--vr-seconds=ninety sextillion
  zeptoseconds` is 90 seconds, `a sextillion
  zeptoseconds` is 1 second, `six hundred
  sextillion zeptoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sextillion`), one glued to its unit or
  itself (`onesextillion zeptoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one sextillion.5
  zeptoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sextillion (`sextillion
  zeptoseconds`, `ten hundred sextillion
  zeptoseconds`), a sextillion with a zero,
  bare-hundred, article, or missing
  remainder (`one sextillion zero
  zeptoseconds`, `one sextillion hundred
  zeptoseconds`, `one sextillion a quintillion
  zeptoseconds`, `one sextillion and
  zeptoseconds`), a doubled or spaced hyphen
  (`one--sextillion zeptoseconds`, `one-
  sextillion zeptoseconds`), a hyphen before
  the remainder (`one sextillion-five hundred
  quintillion zeptoseconds`), and words past
  nine hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septillion zeptoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a sextillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  sextillion zeptoseconds`, `one sextillion
  attoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-sextillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  A sextillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sextillion one zeptoseconds`, `one
  sextillion one attoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety sextillion
  zeptoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.159 Septillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a septillion word,
  "one septillion" through "nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.158 —
  `--vr-seconds=ninety septillion
  yoctoseconds` is 90 seconds, `a septillion
  yoctoseconds` is 1 second, `six hundred
  septillion yoctoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septillion`), one glued to its unit or
  itself (`oneseptillion yoctoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one septillion.5
  yoctoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septillion (`septillion
  yoctoseconds`, `ten hundred septillion
  yoctoseconds`), a septillion with a zero,
  bare-hundred, article, or missing
  remainder (`one septillion zero
  yoctoseconds`, `one septillion hundred
  yoctoseconds`, `one septillion a sextillion
  yoctoseconds`, `one septillion and
  yoctoseconds`), a doubled or spaced hyphen
  (`one--septillion yoctoseconds`, `one-
  septillion yoctoseconds`), a hyphen before
  the remainder (`one septillion-five hundred
  sextillion yoctoseconds`), and words past
  nine hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octillion yoctoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a septillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  septillion yoctoseconds`, `one septillion
  zeptoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-septillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  A septillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septillion one yoctoseconds`, `one
  septillion one zeptoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety septillion
  yoctoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.160 Octillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with an octillion word,
  "one octillion" through "nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.159 —
  `--vr-seconds=ninety octillion
  rontoseconds` is 90 seconds, `a octillion
  rontoseconds` is 1 second, `six hundred
  octillion rontoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octillion`), one glued to its unit or
  itself (`oneoctillion rontoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one octillion.5
  rontoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octillion (`octillion
  rontoseconds`, `ten hundred octillion
  rontoseconds`), an octillion with a zero,
  bare-hundred, article, or missing
  remainder (`one octillion zero
  rontoseconds`, `one octillion hundred
  rontoseconds`, `one octillion a septillion
  rontoseconds`, `one octillion and
  rontoseconds`), a doubled or spaced hyphen
  (`one--octillion rontoseconds`, `one-
  octillion rontoseconds`), a hyphen before
  the remainder (`one octillion-five hundred
  septillion rontoseconds`), and words past
  nine hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  nonillion rontoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — an octillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  octillion rontoseconds`, `one octillion
  yoctoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-octillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  An octillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octillion one rontoseconds`, `one
  octillion one yoctoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety octillion
  rontoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.161 Nonillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a nonillion word,
  "one nonillion" through "nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "nonillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.160 —
  `--vr-seconds=ninety nonillion
  quectoseconds` is 90 seconds, `a nonillion
  quectoseconds` is 1 second, `six hundred
  nonillion quectoseconds` is either cap
  (likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit) — instead of a
  not-a-count fallback to the probe run;
  `half a minute` stays not-a-count. The
  word stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  nonillion`), one glued to its unit or
  itself (`onenonillion quectoseconds`), a
  doubled word, one after a number, a
  fraction with it (`one nonillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied nonillion (`nonillion
  quectoseconds`, `ten hundred nonillion
  quectoseconds`), a nonillion with a zero,
  bare-hundred, article, or missing
  remainder (`one nonillion zero
  quectoseconds`, `one nonillion hundred
  quectoseconds`, `one nonillion an octillion
  quectoseconds`, `one nonillion and
  quectoseconds`), a doubled or spaced hyphen
  (`one--nonillion quectoseconds`, `one-
  nonillion quectoseconds`), a hyphen before
  the remainder (`one nonillion-five hundred
  octillion quectoseconds`), and words past
  nine hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  decillion quectoseconds`, `zero minutes`)
  stay not-a-count. All compound rules stand
  (order, at most once, exact to a
  thousandth); only the duration flags
  convert — a nonillion form on `--vr-frames`
  stays not-a-count, never guessed as time.
  Past the cap is the named over-cap error,
  never an overflow (`six hundred one
  nonillion quectoseconds`, `one nonillion
  rontoseconds`). Plain digits and the
  article/one-to-nine-hundred-ninety-nine-nonillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--` ignored.
  A nonillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  nonillion one quectoseconds`, `one
  nonillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks;
  stub and SDK counts in docs/M19-CI.md.
  Console `--vr-seconds=ninety nonillion
  quectoseconds` exercised locally.
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.162 Decillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with a decillion word,
  "one decillion" through "nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "decillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.161.
  Even the smallest exact decillion
  duration, `a decillion quectoseconds`,
  is 1000 seconds — past either cap — so
  every exact decillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one decillion
  quectoseconds`, `ninety decillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  decillion`), one glued to its unit or
  itself (`onedecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one decillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied decillion (`decillion
  quectoseconds`, `ten hundred decillion
  quectoseconds`), a decillion with a
  zero, bare-hundred, article, or missing
  remainder (`one decillion zero
  quectoseconds`, `one decillion hundred
  quectoseconds`, `one decillion a
  nonillion quectoseconds`, `one
  decillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--decillion quectoseconds`,
  `one- decillion quectoseconds`), a
  hyphen before the remainder (`one
  decillion-five hundred nonillion
  quectoseconds`), and words past nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  undecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a decillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  decillion quectoseconds`, `one
  decillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-decillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A decillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  decillion one quectoseconds`, `one
  decillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one decillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.163 Undecillion word number durations
  (Dec 23, 2026): a duration component may
  spell its number with an undecillion word,
  "one undecillion" through "nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "undecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.162.
  Even the smallest exact undecillion
  duration, `an undecillion quectoseconds`,
  is 1000000 seconds — past either cap — so
  every exact undecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one undecillion
  quectoseconds`, `ninety undecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  undecillion`), one glued to its unit or
  itself (`oneundecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one undecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied undecillion (`undecillion
  quectoseconds`, `ten hundred undecillion
  quectoseconds`), an undecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one undecillion zero
  quectoseconds`, `one undecillion hundred
  quectoseconds`, `one undecillion a
  decillion quectoseconds`, `one
  undecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--undecillion quectoseconds`,
  `one- undecillion quectoseconds`), a
  hyphen before the remainder (`one
  undecillion-five hundred decillion
  quectoseconds`), and words past nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duodecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an undecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  undecillion quectoseconds`, `one
  undecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-undecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An undecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  undecillion one quectoseconds`, `one
  undecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one undecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.164 Duodecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duodecillion word,
  "one duodecillion" through "nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duodecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.163.
  Even the smallest exact duodecillion
  duration, `a duodecillion quectoseconds`,
  is 1000000000 seconds — past either cap — so
  every exact duodecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duodecillion
  quectoseconds`, `ninety duodecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duodecillion`), one glued to its unit or
  itself (`oneduodecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duodecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duodecillion (`duodecillion
  quectoseconds`, `ten hundred duodecillion
  quectoseconds`), a duodecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duodecillion zero
  quectoseconds`, `one duodecillion hundred
  quectoseconds`, `one duodecillion a
  undecillion quectoseconds`, `one
  duodecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duodecillion quectoseconds`,
  `one- duodecillion quectoseconds`), a
  hyphen before the remainder (`one
  duodecillion-five hundred undecillion
  quectoseconds`), and words past nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duoundecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duodecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duodecillion quectoseconds`, `one
  duodecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duodecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duodecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duodecillion one quectoseconds`, `one
  duodecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duodecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.165 Tredecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a tredecillion word,
  "one tredecillion" through "nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "tredecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.164.
  Even the smallest exact tredecillion
  duration, `a tredecillion quectoseconds`,
  is 1000000000000 seconds — past either cap — so
  every exact tredecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one tredecillion
  quectoseconds`, `ninety tredecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  tredecillion`), one glued to its unit or
  itself (`onetredecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one tredecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied tredecillion (`tredecillion
  quectoseconds`, `ten hundred tredecillion
  quectoseconds`), a tredecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one tredecillion zero
  quectoseconds`, `one tredecillion hundred
  quectoseconds`, `one tredecillion a
  duodecillion quectoseconds`, `one
  tredecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--tredecillion quectoseconds`,
  `one- tredecillion quectoseconds`), a
  hyphen before the remainder (`one
  tredecillion-five hundred duodecillion
  quectoseconds`), and words past nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuordecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a tredecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  tredecillion quectoseconds`, `one
  tredecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-tredecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A tredecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  tredecillion one quectoseconds`, `one
  tredecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one tredecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.166 Quattuordecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuordecillion word,
  "one quattuordecillion" through "nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuordecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.165.
  Even the smallest exact quattuordecillion
  duration, `a quattuordecillion quectoseconds`,
  is 1000000000000000 seconds — past either cap — so
  every exact quattuordecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuordecillion
  quectoseconds`, `ninety quattuordecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuordecillion`), one glued to its unit or
  itself (`onequattuordecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuordecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuordecillion (`quattuordecillion
  quectoseconds`, `ten hundred quattuordecillion
  quectoseconds`), a quattuordecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuordecillion zero
  quectoseconds`, `one quattuordecillion hundred
  quectoseconds`, `one quattuordecillion a
  tredecillion quectoseconds`, `one
  quattuordecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuordecillion quectoseconds`,
  `one- quattuordecillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuordecillion-five hundred tredecillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quindecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuordecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuordecillion quectoseconds`, `one
  quattuordecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuordecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuordecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuordecillion one quectoseconds`, `one
  quattuordecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuordecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.167 Quindecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quindecillion word,
  "one quindecillion" through "nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quindecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.166.
  Even the smallest exact quindecillion
  duration, `a quindecillion quectoseconds`,
  is 1000000000000000000 seconds — past either cap — so
  every exact quindecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quindecillion
  quectoseconds`, `ninety quindecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quindecillion`), one glued to its unit or
  itself (`onequindecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quindecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quindecillion (`quindecillion
  quectoseconds`, `ten hundred quindecillion
  quectoseconds`), a quindecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quindecillion zero
  quectoseconds`, `one quindecillion hundred
  quectoseconds`, `one quindecillion a
  quattuordecillion quectoseconds`, `one
  quindecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quindecillion quectoseconds`,
  `one- quindecillion quectoseconds`), a
  hyphen before the remainder (`one
  quindecillion-five hundred quattuordecillion
  quectoseconds`), and words past nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexdecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quindecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quindecillion quectoseconds`, `one
  quindecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quindecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quindecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quindecillion one quectoseconds`, `one
  quindecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quindecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.168 Sexdecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexdecillion word,
  "one sexdecillion" through "nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexdecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.167.
  Even the smallest exact sexdecillion
  duration, `a sexdecillion quectoseconds`,
  is 1000000000000000000000 seconds — past either cap — so
  every exact sexdecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexdecillion
  quectoseconds`, `ninety sexdecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexdecillion`), one glued to its unit or
  itself (`onesexdecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexdecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexdecillion (`sexdecillion
  quectoseconds`, `ten hundred sexdecillion
  quectoseconds`), a sexdecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexdecillion zero
  quectoseconds`, `one sexdecillion hundred
  quectoseconds`, `one sexdecillion a
  quindecillion quectoseconds`, `one
  sexdecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexdecillion quectoseconds`,
  `one- sexdecillion quectoseconds`), a
  hyphen before the remainder (`one
  sexdecillion-five hundred quindecillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septendecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexdecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexdecillion quectoseconds`, `one
  sexdecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexdecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexdecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexdecillion one quectoseconds`, `one
  sexdecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexdecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.169 Septendecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septendecillion word,
  "one septendecillion" through "nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septendecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.168.
  Even the smallest exact septendecillion
  duration, `a septendecillion quectoseconds`,
  is 1000000000000000000000000 seconds — past either cap — so
  every exact septendecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septendecillion
  quectoseconds`, `ninety septendecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septendecillion`), one glued to its unit or
  itself (`oneseptendecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septendecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septendecillion (`septendecillion
  quectoseconds`, `ten hundred septendecillion
  quectoseconds`), a septendecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septendecillion zero
  quectoseconds`, `one septendecillion hundred
  quectoseconds`, `one septendecillion a
  sexdecillion quectoseconds`, `one
  septendecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septendecillion quectoseconds`,
  `one- septendecillion quectoseconds`), a
  hyphen before the remainder (`one
  septendecillion-five hundred sexdecillion
  quectoseconds`), and words past nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octodecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septendecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septendecillion quectoseconds`, `one
  septendecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septendecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septendecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septendecillion one quectoseconds`, `one
  septendecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septendecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.170 Octodecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a octodecillion word,
  "one octodecillion" through "nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octodecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.169.
  Even the smallest exact octodecillion
  duration, `a octodecillion quectoseconds`,
  is 1000000000000000000000000000 seconds — past either cap — so
  every exact octodecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octodecillion
  quectoseconds`, `ninety octodecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octodecillion`), one glued to its unit or
  itself (`oneoctodecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octodecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octodecillion (`octodecillion
  quectoseconds`, `ten hundred octodecillion
  quectoseconds`), a octodecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octodecillion zero
  quectoseconds`, `one octodecillion hundred
  quectoseconds`, `one octodecillion a
  septendecillion quectoseconds`, `one
  octodecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octodecillion quectoseconds`,
  `one- octodecillion quectoseconds`), a
  hyphen before the remainder (`one
  octodecillion-five hundred septendecillion
  quectoseconds`), and words past nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemdecillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a octodecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octodecillion quectoseconds`, `one
  octodecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octodecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A octodecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octodecillion one quectoseconds`, `one
  octodecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octodecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.171 Novemdecillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemdecillion word,
  "one novemdecillion" through "nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemdecillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.170.
  Even the smallest exact novemdecillion
  duration, `a novemdecillion quectoseconds`,
  is 1000000000000000000000000000000 seconds — past either cap — so
  every exact novemdecillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemdecillion
  quectoseconds`, `ninety novemdecillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemdecillion`), one glued to its unit or
  itself (`onenovemdecillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemdecillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemdecillion (`novemdecillion
  quectoseconds`, `ten hundred novemdecillion
  quectoseconds`), a novemdecillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemdecillion zero
  quectoseconds`, `one novemdecillion hundred
  quectoseconds`, `one novemdecillion a
  octodecillion quectoseconds`, `one
  novemdecillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemdecillion quectoseconds`,
  `one- novemdecillion quectoseconds`), a
  hyphen before the remainder (`one
  novemdecillion-five hundred octodecillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  vigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemdecillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemdecillion quectoseconds`, `one
  novemdecillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemdecillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemdecillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemdecillion one quectoseconds`, `one
  novemdecillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemdecillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.172 Vigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a vigintillion word,
  "one vigintillion" through "nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "vigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.171.
  Even the smallest exact vigintillion
  duration, `a vigintillion quectoseconds`,
  is 1000000000000000000000000000000000 seconds — past either cap — so
  every exact vigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one vigintillion
  quectoseconds`, `ninety vigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  vigintillion`), one glued to its unit or
  itself (`onevigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one vigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied vigintillion (`vigintillion
  quectoseconds`, `ten hundred vigintillion
  quectoseconds`), a vigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one vigintillion zero
  quectoseconds`, `one vigintillion hundred
  quectoseconds`, `one vigintillion a
  novemdecillion quectoseconds`, `one
  vigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--vigintillion quectoseconds`,
  `one- vigintillion quectoseconds`), a
  hyphen before the remainder (`one
  vigintillion-five hundred novemdecillion
  quectoseconds`), and words past nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  unvigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a vigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  vigintillion quectoseconds`, `one
  vigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-vigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A vigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  vigintillion one quectoseconds`, `one
  vigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one vigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.173 Unvigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a unvigintillion word,
  "one unvigintillion" through "nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "unvigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.172.
  Even the smallest exact unvigintillion
  duration, `a unvigintillion quectoseconds`,
  is 1000000000000000000000000000000000000 seconds — past either cap — so
  every exact unvigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one unvigintillion
  quectoseconds`, `ninety unvigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  unvigintillion`), one glued to its unit or
  itself (`oneunvigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one unvigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied unvigintillion (`unvigintillion
  quectoseconds`, `ten hundred unvigintillion
  quectoseconds`), a unvigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one unvigintillion zero
  quectoseconds`, `one unvigintillion hundred
  quectoseconds`, `one unvigintillion a
  vigintillion quectoseconds`, `one
  unvigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--unvigintillion quectoseconds`,
  `one- unvigintillion quectoseconds`), a
  hyphen before the remainder (`one
  unvigintillion-five hundred vigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duovigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a unvigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  unvigintillion quectoseconds`, `one
  unvigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-unvigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A unvigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  unvigintillion one quectoseconds`, `one
  unvigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one unvigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.174 Duovigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duovigintillion word,
  "one duovigintillion" through "nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duovigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.173.
  Even the smallest exact duovigintillion
  duration, `a duovigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duovigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duovigintillion
  quectoseconds`, `ninety duovigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duovigintillion`), one glued to its unit or
  itself (`oneduovigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duovigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duovigintillion (`duovigintillion
  quectoseconds`, `ten hundred duovigintillion
  quectoseconds`), a duovigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duovigintillion zero
  quectoseconds`, `one duovigintillion hundred
  quectoseconds`, `one duovigintillion a
  unvigintillion quectoseconds`, `one
  duovigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duovigintillion quectoseconds`,
  `one- duovigintillion quectoseconds`), a
  hyphen before the remainder (`one
  duovigintillion-five hundred unvigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  trevigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duovigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duovigintillion quectoseconds`, `one
  duovigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duovigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duovigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duovigintillion one quectoseconds`, `one
  duovigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duovigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.175 Trevigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a trevigintillion word,
  "one trevigintillion" through "nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "trevigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.174.
  Even the smallest exact trevigintillion
  duration, `a trevigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact trevigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one trevigintillion
  quectoseconds`, `ninety trevigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  trevigintillion`), one glued to its unit or
  itself (`onetrevigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one trevigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied trevigintillion (`trevigintillion
  quectoseconds`, `ten hundred trevigintillion
  quectoseconds`), a trevigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one trevigintillion zero
  quectoseconds`, `one trevigintillion hundred
  quectoseconds`, `one trevigintillion a
  duovigintillion quectoseconds`, `one
  trevigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--trevigintillion quectoseconds`,
  `one- trevigintillion quectoseconds`), a
  hyphen before the remainder (`one
  trevigintillion-five hundred duovigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuorvigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a trevigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  trevigintillion quectoseconds`, `one
  trevigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-trevigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A trevigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  trevigintillion one quectoseconds`, `one
  trevigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one trevigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.176 Quattuorvigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuorvigintillion word,
  "one quattuorvigintillion" through "nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuorvigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.175.
  Even the smallest exact quattuorvigintillion
  duration, `a quattuorvigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quattuorvigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuorvigintillion
  quectoseconds`, `ninety quattuorvigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuorvigintillion`), one glued to its unit or
  itself (`onequattuorvigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuorvigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuorvigintillion (`quattuorvigintillion
  quectoseconds`, `ten hundred quattuorvigintillion
  quectoseconds`), a quattuorvigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuorvigintillion zero
  quectoseconds`, `one quattuorvigintillion hundred
  quectoseconds`, `one quattuorvigintillion a
  trevigintillion quectoseconds`, `one
  quattuorvigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuorvigintillion quectoseconds`,
  `one- quattuorvigintillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuorvigintillion-five hundred trevigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinquavigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuorvigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuorvigintillion quectoseconds`, `one
  quattuorvigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuorvigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuorvigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuorvigintillion one quectoseconds`, `one
  quattuorvigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuorvigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.177 Quinquavigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinquavigintillion word,
  "one quinquavigintillion" through "nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinquavigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.176.
  Even the smallest exact quinquavigintillion
  duration, `a quinquavigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinquavigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinquavigintillion
  quectoseconds`, `ninety quinquavigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinquavigintillion`), one glued to its unit or
  itself (`onequinquavigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinquavigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinquavigintillion (`quinquavigintillion
  quectoseconds`, `ten hundred quinquavigintillion
  quectoseconds`), a quinquavigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinquavigintillion zero
  quectoseconds`, `one quinquavigintillion hundred
  quectoseconds`, `one quinquavigintillion a
  quattuorvigintillion quectoseconds`, `one
  quinquavigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinquavigintillion quectoseconds`,
  `one- quinquavigintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinquavigintillion-five hundred quattuorvigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexvigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinquavigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinquavigintillion quectoseconds`, `one
  quinquavigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinquavigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinquavigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinquavigintillion one quectoseconds`, `one
  quinquavigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinquavigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.178 Sexvigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexvigintillion word,
  "one sexvigintillion" through "nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexvigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.177.
  Even the smallest exact sexvigintillion
  duration, `a sexvigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sexvigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexvigintillion
  quectoseconds`, `ninety sexvigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexvigintillion`), one glued to its unit or
  itself (`onesexvigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexvigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexvigintillion (`sexvigintillion
  quectoseconds`, `ten hundred sexvigintillion
  quectoseconds`), a sexvigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexvigintillion zero
  quectoseconds`, `one sexvigintillion hundred
  quectoseconds`, `one sexvigintillion a
  quinquavigintillion quectoseconds`, `one
  sexvigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexvigintillion quectoseconds`,
  `one- sexvigintillion quectoseconds`), a
  hyphen before the remainder (`one
  sexvigintillion-five hundred quinquavigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septenvigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexvigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexvigintillion quectoseconds`, `one
  sexvigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexvigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexvigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexvigintillion one quectoseconds`, `one
  sexvigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexvigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.179 Septenvigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septenvigintillion word,
  "one septenvigintillion" through "nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septenvigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.178.
  Even the smallest exact septenvigintillion
  duration, `a septenvigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septenvigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septenvigintillion
  quectoseconds`, `ninety septenvigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septenvigintillion`), one glued to its unit or
  itself (`oneseptenvigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septenvigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septenvigintillion (`septenvigintillion
  quectoseconds`, `ten hundred septenvigintillion
  quectoseconds`), a septenvigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septenvigintillion zero
  quectoseconds`, `one septenvigintillion hundred
  quectoseconds`, `one septenvigintillion a
  sexvigintillion quectoseconds`, `one
  septenvigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septenvigintillion quectoseconds`,
  `one- septenvigintillion quectoseconds`), a
  hyphen before the remainder (`one
  septenvigintillion-five hundred sexvigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octovigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septenvigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septenvigintillion quectoseconds`, `one
  septenvigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septenvigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septenvigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septenvigintillion one quectoseconds`, `one
  septenvigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septenvigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.180 Octovigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a octovigintillion word,
  "one octovigintillion" through "nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octovigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.179.
  Even the smallest exact octovigintillion
  duration, `a octovigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octovigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octovigintillion
  quectoseconds`, `ninety octovigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octovigintillion`), one glued to its unit or
  itself (`oneoctovigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octovigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octovigintillion (`octovigintillion
  quectoseconds`, `ten hundred octovigintillion
  quectoseconds`), a octovigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octovigintillion zero
  quectoseconds`, `one octovigintillion hundred
  quectoseconds`, `one octovigintillion a
  septenvigintillion quectoseconds`, `one
  octovigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octovigintillion quectoseconds`,
  `one- octovigintillion quectoseconds`), a
  hyphen before the remainder (`one
  octovigintillion-five hundred septenvigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemvigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a octovigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octovigintillion quectoseconds`, `one
  octovigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octovigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A octovigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octovigintillion one quectoseconds`, `one
  octovigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octovigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.181 Novemvigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemvigintillion word,
  "one novemvigintillion" through "nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemvigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.180.
  Even the smallest exact novemvigintillion
  duration, `a novemvigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact novemvigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemvigintillion
  quectoseconds`, `ninety novemvigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemvigintillion`), one glued to its unit or
  itself (`onenovemvigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemvigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemvigintillion (`novemvigintillion
  quectoseconds`, `ten hundred novemvigintillion
  quectoseconds`), a novemvigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemvigintillion zero
  quectoseconds`, `one novemvigintillion hundred
  quectoseconds`, `one novemvigintillion a
  octovigintillion quectoseconds`, `one
  novemvigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemvigintillion quectoseconds`,
  `one- novemvigintillion quectoseconds`), a
  hyphen before the remainder (`one
  novemvigintillion-five hundred octovigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  trigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemvigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemvigintillion quectoseconds`, `one
  novemvigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemvigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemvigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemvigintillion one quectoseconds`, `one
  novemvigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemvigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.182 Trigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a trigintillion word,
  "one trigintillion" through "nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "trigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.181.
  Even the smallest exact trigintillion
  duration, `a trigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact trigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one trigintillion
  quectoseconds`, `ninety trigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  trigintillion`), one glued to its unit or
  itself (`onetrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one trigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied trigintillion (`trigintillion
  quectoseconds`, `ten hundred trigintillion
  quectoseconds`), a trigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one trigintillion zero
  quectoseconds`, `one trigintillion hundred
  quectoseconds`, `one trigintillion a
  novemvigintillion quectoseconds`, `one
  trigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--trigintillion quectoseconds`,
  `one- trigintillion quectoseconds`), a
  hyphen before the remainder (`one
  trigintillion-five hundred novemvigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  untrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a trigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  trigintillion quectoseconds`, `one
  trigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-trigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A trigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  trigintillion one quectoseconds`, `one
  trigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one trigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.183 Untrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an untrigintillion word,
  "one untrigintillion" through "nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "untrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.182.
  Even the smallest exact untrigintillion
  duration, `an untrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact untrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one untrigintillion
  quectoseconds`, `ninety untrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  untrigintillion`), one glued to its unit or
  itself (`oneuntrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one untrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied untrigintillion (`untrigintillion
  quectoseconds`, `ten hundred untrigintillion
  quectoseconds`), an untrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one untrigintillion zero
  quectoseconds`, `one untrigintillion hundred
  quectoseconds`, `one untrigintillion a
  trigintillion quectoseconds`, `one
  untrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--untrigintillion quectoseconds`,
  `one- untrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  untrigintillion-five hundred trigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duotrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an untrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  untrigintillion quectoseconds`, `one
  untrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-untrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An untrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  untrigintillion one quectoseconds`, `one
  untrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one untrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.184 Duotrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duotrigintillion word,
  "one duotrigintillion" through "nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duotrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.183.
  Even the smallest exact duotrigintillion
  duration, `a duotrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duotrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duotrigintillion
  quectoseconds`, `ninety duotrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duotrigintillion`), one glued to its unit or
  itself (`oneduotrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duotrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duotrigintillion (`duotrigintillion
  quectoseconds`, `ten hundred duotrigintillion
  quectoseconds`), a duotrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duotrigintillion zero
  quectoseconds`, `one duotrigintillion hundred
  quectoseconds`, `one duotrigintillion a
  untrigintillion quectoseconds`, `one
  duotrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duotrigintillion quectoseconds`,
  `one- duotrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  duotrigintillion-five hundred untrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  tretrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duotrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duotrigintillion quectoseconds`, `one
  duotrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duotrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duotrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duotrigintillion one quectoseconds`, `one
  duotrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duotrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.185 Tretrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a tretrigintillion word,
  "one tretrigintillion" through "nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "tretrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.184.
  Even the smallest exact tretrigintillion
  duration, `a tretrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact tretrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one tretrigintillion
  quectoseconds`, `ninety tretrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  tretrigintillion`), one glued to its unit or
  itself (`onetretrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one tretrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied tretrigintillion (`tretrigintillion
  quectoseconds`, `ten hundred tretrigintillion
  quectoseconds`), a tretrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one tretrigintillion zero
  quectoseconds`, `one tretrigintillion hundred
  quectoseconds`, `one tretrigintillion a
  duotrigintillion quectoseconds`, `one
  tretrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--tretrigintillion quectoseconds`,
  `one- tretrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  tretrigintillion-five hundred duotrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuortrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a tretrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  tretrigintillion quectoseconds`, `one
  tretrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-tretrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A tretrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  tretrigintillion one quectoseconds`, `one
  tretrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one tretrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.186 Quattuortrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuortrigintillion word,
  "one quattuortrigintillion" through "nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuortrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.185.
  Even the smallest exact quattuortrigintillion
  duration, `a quattuortrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quattuortrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuortrigintillion
  quectoseconds`, `ninety quattuortrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuortrigintillion`), one glued to its unit or
  itself (`onequattuortrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuortrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuortrigintillion (`quattuortrigintillion
  quectoseconds`, `ten hundred quattuortrigintillion
  quectoseconds`), a quattuortrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuortrigintillion zero
  quectoseconds`, `one quattuortrigintillion hundred
  quectoseconds`, `one quattuortrigintillion a
  tretrigintillion quectoseconds`, `one
  quattuortrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuortrigintillion quectoseconds`,
  `one- quattuortrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuortrigintillion-five hundred tretrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinquetrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuortrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuortrigintillion quectoseconds`, `one
  quattuortrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuortrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuortrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuortrigintillion one quectoseconds`, `one
  quattuortrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuortrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.187 Quinquetrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinquetrigintillion word,
  "one quinquetrigintillion" through "nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinquetrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.186.
  Even the smallest exact quinquetrigintillion
  duration, `a quinquetrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinquetrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinquetrigintillion
  quectoseconds`, `ninety quinquetrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinquetrigintillion`), one glued to its unit or
  itself (`onequinquetrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinquetrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinquetrigintillion (`quinquetrigintillion
  quectoseconds`, `ten hundred quinquetrigintillion
  quectoseconds`), a quinquetrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinquetrigintillion zero
  quectoseconds`, `one quinquetrigintillion hundred
  quectoseconds`, `one quinquetrigintillion a
  quattuortrigintillion quectoseconds`, `one
  quinquetrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinquetrigintillion quectoseconds`,
  `one- quinquetrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinquetrigintillion-five hundred quattuortrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sextrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinquetrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinquetrigintillion quectoseconds`, `one
  quinquetrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinquetrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinquetrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinquetrigintillion one quectoseconds`, `one
  quinquetrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinquetrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.188 Sextrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sextrigintillion word,
  "one sextrigintillion" through "nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sextrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.187.
  Even the smallest exact sextrigintillion
  duration, `a sextrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sextrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sextrigintillion
  quectoseconds`, `ninety sextrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sextrigintillion`), one glued to its unit or
  itself (`onesextrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sextrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sextrigintillion (`sextrigintillion
  quectoseconds`, `ten hundred sextrigintillion
  quectoseconds`), a sextrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sextrigintillion zero
  quectoseconds`, `one sextrigintillion hundred
  quectoseconds`, `one sextrigintillion a
  quinquetrigintillion quectoseconds`, `one
  sextrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sextrigintillion quectoseconds`,
  `one- sextrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  sextrigintillion-five hundred quinquetrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septentrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sextrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sextrigintillion quectoseconds`, `one
  sextrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sextrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sextrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sextrigintillion one quectoseconds`, `one
  sextrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sextrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.189 Septentrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septentrigintillion word,
  "one septentrigintillion" through "nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septentrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.188.
  Even the smallest exact septentrigintillion
  duration, `a septentrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septentrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septentrigintillion
  quectoseconds`, `ninety septentrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septentrigintillion`), one glued to its unit or
  itself (`oneseptentrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septentrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septentrigintillion (`septentrigintillion
  quectoseconds`, `ten hundred septentrigintillion
  quectoseconds`), a septentrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septentrigintillion zero
  quectoseconds`, `one septentrigintillion hundred
  quectoseconds`, `one septentrigintillion a
  sextrigintillion quectoseconds`, `one
  septentrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septentrigintillion quectoseconds`,
  `one- septentrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  septentrigintillion-five hundred sextrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octotrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septentrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septentrigintillion quectoseconds`, `one
  septentrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septentrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septentrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septentrigintillion one quectoseconds`, `one
  septentrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septentrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.190 Octotrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a octotrigintillion word,
  "one octotrigintillion" through "nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octotrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.189.
  Even the smallest exact octotrigintillion
  duration, `a octotrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octotrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octotrigintillion
  quectoseconds`, `ninety octotrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octotrigintillion`), one glued to its unit or
  itself (`oneoctotrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octotrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octotrigintillion (`octotrigintillion
  quectoseconds`, `ten hundred octotrigintillion
  quectoseconds`), a octotrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octotrigintillion zero
  quectoseconds`, `one octotrigintillion hundred
  quectoseconds`, `one octotrigintillion a
  septentrigintillion quectoseconds`, `one
  octotrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octotrigintillion quectoseconds`,
  `one- octotrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  octotrigintillion-five hundred septentrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemtrigintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a octotrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octotrigintillion quectoseconds`, `one
  octotrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octotrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A octotrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octotrigintillion one quectoseconds`, `one
  octotrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octotrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.191 Novemtrigintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemtrigintillion word,
  "one novemtrigintillion" through "nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemtrigintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.190.
  Even the smallest exact novemtrigintillion
  duration, `a novemtrigintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact novemtrigintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemtrigintillion
  quectoseconds`, `ninety novemtrigintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemtrigintillion`), one glued to its unit or
  itself (`onenovemtrigintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemtrigintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemtrigintillion (`novemtrigintillion
  quectoseconds`, `ten hundred novemtrigintillion
  quectoseconds`), a novemtrigintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemtrigintillion zero
  quectoseconds`, `one novemtrigintillion hundred
  quectoseconds`, `one novemtrigintillion a
  octotrigintillion quectoseconds`, `one
  novemtrigintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemtrigintillion quectoseconds`,
  `one- novemtrigintillion quectoseconds`), a
  hyphen before the remainder (`one
  novemtrigintillion-five hundred octotrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemtrigintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemtrigintillion quectoseconds`, `one
  novemtrigintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemtrigintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemtrigintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemtrigintillion one quectoseconds`, `one
  novemtrigintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemtrigintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.192 Quadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quadragintillion word,
  "one quadragintillion" through "nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.191.
  Even the smallest exact quadragintillion
  duration, `a quadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quadragintillion
  quectoseconds`, `ninety quadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quadragintillion`), one glued to its unit or
  itself (`onequadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quadragintillion (`quadragintillion
  quectoseconds`, `ten hundred quadragintillion
  quectoseconds`), a quadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quadragintillion zero
  quectoseconds`, `one quadragintillion hundred
  quectoseconds`, `one quadragintillion a
  novemtrigintillion quectoseconds`, `one
  quadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quadragintillion quectoseconds`,
  `one- quadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  quadragintillion-five hundred novemtrigintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  unquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quadragintillion quectoseconds`, `one
  quadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quadragintillion one quectoseconds`, `one
  quadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.193 Unquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an unquadragintillion word,
  "one unquadragintillion" through "nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "unquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.192.
  Even the smallest exact unquadragintillion
  duration, `an unquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact unquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one unquadragintillion
  quectoseconds`, `ninety unquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  unquadragintillion`), one glued to its unit or
  itself (`oneunquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one unquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied unquadragintillion (`unquadragintillion
  quectoseconds`, `ten hundred unquadragintillion
  quectoseconds`), an unquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one unquadragintillion zero
  quectoseconds`, `one unquadragintillion hundred
  quectoseconds`, `one unquadragintillion a
  quadragintillion quectoseconds`, `one
  unquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--unquadragintillion quectoseconds`,
  `one- unquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  unquadragintillion-five hundred quadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duoquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an unquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  unquadragintillion quectoseconds`, `one
  unquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-unquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An unquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  unquadragintillion one quectoseconds`, `one
  unquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one unquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.194 Duoquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duoquadragintillion word,
  "one duoquadragintillion" through "nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duoquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.193.
  Even the smallest exact duoquadragintillion
  duration, `a duoquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duoquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duoquadragintillion
  quectoseconds`, `ninety duoquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duoquadragintillion`), one glued to its unit or
  itself (`oneduoquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duoquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duoquadragintillion (`duoquadragintillion
  quectoseconds`, `ten hundred duoquadragintillion
  quectoseconds`), a duoquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duoquadragintillion zero
  quectoseconds`, `one duoquadragintillion hundred
  quectoseconds`, `one duoquadragintillion a
  unquadragintillion quectoseconds`, `one
  duoquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duoquadragintillion quectoseconds`,
  `one- duoquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  duoquadragintillion-five hundred unquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  trequadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duoquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duoquadragintillion quectoseconds`, `one
  duoquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duoquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duoquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duoquadragintillion one quectoseconds`, `one
  duoquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duoquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.195 Trequadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a trequadragintillion word,
  "one trequadragintillion" through "nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "trequadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.194.
  Even the smallest exact trequadragintillion
  duration, `a trequadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact trequadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one trequadragintillion
  quectoseconds`, `ninety trequadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  trequadragintillion`), one glued to its unit or
  itself (`onetrequadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one trequadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied trequadragintillion (`trequadragintillion
  quectoseconds`, `ten hundred trequadragintillion
  quectoseconds`), a trequadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one trequadragintillion zero
  quectoseconds`, `one trequadragintillion hundred
  quectoseconds`, `one trequadragintillion a
  duoquadragintillion quectoseconds`, `one
  trequadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--trequadragintillion quectoseconds`,
  `one- trequadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  trequadragintillion-five hundred duoquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuorquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a trequadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  trequadragintillion quectoseconds`, `one
  trequadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-trequadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A trequadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  trequadragintillion one quectoseconds`, `one
  trequadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one trequadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.196 Quattuorquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuorquadragintillion word,
  "one quattuorquadragintillion" through "nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuorquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.195.
  Even the smallest exact quattuorquadragintillion
  duration, `a quattuorquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quattuorquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuorquadragintillion
  quectoseconds`, `ninety quattuorquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuorquadragintillion`), one glued to its unit or
  itself (`onequattuorquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuorquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuorquadragintillion (`quattuorquadragintillion
  quectoseconds`, `ten hundred quattuorquadragintillion
  quectoseconds`), a quattuorquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuorquadragintillion zero
  quectoseconds`, `one quattuorquadragintillion hundred
  quectoseconds`, `one quattuorquadragintillion a
  trequadragintillion quectoseconds`, `one
  quattuorquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuorquadragintillion quectoseconds`,
  `one- quattuorquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuorquadragintillion-five hundred trequadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinquequadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuorquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuorquadragintillion quectoseconds`, `one
  quattuorquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuorquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuorquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuorquadragintillion one quectoseconds`, `one
  quattuorquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuorquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.197 Quinquequadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinquequadragintillion word,
  "one quinquequadragintillion" through "nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinquequadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.196.
  Even the smallest exact quinquequadragintillion
  duration, `a quinquequadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinquequadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinquequadragintillion
  quectoseconds`, `ninety quinquequadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinquequadragintillion`), one glued to its unit or
  itself (`onequinquequadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinquequadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinquequadragintillion (`quinquequadragintillion
  quectoseconds`, `ten hundred quinquequadragintillion
  quectoseconds`), a quinquequadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinquequadragintillion zero
  quectoseconds`, `one quinquequadragintillion hundred
  quectoseconds`, `one quinquequadragintillion a
  quattuorquadragintillion quectoseconds`, `one
  quinquequadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinquequadragintillion quectoseconds`,
  `one- quinquequadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinquequadragintillion-five hundred quattuorquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinquequadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinquequadragintillion quectoseconds`, `one
  quinquequadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinquequadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinquequadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinquequadragintillion one quectoseconds`, `one
  quinquequadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinquequadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.198 Sexquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexquadragintillion word,
  "one sexquadragintillion" through "nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.197.
  Even the smallest exact sexquadragintillion
  duration, `a sexquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sexquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexquadragintillion
  quectoseconds`, `ninety sexquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexquadragintillion`), one glued to its unit or
  itself (`onesexquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexquadragintillion (`sexquadragintillion
  quectoseconds`, `ten hundred sexquadragintillion
  quectoseconds`), a sexquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexquadragintillion zero
  quectoseconds`, `one sexquadragintillion hundred
  quectoseconds`, `one sexquadragintillion a
  quinquequadragintillion quectoseconds`, `one
  sexquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexquadragintillion quectoseconds`,
  `one- sexquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  sexquadragintillion-five hundred quinquequadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septenquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexquadragintillion quectoseconds`, `one
  sexquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexquadragintillion one quectoseconds`, `one
  sexquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.199 Septenquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septenquadragintillion word,
  "one septenquadragintillion" through "nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septenquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.198.
  Even the smallest exact septenquadragintillion
  duration, `a septenquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septenquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septenquadragintillion
  quectoseconds`, `ninety septenquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septenquadragintillion`), one glued to its unit or
  itself (`oneseptenquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septenquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septenquadragintillion (`septenquadragintillion
  quectoseconds`, `ten hundred septenquadragintillion
  quectoseconds`), a septenquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septenquadragintillion zero
  quectoseconds`, `one septenquadragintillion hundred
  quectoseconds`, `one septenquadragintillion a
  sexquadragintillion quectoseconds`, `one
  septenquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septenquadragintillion quectoseconds`,
  `one- septenquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  septenquadragintillion-five hundred sexquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octoquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septenquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septenquadragintillion quectoseconds`, `one
  septenquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septenquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septenquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septenquadragintillion one quectoseconds`, `one
  septenquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septenquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.200 Octoquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an octoquadragintillion word,
  "one octoquadragintillion" through "nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octoquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.199.
  Even the smallest exact octoquadragintillion
  duration, `an octoquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octoquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octoquadragintillion
  quectoseconds`, `ninety octoquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octoquadragintillion`), one glued to its unit or
  itself (`oneoctoquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octoquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octoquadragintillion (`octoquadragintillion
  quectoseconds`, `ten hundred octoquadragintillion
  quectoseconds`), an octoquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octoquadragintillion zero
  quectoseconds`, `one octoquadragintillion hundred
  quectoseconds`, `one octoquadragintillion a
  septenquadragintillion quectoseconds`, `one
  octoquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octoquadragintillion quectoseconds`,
  `one- octoquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  octoquadragintillion-five hundred septenquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemquadragintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an octoquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octoquadragintillion quectoseconds`, `one
  octoquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octoquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An octoquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octoquadragintillion one quectoseconds`, `one
  octoquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octoquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.201 Novemquadragintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemquadragintillion word,
  "one novemquadragintillion" through "nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemquadragintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.200.
  Even the smallest exact novemquadragintillion
  duration, `a novemquadragintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact novemquadragintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemquadragintillion
  quectoseconds`, `ninety novemquadragintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemquadragintillion`), one glued to its unit or
  itself (`onenovemquadragintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemquadragintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemquadragintillion (`novemquadragintillion
  quectoseconds`, `ten hundred novemquadragintillion
  quectoseconds`), a novemquadragintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemquadragintillion zero
  quectoseconds`, `one novemquadragintillion hundred
  quectoseconds`, `one novemquadragintillion a
  octoquadragintillion quectoseconds`, `one
  novemquadragintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemquadragintillion quectoseconds`,
  `one- novemquadragintillion quectoseconds`), a
  hyphen before the remainder (`one
  novemquadragintillion-five hundred octoquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemquadragintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemquadragintillion quectoseconds`, `one
  novemquadragintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemquadragintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemquadragintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemquadragintillion one quectoseconds`, `one
  novemquadragintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemquadragintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.202 Quinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinquagintillion word,
  "one quinquagintillion" through "nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.201.
  Even the smallest exact quinquagintillion
  duration, `a quinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinquagintillion
  quectoseconds`, `ninety quinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinquagintillion`), one glued to its unit or
  itself (`onequinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinquagintillion (`quinquagintillion
  quectoseconds`, `ten hundred quinquagintillion
  quectoseconds`), a quinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinquagintillion zero
  quectoseconds`, `one quinquagintillion hundred
  quectoseconds`, `one quinquagintillion a
  novemquadragintillion quectoseconds`, `one
  quinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinquagintillion quectoseconds`,
  `one- quinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinquagintillion-five hundred novemquadragintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  unquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinquagintillion quectoseconds`, `one
  quinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinquagintillion one quectoseconds`, `one
  quinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.203 Unquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an unquinquagintillion word,
  "one unquinquagintillion" through "nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "unquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.202.
  Even the smallest exact unquinquagintillion
  duration, `an unquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact unquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one unquinquagintillion
  quectoseconds`, `ninety unquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  unquinquagintillion`), one glued to its unit or
  itself (`oneunquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one unquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied unquinquagintillion (`unquinquagintillion
  quectoseconds`, `ten hundred unquinquagintillion
  quectoseconds`), an unquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one unquinquagintillion zero
  quectoseconds`, `one unquinquagintillion hundred
  quectoseconds`, `one unquinquagintillion a
  quinquagintillion quectoseconds`, `one
  unquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--unquinquagintillion quectoseconds`,
  `one- unquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  unquinquagintillion-five hundred quinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duoquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an unquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  unquinquagintillion quectoseconds`, `one
  unquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-unquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An unquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  unquinquagintillion one quectoseconds`, `one
  unquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one unquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.204 Duoquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duoquinquagintillion word,
  "one duoquinquagintillion" through "nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duoquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.203.
  Even the smallest exact duoquinquagintillion
  duration, `a duoquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duoquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duoquinquagintillion
  quectoseconds`, `ninety duoquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duoquinquagintillion`), one glued to its unit or
  itself (`oneduoquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duoquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duoquinquagintillion (`duoquinquagintillion
  quectoseconds`, `ten hundred duoquinquagintillion
  quectoseconds`), a duoquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duoquinquagintillion zero
  quectoseconds`, `one duoquinquagintillion hundred
  quectoseconds`, `one duoquinquagintillion a
  unquinquagintillion quectoseconds`, `one
  duoquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duoquinquagintillion quectoseconds`,
  `one- duoquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  duoquinquagintillion-five hundred unquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  trequinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duoquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duoquinquagintillion quectoseconds`, `one
  duoquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duoquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duoquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duoquinquagintillion one quectoseconds`, `one
  duoquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duoquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.205 Trequinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a trequinquagintillion word,
  "one trequinquagintillion" through "nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "trequinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.204.
  Even the smallest exact trequinquagintillion
  duration, `a trequinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact trequinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one trequinquagintillion
  quectoseconds`, `ninety trequinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  trequinquagintillion`), one glued to its unit or
  itself (`onetrequinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one trequinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied trequinquagintillion (`trequinquagintillion
  quectoseconds`, `ten hundred trequinquagintillion
  quectoseconds`), a trequinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one trequinquagintillion zero
  quectoseconds`, `one trequinquagintillion hundred
  quectoseconds`, `one trequinquagintillion a
  duoquinquagintillion quectoseconds`, `one
  trequinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--trequinquagintillion quectoseconds`,
  `one- trequinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  trequinquagintillion-five hundred duoquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuorquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a trequinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  trequinquagintillion quectoseconds`, `one
  trequinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-trequinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A trequinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  trequinquagintillion one quectoseconds`, `one
  trequinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one trequinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.206 Quattuorquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuorquinquagintillion word,
  "one quattuorquinquagintillion" through "nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuorquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.205.
  Even the smallest exact quattuorquinquagintillion
  duration, `a quattuorquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quattuorquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuorquinquagintillion
  quectoseconds`, `ninety quattuorquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuorquinquagintillion`), one glued to its unit or
  itself (`onequattuorquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuorquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuorquinquagintillion (`quattuorquinquagintillion
  quectoseconds`, `ten hundred quattuorquinquagintillion
  quectoseconds`), a quattuorquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuorquinquagintillion zero
  quectoseconds`, `one quattuorquinquagintillion hundred
  quectoseconds`, `one quattuorquinquagintillion a
  trequinquagintillion quectoseconds`, `one
  quattuorquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuorquinquagintillion quectoseconds`,
  `one- quattuorquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuorquinquagintillion-five hundred trequinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinquequinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuorquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuorquinquagintillion quectoseconds`, `one
  quattuorquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuorquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuorquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuorquinquagintillion one quectoseconds`, `one
  quattuorquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuorquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.207 Quinquequinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinquequinquagintillion word,
  "one quinquequinquagintillion" through "nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinquequinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.206.
  Even the smallest exact quinquequinquagintillion
  duration, `a quinquequinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinquequinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinquequinquagintillion
  quectoseconds`, `ninety quinquequinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinquequinquagintillion`), one glued to its unit or
  itself (`onequinquequinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinquequinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinquequinquagintillion (`quinquequinquagintillion
  quectoseconds`, `ten hundred quinquequinquagintillion
  quectoseconds`), a quinquequinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinquequinquagintillion zero
  quectoseconds`, `one quinquequinquagintillion hundred
  quectoseconds`, `one quinquequinquagintillion a
  quattuorquinquagintillion quectoseconds`, `one
  quinquequinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinquequinquagintillion quectoseconds`,
  `one- quinquequinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinquequinquagintillion-five hundred quattuorquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinquequinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinquequinquagintillion quectoseconds`, `one
  quinquequinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinquequinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinquequinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinquequinquagintillion one quectoseconds`, `one
  quinquequinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinquequinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.208 Sexquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexquinquagintillion word,
  "one sexquinquagintillion" through "nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.207.
  Even the smallest exact sexquinquagintillion
  duration, `a sexquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sexquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexquinquagintillion
  quectoseconds`, `ninety sexquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexquinquagintillion`), one glued to its unit or
  itself (`onesexquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexquinquagintillion (`sexquinquagintillion
  quectoseconds`, `ten hundred sexquinquagintillion
  quectoseconds`), a sexquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexquinquagintillion zero
  quectoseconds`, `one sexquinquagintillion hundred
  quectoseconds`, `one sexquinquagintillion a
  quinquequinquagintillion quectoseconds`, `one
  sexquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexquinquagintillion quectoseconds`,
  `one- sexquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  sexquinquagintillion-five hundred quinquequinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septenquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexquinquagintillion quectoseconds`, `one
  sexquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexquinquagintillion one quectoseconds`, `one
  sexquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.209 Septenquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septenquinquagintillion word,
  "one septenquinquagintillion" through "nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septenquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.208.
  Even the smallest exact septenquinquagintillion
  duration, `a septenquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septenquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septenquinquagintillion
  quectoseconds`, `ninety septenquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septenquinquagintillion`), one glued to its unit or
  itself (`oneseptenquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septenquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septenquinquagintillion (`septenquinquagintillion
  quectoseconds`, `ten hundred septenquinquagintillion
  quectoseconds`), a septenquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septenquinquagintillion zero
  quectoseconds`, `one septenquinquagintillion hundred
  quectoseconds`, `one septenquinquagintillion a
  sexquinquagintillion quectoseconds`, `one
  septenquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septenquinquagintillion quectoseconds`,
  `one- septenquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  septenquinquagintillion-five hundred sexquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octoquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septenquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septenquinquagintillion quectoseconds`, `one
  septenquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septenquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septenquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septenquinquagintillion one quectoseconds`, `one
  septenquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septenquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.210 Octoquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an octoquinquagintillion word,
  "one octoquinquagintillion" through "nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octoquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.209.
  Even the smallest exact octoquinquagintillion
  duration, `an octoquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octoquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octoquinquagintillion
  quectoseconds`, `ninety octoquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octoquinquagintillion`), one glued to its unit or
  itself (`oneoctoquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octoquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octoquinquagintillion (`octoquinquagintillion
  quectoseconds`, `ten hundred octoquinquagintillion
  quectoseconds`), an octoquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octoquinquagintillion zero
  quectoseconds`, `one octoquinquagintillion hundred
  quectoseconds`, `one octoquinquagintillion a
  septenquinquagintillion quectoseconds`, `one
  octoquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octoquinquagintillion quectoseconds`,
  `one- octoquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  octoquinquagintillion-five hundred septenquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemquinquagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an octoquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octoquinquagintillion quectoseconds`, `one
  octoquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octoquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An octoquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octoquinquagintillion one quectoseconds`, `one
  octoquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octoquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.211 Novemquinquagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemquinquagintillion word,
  "one novemquinquagintillion" through "nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemquinquagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.210.
  Even the smallest exact novemquinquagintillion
  duration, `a novemquinquagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact novemquinquagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemquinquagintillion
  quectoseconds`, `ninety novemquinquagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemquinquagintillion`), one glued to its unit or
  itself (`onenovemquinquagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemquinquagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemquinquagintillion (`novemquinquagintillion
  quectoseconds`, `ten hundred novemquinquagintillion
  quectoseconds`), a novemquinquagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemquinquagintillion zero
  quectoseconds`, `one novemquinquagintillion hundred
  quectoseconds`, `one novemquinquagintillion a
  octoquinquagintillion quectoseconds`, `one
  novemquinquagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemquinquagintillion quectoseconds`,
  `one- novemquinquagintillion quectoseconds`), a
  hyphen before the remainder (`one
  novemquinquagintillion-five hundred octoquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemquinquagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemquinquagintillion quectoseconds`, `one
  novemquinquagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemquinquagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemquinquagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemquinquagintillion one quectoseconds`, `one
  novemquinquagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemquinquagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.212 Sexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexagintillion word,
  "one sexagintillion" through "nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.210.
  Even the smallest exact sexagintillion
  duration, `a sexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexagintillion
  quectoseconds`, `ninety sexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexagintillion`), one glued to its unit or
  itself (`onesexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexagintillion (`sexagintillion
  quectoseconds`, `ten hundred sexagintillion
  quectoseconds`), a sexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexagintillion zero
  quectoseconds`, `one sexagintillion hundred
  quectoseconds`, `one sexagintillion a
  novemquinquagintillion quectoseconds`, `one
  sexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexagintillion quectoseconds`,
  `one- sexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  sexagintillion-five hundred novemquinquagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  unsexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexagintillion quectoseconds`, `one
  sexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexagintillion one quectoseconds`, `one
  sexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.213 Unsexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an unsexagintillion word,
  "one unsexagintillion" through "nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "unsexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.212.
  Even the smallest exact unsexagintillion
  duration, `an unsexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact unsexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one unsexagintillion
  quectoseconds`, `ninety unsexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  unsexagintillion`), one glued to its unit or
  itself (`oneunsexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one unsexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied unsexagintillion (`unsexagintillion
  quectoseconds`, `ten hundred unsexagintillion
  quectoseconds`), an unsexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one unsexagintillion zero
  quectoseconds`, `one unsexagintillion hundred
  quectoseconds`, `one unsexagintillion a
  sexagintillion quectoseconds`, `one
  unsexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--unsexagintillion quectoseconds`,
  `one- unsexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  unsexagintillion-five hundred sexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duosexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an unsexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  unsexagintillion quectoseconds`, `one
  unsexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-unsexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A unsexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  unsexagintillion one quectoseconds`, `one
  unsexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one unsexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.214 Duosexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duosexagintillion word,
  "one duosexagintillion" through "nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duosexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.213.
  Even the smallest exact duosexagintillion
  duration, `a duosexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duosexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duosexagintillion
  quectoseconds`, `ninety duosexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duosexagintillion`), one glued to its unit or
  itself (`oneduosexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duosexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duosexagintillion (`duosexagintillion
  quectoseconds`, `ten hundred duosexagintillion
  quectoseconds`), a duosexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duosexagintillion zero
  quectoseconds`, `one duosexagintillion hundred
  quectoseconds`, `one duosexagintillion a
  unsexagintillion quectoseconds`, `one
  duosexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duosexagintillion quectoseconds`,
  `one- duosexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  duosexagintillion-five hundred unsexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  tresexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duosexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duosexagintillion quectoseconds`, `one
  duosexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duosexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duosexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duosexagintillion one quectoseconds`, `one
  duosexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duosexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.215 Tresexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a tresexagintillion word,
  "one tresexagintillion" through "nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "tresexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.214.
  Even the smallest exact tresexagintillion
  duration, `a tresexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact tresexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one tresexagintillion
  quectoseconds`, `ninety tresexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  tresexagintillion`), one glued to its unit or
  itself (`onetresexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one tresexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied tresexagintillion (`tresexagintillion
  quectoseconds`, `ten hundred tresexagintillion
  quectoseconds`), a tresexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one tresexagintillion zero
  quectoseconds`, `one tresexagintillion hundred
  quectoseconds`, `one tresexagintillion a
  duosexagintillion quectoseconds`, `one
  tresexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--tresexagintillion quectoseconds`,
  `one- tresexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  tresexagintillion-five hundred duosexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuorsexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a tresexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  tresexagintillion quectoseconds`, `one
  tresexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-tresexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A tresexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  tresexagintillion one quectoseconds`, `one
  tresexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one tresexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.216 Quattuorsexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuorsexagintillion word,
  "one quattuorsexagintillion" through "nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuorsexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.215.
  Even the smallest exact quattuorsexagintillion
  duration, `a quattuorsexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quattuorsexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuorsexagintillion
  quectoseconds`, `ninety quattuorsexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuorsexagintillion`), one glued to its unit or
  itself (`onequattuorsexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuorsexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuorsexagintillion (`quattuorsexagintillion
  quectoseconds`, `ten hundred quattuorsexagintillion
  quectoseconds`), a quattuorsexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuorsexagintillion zero
  quectoseconds`, `one quattuorsexagintillion hundred
  quectoseconds`, `one quattuorsexagintillion a
  tresexagintillion quectoseconds`, `one
  quattuorsexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuorsexagintillion quectoseconds`,
  `one- quattuorsexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuorsexagintillion-five hundred tresexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinquesexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuorsexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuorsexagintillion quectoseconds`, `one
  quattuorsexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuorsexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuorsexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuorsexagintillion one quectoseconds`, `one
  quattuorsexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuorsexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.217 Quinquesexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinquesexagintillion word,
  "one quinquesexagintillion" through "nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinquesexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.216.
  Even the smallest exact quinquesexagintillion
  duration, `a quinquesexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinquesexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinquesexagintillion
  quectoseconds`, `ninety quinquesexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinquesexagintillion`), one glued to its unit or
  itself (`onequinquesexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinquesexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinquesexagintillion (`quinquesexagintillion
  quectoseconds`, `ten hundred quinquesexagintillion
  quectoseconds`), a quinquesexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinquesexagintillion zero
  quectoseconds`, `one quinquesexagintillion hundred
  quectoseconds`, `one quinquesexagintillion a
  quattuorsexagintillion quectoseconds`, `one
  quinquesexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinquesexagintillion quectoseconds`,
  `one- quinquesexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinquesexagintillion-five hundred quattuorsexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexsexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinquesexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinquesexagintillion quectoseconds`, `one
  quinquesexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinquesexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinquesexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinquesexagintillion one quectoseconds`, `one
  quinquesexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinquesexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.218 Sexsexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexsexagintillion word,
  "one sexsexagintillion" through "nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexsexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.217.
  Even the smallest exact sexsexagintillion
  duration, `a sexsexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sexsexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexsexagintillion
  quectoseconds`, `ninety sexsexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexsexagintillion`), one glued to its unit or
  itself (`onesexsexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexsexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexsexagintillion (`sexsexagintillion
  quectoseconds`, `ten hundred sexsexagintillion
  quectoseconds`), a sexsexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexsexagintillion zero
  quectoseconds`, `one sexsexagintillion hundred
  quectoseconds`, `one sexsexagintillion a
  quinquesexagintillion quectoseconds`, `one
  sexsexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexsexagintillion quectoseconds`,
  `one- sexsexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  sexsexagintillion-five hundred quinquesexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septensexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexsexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexsexagintillion quectoseconds`, `one
  sexsexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexsexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexsexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexsexagintillion one quectoseconds`, `one
  sexsexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexsexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.219 Septensexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septensexagintillion word,
  "one septensexagintillion" through "nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septensexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.218.
  Even the smallest exact septensexagintillion
  duration, `a septensexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septensexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septensexagintillion
  quectoseconds`, `ninety septensexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septensexagintillion`), one glued to its unit or
  itself (`oneseptensexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septensexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septensexagintillion (`septensexagintillion
  quectoseconds`, `ten hundred septensexagintillion
  quectoseconds`), a septensexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septensexagintillion zero
  quectoseconds`, `one septensexagintillion hundred
  quectoseconds`, `one septensexagintillion a
  sexsexagintillion quectoseconds`, `one
  septensexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septensexagintillion quectoseconds`,
  `one- septensexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  septensexagintillion-five hundred sexsexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octosexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septensexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septensexagintillion quectoseconds`, `one
  septensexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septensexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septensexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septensexagintillion one quectoseconds`, `one
  septensexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septensexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.220 Octosexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an octosexagintillion word,
  "one octosexagintillion" through "nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octosexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.219.
  Even the smallest exact octosexagintillion
  duration, `an octosexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octosexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octosexagintillion
  quectoseconds`, `ninety octosexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octosexagintillion`), one glued to its unit or
  itself (`oneoctosexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octosexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octosexagintillion (`octosexagintillion
  quectoseconds`, `ten hundred octosexagintillion
  quectoseconds`), an octosexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octosexagintillion zero
  quectoseconds`, `one octosexagintillion hundred
  quectoseconds`, `one octosexagintillion a
  septensexagintillion quectoseconds`, `one
  octosexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octosexagintillion quectoseconds`,
  `one- octosexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  octosexagintillion-five hundred septensexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemsexagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an octosexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octosexagintillion quectoseconds`, `one
  octosexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octosexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An octosexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octosexagintillion one quectoseconds`, `one
  octosexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octosexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.221 Novemsexagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemsexagintillion word,
  "one novemsexagintillion" through "nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemsexagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.220.
  Even the smallest exact novemsexagintillion
  duration, `a novemsexagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact novemsexagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemsexagintillion
  quectoseconds`, `ninety novemsexagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemsexagintillion`), one glued to its unit or
  itself (`onenovemsexagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemsexagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemsexagintillion (`novemsexagintillion
  quectoseconds`, `ten hundred novemsexagintillion
  quectoseconds`), a novemsexagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemsexagintillion zero
  quectoseconds`, `one novemsexagintillion hundred
  quectoseconds`, `one novemsexagintillion a
  octosexagintillion quectoseconds`, `one
  novemsexagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemsexagintillion quectoseconds`,
  `one- novemsexagintillion quectoseconds`), a
  hyphen before the remainder (`one
  novemsexagintillion-five hundred octosexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemsexagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemsexagintillion quectoseconds`, `one
  novemsexagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemsexagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemsexagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemsexagintillion one quectoseconds`, `one
  novemsexagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemsexagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.222 Septuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septuagintillion word,
  "one septuagintillion" through "nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.221.
  Even the smallest exact septuagintillion
  duration, `a septuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septuagintillion
  quectoseconds`, `ninety septuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septuagintillion`), one glued to its unit or
  itself (`oneseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septuagintillion (`septuagintillion
  quectoseconds`, `ten hundred septuagintillion
  quectoseconds`), a septuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septuagintillion zero
  quectoseconds`, `one septuagintillion hundred
  quectoseconds`, `one septuagintillion a
  novemsexagintillion quectoseconds`, `one
  septuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septuagintillion quectoseconds`,
  `one- septuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  septuagintillion-five hundred novemsexagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  unseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septuagintillion quectoseconds`, `one
  septuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septuagintillion one quectoseconds`, `one
  septuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.223 Unseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an unseptuagintillion word,
  "one unseptuagintillion" through "nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "unseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.222.
  Even the smallest exact unseptuagintillion
  duration, `an unseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact unseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one unseptuagintillion
  quectoseconds`, `ninety unseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  unseptuagintillion`), one glued to its unit or
  itself (`oneunseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one unseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied unseptuagintillion (`unseptuagintillion
  quectoseconds`, `ten hundred unseptuagintillion
  quectoseconds`), an unseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one unseptuagintillion zero
  quectoseconds`, `one unseptuagintillion hundred
  quectoseconds`, `one unseptuagintillion a
  septuagintillion quectoseconds`, `one
  unseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--unseptuagintillion quectoseconds`,
  `one- unseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  unseptuagintillion-five hundred septuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duoseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an unseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  unseptuagintillion quectoseconds`, `one
  unseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-unseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An unseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  unseptuagintillion one quectoseconds`, `one
  unseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one unseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.224 Duoseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duoseptuagintillion word,
  "one duoseptuagintillion" through "nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duoseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.223.
  Even the smallest exact duoseptuagintillion
  duration, `a duoseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duoseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duoseptuagintillion
  quectoseconds`, `ninety duoseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duoseptuagintillion`), one glued to its unit or
  itself (`oneduoseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duoseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duoseptuagintillion (`duoseptuagintillion
  quectoseconds`, `ten hundred duoseptuagintillion
  quectoseconds`), a duoseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duoseptuagintillion zero
  quectoseconds`, `one duoseptuagintillion hundred
  quectoseconds`, `one duoseptuagintillion a
  unseptuagintillion quectoseconds`, `one
  duoseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duoseptuagintillion quectoseconds`,
  `one- duoseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  duoseptuagintillion-five hundred unseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  treseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duoseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duoseptuagintillion quectoseconds`, `one
  duoseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duoseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duoseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duoseptuagintillion one quectoseconds`, `one
  duoseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duoseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.225 Treseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a treseptuagintillion word,
  "one treseptuagintillion" through "nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "treseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.224.
  Even the smallest exact treseptuagintillion
  duration, `a treseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact treseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one treseptuagintillion
  quectoseconds`, `ninety treseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  treseptuagintillion`), one glued to its unit or
  itself (`onetreseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one treseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied treseptuagintillion (`treseptuagintillion
  quectoseconds`, `ten hundred treseptuagintillion
  quectoseconds`), a treseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one treseptuagintillion zero
  quectoseconds`, `one treseptuagintillion hundred
  quectoseconds`, `one treseptuagintillion a
  duoseptuagintillion quectoseconds`, `one
  treseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--treseptuagintillion quectoseconds`,
  `one- treseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  treseptuagintillion-five hundred duoseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuorseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a treseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  treseptuagintillion quectoseconds`, `one
  treseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-treseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A treseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  treseptuagintillion one quectoseconds`, `one
  treseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one treseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.226 Quattuorseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quattuorseptuagintillion word,
  "one quattuorseptuagintillion" through "nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quattuorseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.225.
  Even the smallest exact quattuorseptuagintillion
  duration, `a quattuorseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quattuorseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quattuorseptuagintillion
  quectoseconds`, `ninety quattuorseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quattuorseptuagintillion`), one glued to its unit or
  itself (`onequattuorseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quattuorseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quattuorseptuagintillion (`quattuorseptuagintillion
  quectoseconds`, `ten hundred quattuorseptuagintillion
  quectoseconds`), a quattuorseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quattuorseptuagintillion zero
  quectoseconds`, `one quattuorseptuagintillion hundred
  quectoseconds`, `one quattuorseptuagintillion a
  treseptuagintillion quectoseconds`, `one
  quattuorseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quattuorseptuagintillion quectoseconds`,
  `one- quattuorseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quattuorseptuagintillion-five hundred treseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quinqueseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quattuorseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quattuorseptuagintillion quectoseconds`, `one
  quattuorseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quattuorseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quattuorseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quattuorseptuagintillion one quectoseconds`, `one
  quattuorseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quattuorseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.227 Quinqueseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a quinqueseptuagintillion word,
  "one quinqueseptuagintillion" through "nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine vigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "quinqueseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  vigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.226.
  Even the smallest exact quinqueseptuagintillion
  duration, `a quinqueseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact quinqueseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one quinqueseptuagintillion
  quectoseconds`, `ninety quinqueseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  quinqueseptuagintillion`), one glued to its unit or
  itself (`onequinqueseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one quinqueseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied quinqueseptuagintillion (`quinqueseptuagintillion
  quectoseconds`, `ten hundred quinqueseptuagintillion
  quectoseconds`), a quinqueseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one quinqueseptuagintillion zero
  quectoseconds`, `one quinqueseptuagintillion hundred
  quectoseconds`, `one quinqueseptuagintillion a
  quattuorseptuagintillion quectoseconds`, `one
  quinqueseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--quinqueseptuagintillion quectoseconds`,
  `one- quinqueseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  quinqueseptuagintillion-five hundred quattuorseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine vigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  sexseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a quinqueseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  quinqueseptuagintillion quectoseconds`, `one
  quinqueseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-quinqueseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A quinqueseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  quinqueseptuagintillion one quectoseconds`, `one
  quinqueseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one quinqueseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.228 Sexseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a sexseptuagintillion word,
  "one sexseptuagintillion" through "nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine unvigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "sexseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  unvigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.227.
  Even the smallest exact sexseptuagintillion
  duration, `a sexseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact sexseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one sexseptuagintillion
  quectoseconds`, `ninety sexseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  sexseptuagintillion`), one glued to its unit or
  itself (`onesexseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one sexseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied sexseptuagintillion (`sexseptuagintillion
  quectoseconds`, `ten hundred sexseptuagintillion
  quectoseconds`), a sexseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one sexseptuagintillion zero
  quectoseconds`, `one sexseptuagintillion hundred
  quectoseconds`, `one sexseptuagintillion a
  quinqueseptuagintillion quectoseconds`, `one
  sexseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--sexseptuagintillion quectoseconds`,
  `one- sexseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  sexseptuagintillion-five hundred quinqueseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine unvigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  septenseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a sexseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  sexseptuagintillion quectoseconds`, `one
  sexseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-sexseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A sexseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  sexseptuagintillion one quectoseconds`, `one
  sexseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one sexseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.229 Septenseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a septenseptuagintillion word,
  "one septenseptuagintillion" through "nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine duovigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "septenseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  duovigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.228.
  Even the smallest exact septenseptuagintillion
  duration, `a septenseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact septenseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one septenseptuagintillion
  quectoseconds`, `ninety septenseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  septenseptuagintillion`), one glued to its unit or
  itself (`oneseptenseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one septenseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied septenseptuagintillion (`septenseptuagintillion
  quectoseconds`, `ten hundred septenseptuagintillion
  quectoseconds`), a septenseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one septenseptuagintillion zero
  quectoseconds`, `one septenseptuagintillion hundred
  quectoseconds`, `one septenseptuagintillion a
  sexseptuagintillion quectoseconds`, `one
  septenseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--septenseptuagintillion quectoseconds`,
  `one- septenseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  septenseptuagintillion-five hundred sexseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine duovigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octoseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a septenseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  septenseptuagintillion quectoseconds`, `one
  septenseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-septenseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A septenseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  septenseptuagintillion one quectoseconds`, `one
  septenseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one septenseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.230 Octoseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an octoseptuagintillion word,
  "one octoseptuagintillion" through "nine hundred
  ninety-nine octoseptuagintillion nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine trevigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octoseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  septenseptuagintillion nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  trevigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.229.
  Even the smallest exact octoseptuagintillion
  duration, `an octoseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octoseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octoseptuagintillion
  quectoseconds`, `ninety octoseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octoseptuagintillion`), one glued to its unit or
  itself (`oneoctoseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octoseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octoseptuagintillion (`octoseptuagintillion
  quectoseconds`, `ten hundred octoseptuagintillion
  quectoseconds`), an octoseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octoseptuagintillion zero
  quectoseconds`, `one octoseptuagintillion hundred
  quectoseconds`, `one octoseptuagintillion a
  septenseptuagintillion quectoseconds`, `one
  octoseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octoseptuagintillion quectoseconds`,
  `one- octoseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  octoseptuagintillion-five hundred septenseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octoseptuagintillion nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine trevigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  novemseptuagintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an octoseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octoseptuagintillion quectoseconds`, `one
  octoseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octoseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An octoseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octoseptuagintillion one quectoseconds`, `one
  octoseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octoseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.231 Novemseptuagintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a novemseptuagintillion word,
  "one novemseptuagintillion" through "nine hundred
  ninety-nine novemseptuagintillion nine hundred
  ninety-nine octoseptuagintillion nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine quattuorvigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "novemseptuagintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octoseptuagintillion nine hundred ninety-nine
  septenseptuagintillion nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  quattuorvigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.230.
  Even the smallest exact novemseptuagintillion
  duration, `a novemseptuagintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact novemseptuagintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one novemseptuagintillion
  quectoseconds`, `ninety novemseptuagintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  novemseptuagintillion`), one glued to its unit or
  itself (`onenovemseptuagintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one novemseptuagintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied novemseptuagintillion (`novemseptuagintillion
  quectoseconds`, `ten hundred novemseptuagintillion
  quectoseconds`), a novemseptuagintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one novemseptuagintillion zero
  quectoseconds`, `one novemseptuagintillion hundred
  quectoseconds`, `one novemseptuagintillion a
  octoseptuagintillion quectoseconds`, `one
  novemseptuagintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--novemseptuagintillion quectoseconds`,
  `one- novemseptuagintillion quectoseconds`), a
  hyphen before the remainder (`one
  novemseptuagintillion-five hundred octoseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine novemseptuagintillion nine
  hundred ninety-nine octoseptuagintillion nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine quattuorvigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  octogintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a novemseptuagintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  novemseptuagintillion quectoseconds`, `one
  novemseptuagintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-novemseptuagintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A novemseptuagintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  novemseptuagintillion one quectoseconds`, `one
  novemseptuagintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one novemseptuagintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.232 Octogintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an octogintillion word,
  "one octogintillion" through "nine hundred
  ninety-nine octogintillion nine hundred
  ninety-nine novemseptuagintillion nine hundred
  ninety-nine octoseptuagintillion nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine quinquavigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "octogintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  novemseptuagintillion nine hundred ninety-nine
  octoseptuagintillion nine hundred ninety-nine
  septenseptuagintillion nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  quinquavigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.231.
  Even the smallest exact octogintillion
  duration, `an octogintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact octogintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one octogintillion
  quectoseconds`, `ninety octogintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  octogintillion`), one glued to its unit or
  itself (`oneoctogintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one octogintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied octogintillion (`octogintillion
  quectoseconds`, `ten hundred octogintillion
  quectoseconds`), an octogintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one octogintillion zero
  quectoseconds`, `one octogintillion hundred
  quectoseconds`, `one octogintillion a
  novemseptuagintillion quectoseconds`, `one
  octogintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--octogintillion quectoseconds`,
  `one- octogintillion quectoseconds`), a
  hyphen before the remainder (`one
  octogintillion-five hundred novemseptuagintillion
  quectoseconds`), and words past nine
  hundred ninety-nine octogintillion nine
  hundred ninety-nine novemseptuagintillion nine
  hundred ninety-nine octoseptuagintillion nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine quinquavigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  unoctogintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an octogintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  octogintillion quectoseconds`, `one
  octogintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-octogintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An octogintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  octogintillion one quectoseconds`, `one
  octogintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one octogintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.233 Unoctogintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with an unoctogintillion word,
  "one unoctogintillion" through "nine hundred
  ninety-nine unoctogintillion nine hundred
  ninety-nine octogintillion nine hundred
  ninety-nine novemseptuagintillion nine hundred
  ninety-nine octoseptuagintillion nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine sexvigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "unoctogintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  octogintillion nine hundred ninety-nine
  novemseptuagintillion nine hundred ninety-nine
  octoseptuagintillion nine hundred ninety-nine
  septenseptuagintillion nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  sexvigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.232.
  Even the smallest exact unoctogintillion
  duration, `an unoctogintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact unoctogintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one unoctogintillion
  quectoseconds`, `ninety unoctogintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  unoctogintillion`), one glued to its unit or
  itself (`oneunoctogintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one unoctogintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied unoctogintillion (`unoctogintillion
  quectoseconds`, `ten hundred unoctogintillion
  quectoseconds`), an unoctogintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one unoctogintillion zero
  quectoseconds`, `one unoctogintillion hundred
  quectoseconds`, `one unoctogintillion a
  octogintillion quectoseconds`, `one
  unoctogintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--unoctogintillion quectoseconds`,
  `one- unoctogintillion quectoseconds`), a
  hyphen before the remainder (`one
  unoctogintillion-five hundred octogintillion
  quectoseconds`), and words past nine
  hundred ninety-nine unoctogintillion nine
  hundred ninety-nine octogintillion nine
  hundred ninety-nine novemseptuagintillion nine
  hundred ninety-nine octoseptuagintillion nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine sexvigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  duooctogintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — an unoctogintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  unoctogintillion quectoseconds`, `one
  unoctogintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-unoctogintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. An unoctogintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  unoctogintillion one quectoseconds`, `one
  unoctogintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one unoctogintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.234 Duooctogintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a duooctogintillion word,
  "one duooctogintillion" through "nine hundred
  ninety-nine duooctogintillion nine hundred
  ninety-nine unoctogintillion nine hundred
  ninety-nine octogintillion nine hundred
  ninety-nine novemseptuagintillion nine hundred
  ninety-nine octoseptuagintillion nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine septenvigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "duooctogintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  unoctogintillion nine hundred ninety-nine
  octogintillion nine hundred ninety-nine
  novemseptuagintillion nine hundred ninety-nine
  octoseptuagintillion nine hundred ninety-nine
  septenseptuagintillion nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  septenvigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.233.
  Even the smallest exact duooctogintillion
  duration, `a duooctogintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact duooctogintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one duooctogintillion
  quectoseconds`, `ninety duooctogintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  duooctogintillion`), one glued to its unit or
  itself (`oneduooctogintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one duooctogintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied duooctogintillion (`duooctogintillion
  quectoseconds`, `ten hundred duooctogintillion
  quectoseconds`), a duooctogintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one duooctogintillion zero
  quectoseconds`, `one duooctogintillion hundred
  quectoseconds`, `one duooctogintillion a
  unoctogintillion quectoseconds`, `one
  duooctogintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--duooctogintillion quectoseconds`,
  `one- duooctogintillion quectoseconds`), a
  hyphen before the remainder (`one
  duooctogintillion-five hundred unoctogintillion
  quectoseconds`), and words past nine
  hundred ninety-nine duooctogintillion nine
  hundred ninety-nine unoctogintillion nine
  hundred ninety-nine octogintillion nine
  hundred ninety-nine novemseptuagintillion nine
  hundred ninety-nine octoseptuagintillion nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine septenvigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  treoctogintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a duooctogintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  duooctogintillion quectoseconds`, `one
  duooctogintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-duooctogintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A duooctogintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  duooctogintillion one quectoseconds`, `one
  duooctogintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one duooctogintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

- [x] M19.235 Treoctogintillion word number durations
  (Dec 24, 2026): a duration component may
  spell its number with a treoctogintillion word,
  "one treoctogintillion" through "nine hundred
  ninety-nine treoctogintillion nine hundred
  ninety-nine duooctogintillion nine hundred
  ninety-nine unoctogintillion nine hundred
  ninety-nine octogintillion nine hundred
  ninety-nine novemseptuagintillion nine hundred
  ninety-nine octoseptuagintillion nine hundred
  ninety-nine septenseptuagintillion nine hundred
  ninety-nine sexseptuagintillion nine hundred
  ninety-nine quinqueseptuagintillion nine hundred
  ninety-nine quattuorseptuagintillion nine hundred
  ninety-nine treseptuagintillion nine hundred
  ninety-nine duoseptuagintillion nine hundred
  ninety-nine unseptuagintillion nine hundred
  ninety-nine septuagintillion nine hundred
  ninety-nine novemsexagintillion nine hundred
  ninety-nine octosexagintillion nine hundred
  ninety-nine septensexagintillion nine hundred
  ninety-nine sexsexagintillion nine hundred
  ninety-nine quinquesexagintillion nine hundred
  ninety-nine quattuorsexagintillion nine hundred
  ninety-nine tresexagintillion nine hundred
  ninety-nine duosexagintillion nine hundred
  ninety-nine unsexagintillion nine hundred
  ninety-nine sexagintillion nine hundred
  ninety-nine novemquinquagintillion nine hundred
  ninety-nine octoquinquagintillion nine hundred
  ninety-nine septenquinquagintillion nine hundred
  ninety-nine sexquinquagintillion nine hundred
  ninety-nine quinquequinquagintillion nine hundred
  ninety-nine quattuorquinquagintillion nine hundred
  ninety-nine trequinquagintillion nine hundred
  ninety-nine duoquinquagintillion nine hundred
  ninety-nine unquinquagintillion nine hundred
  ninety-nine quinquagintillion nine hundred
  ninety-nine novemquadragintillion nine hundred
  ninety-nine octoquadragintillion nine hundred
  ninety-nine septenquadragintillion nine hundred
  ninety-nine sexquadragintillion nine hundred
  ninety-nine quinquequadragintillion nine hundred
  ninety-nine quattuorquadragintillion nine hundred
  ninety-nine trequadragintillion nine hundred
  ninety-nine duoquadragintillion nine hundred
  ninety-nine unquadragintillion nine hundred
  ninety-nine quadragintillion nine hundred
  ninety-nine novemtrigintillion nine hundred
  ninety-nine octotrigintillion nine hundred
  ninety-nine septentrigintillion nine hundred
  ninety-nine sextrigintillion nine hundred
  ninety-nine quinquetrigintillion nine hundred
  ninety-nine quattuortrigintillion nine hundred
  ninety-nine tretrigintillion nine hundred
  ninety-nine duotrigintillion nine hundred
  ninety-nine untrigintillion nine hundred
  ninety-nine trigintillion nine hundred
  ninety-nine novemvigintillion nine hundred
  ninety-nine octovigintillion nine hundred
  ninety-nine novemdecillion nine hundred
  ninety-nine octodecillion nine hundred
  ninety-nine septendecillion nine hundred
  ninety-nine sexdecillion nine hundred
  ninety-nine quindecillion nine hundred
  ninety-nine quattuordecillion nine hundred
  ninety-nine tredecillion nine hundred
  ninety-nine duodecillion nine hundred
  ninety-nine undecillion nine hundred
  ninety-nine decillion nine hundred
  ninety-nine nonillion nine hundred
  ninety-nine octillion nine hundred
  ninety-nine septillion nine hundred
  ninety-nine sextillion nine hundred
  ninety-nine quintillion nine hundred
  ninety-nine quadrillion nine hundred
  ninety-nine trillion nine hundred
  ninety-nine billion nine hundred
  ninety-nine million nine hundred
  ninety-nine thousand nine hundred
  ninety-nine" (a multiplier "one" through
  "nine hundred ninety-nine" or the article
  joined to "treoctogintillion" by one hyphen or
  spaces/tabs, then an optional remainder
  "one" through "nine hundred ninety-nine
  duooctogintillion nine hundred ninety-nine
  unoctogintillion nine hundred ninety-nine
  octogintillion nine hundred ninety-nine
  novemseptuagintillion nine hundred ninety-nine
  octoseptuagintillion nine hundred ninety-nine
  septenseptuagintillion nine hundred ninety-nine
  sexseptuagintillion nine hundred ninety-nine
  quinqueseptuagintillion nine hundred ninety-nine
  quattuorseptuagintillion nine hundred ninety-nine
  treseptuagintillion nine hundred ninety-nine
  duoseptuagintillion nine hundred ninety-nine
  unseptuagintillion nine hundred ninety-nine
  septuagintillion nine hundred ninety-nine
  novemsexagintillion nine hundred ninety-nine
  octosexagintillion nine hundred ninety-nine
  septensexagintillion nine hundred ninety-nine
  sexsexagintillion nine hundred ninety-nine
  quinquesexagintillion nine hundred ninety-nine
  quattuorsexagintillion nine hundred ninety-nine
  tresexagintillion nine hundred ninety-nine
  duosexagintillion nine hundred ninety-nine
  unsexagintillion nine hundred ninety-nine
  sexagintillion nine hundred ninety-nine
  novemquinquagintillion nine hundred ninety-nine
  octoquinquagintillion nine hundred ninety-nine
  septenquinquagintillion nine hundred ninety-nine
  sexquinquagintillion nine hundred ninety-nine
  quinquequinquagintillion nine hundred ninety-nine
  quattuorquinquagintillion nine hundred ninety-nine
  trequinquagintillion nine hundred ninety-nine
  duoquinquagintillion nine hundred ninety-nine
  unquinquagintillion nine hundred ninety-nine
  quinquagintillion nine hundred ninety-nine
  novemquadragintillion nine hundred ninety-nine
  octoquadragintillion nine hundred ninety-nine
  septenquadragintillion nine hundred ninety-nine
  sexquadragintillion nine hundred ninety-nine
  quinquequadragintillion nine hundred ninety-nine
  quattuorquadragintillion nine hundred ninety-nine
  trequadragintillion nine hundred ninety-nine
  duoquadragintillion nine hundred ninety-nine
  unquadragintillion nine hundred ninety-nine
  quadragintillion nine hundred ninety-nine
  novemtrigintillion nine hundred ninety-nine
  octotrigintillion nine hundred ninety-nine
  septentrigintillion nine hundred ninety-nine
  sextrigintillion nine hundred ninety-nine
  quinquetrigintillion nine hundred ninety-nine
  quattuortrigintillion nine hundred ninety-nine
  tretrigintillion nine hundred ninety-nine
  duotrigintillion nine hundred ninety-nine
  untrigintillion nine hundred ninety-nine
  trigintillion nine hundred ninety-nine
  novemvigintillion nine hundred ninety-nine
  octovigintillion nine hundred ninety-nine
  novemdecillion nine hundred ninety-nine
  octodecillion nine hundred ninety-nine
  septendecillion nine hundred ninety-nine
  sexdecillion nine hundred ninety-nine
  quindecillion nine hundred ninety-nine
  quattuordecillion nine hundred ninety-nine
  tredecillion nine hundred ninety-nine
  duodecillion nine hundred ninety-nine
  undecillion nine hundred ninety-nine
  decillion nine hundred ninety-nine
  nonillion nine hundred ninety-nine
  octillion nine hundred ninety-nine
  septillion nine hundred ninety-nine
  sextillion nine hundred ninety-nine
  quintillion nine hundred ninety-nine
  quadrillion nine hundred ninety-nine
  trillion nine hundred ninety-nine
  billion nine hundred ninety-nine
  million nine hundred ninety-nine
  thousand nine hundred ninety-nine" after
  spaces/tabs, with or without "and";
  case-insensitive), extending M19.234.
  Even the smallest exact treoctogintillion
  duration, `a treoctogintillion quectoseconds`,
  is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds — past either cap — so
  every exact treoctogintillion form is the named
  over-cap error instead of a not-a-count
  fallback (`one treoctogintillion
  quectoseconds`, `ninety treoctogintillion
  quectoseconds`, compounds likewise;
  likewise the
  space/colon/slash/single-dash/underscore/abbreviation
  forms, with padding/unit); `half a
  minute` stays not-a-count. The word
  stands where a component's digits
  would, spaces/tabs between it and its
  unit. A word with no unit (`one
  treoctogintillion`), one glued to its unit or
  itself (`onetreoctogintillion quectoseconds`),
  a doubled word, one after a number, a
  fraction with it (`one treoctogintillion.5
  quectoseconds`), one before digits, a
  leading plus before it, a bare or
  mis-multiplied treoctogintillion (`treoctogintillion
  quectoseconds`, `ten hundred treoctogintillion
  quectoseconds`), a treoctogintillion with a
  zero, bare-hundred, article, or missing
  remainder (`one treoctogintillion zero
  quectoseconds`, `one treoctogintillion hundred
  quectoseconds`, `one treoctogintillion a
  duooctogintillion quectoseconds`, `one
  treoctogintillion and quectoseconds`), a
  doubled or spaced hyphen
  (`one--treoctogintillion quectoseconds`,
  `one- treoctogintillion quectoseconds`), a
  hyphen before the remainder (`one
  treoctogintillion-five hundred duooctogintillion
  quectoseconds`), and words past nine
  hundred ninety-nine treoctogintillion nine
  hundred ninety-nine duooctogintillion nine
  hundred ninety-nine unoctogintillion nine
  hundred ninety-nine octogintillion nine
  hundred ninety-nine novemseptuagintillion nine
  hundred ninety-nine octoseptuagintillion nine
  hundred ninety-nine septenseptuagintillion nine
  hundred ninety-nine sexseptuagintillion nine
  hundred ninety-nine quinqueseptuagintillion nine
  hundred ninety-nine quattuorseptuagintillion nine
  hundred ninety-nine treseptuagintillion nine
  hundred ninety-nine duoseptuagintillion nine
  hundred ninety-nine unseptuagintillion nine
  hundred ninety-nine septuagintillion nine
  hundred ninety-nine novemsexagintillion nine
  hundred ninety-nine octosexagintillion nine
  hundred ninety-nine septensexagintillion nine
  hundred ninety-nine sexsexagintillion nine
  hundred ninety-nine quinquesexagintillion nine
  hundred ninety-nine quattuorsexagintillion nine
  hundred ninety-nine tresexagintillion nine
  hundred ninety-nine duosexagintillion nine
  hundred ninety-nine unsexagintillion nine
  hundred ninety-nine sexagintillion nine
  hundred ninety-nine novemquinquagintillion nine
  hundred ninety-nine octoquinquagintillion nine
  hundred ninety-nine septenquinquagintillion nine
  hundred ninety-nine sexquinquagintillion nine
  hundred ninety-nine quinquequinquagintillion nine
  hundred ninety-nine quattuorquinquagintillion nine
  hundred ninety-nine trequinquagintillion nine
  hundred ninety-nine duoquinquagintillion nine
  hundred ninety-nine unquinquagintillion nine
  hundred ninety-nine quinquagintillion nine
  hundred ninety-nine novemquadragintillion nine
  hundred ninety-nine octoquadragintillion nine
  hundred ninety-nine septenquadragintillion nine
  hundred ninety-nine sexquadragintillion nine
  hundred ninety-nine quinquequadragintillion nine
  hundred ninety-nine quattuorquadragintillion nine
  hundred ninety-nine trequadragintillion nine
  hundred ninety-nine duoquadragintillion nine
  hundred ninety-nine unquadragintillion nine
  hundred ninety-nine quadragintillion nine
  hundred ninety-nine novemtrigintillion nine
  hundred ninety-nine octotrigintillion nine
  hundred ninety-nine septentrigintillion nine
  hundred ninety-nine sextrigintillion nine
  hundred ninety-nine quinquetrigintillion nine
  hundred ninety-nine quattuortrigintillion nine
  hundred ninety-nine tretrigintillion nine
  hundred ninety-nine duotrigintillion nine
  hundred ninety-nine untrigintillion nine
  hundred ninety-nine trigintillion nine
  hundred ninety-nine novemvigintillion nine
  hundred ninety-nine octovigintillion nine
  hundred ninety-nine novemdecillion nine
  hundred ninety-nine octodecillion nine
  hundred ninety-nine septendecillion nine
  hundred ninety-nine sexdecillion nine
  hundred ninety-nine quindecillion nine
  hundred ninety-nine quattuordecillion nine
  hundred ninety-nine tredecillion nine
  hundred ninety-nine duodecillion nine
  hundred ninety-nine undecillion nine
  hundred ninety-nine decillion nine
  hundred ninety-nine nonillion nine
  hundred ninety-nine octillion nine
  hundred ninety-nine septillion nine
  hundred ninety-nine sextillion nine
  hundred ninety-nine quintillion nine
  hundred ninety-nine quadrillion nine
  hundred ninety-nine trillion nine
  hundred ninety-nine billion nine
  hundred ninety-nine million nine
  hundred ninety-nine thousand nine
  hundred ninety-nine or for zero (`one
  quattuoroctogintillion quectoseconds`, `zero
  minutes`) stay not-a-count. All
  compound rules stand (order, at most
  once, exact to a thousandth); only the
  duration flags convert — a treoctogintillion
  form on `--vr-frames` stays
  not-a-count, never guessed as time.
  Past the cap is the named over-cap
  error, never an overflow (`one
  treoctogintillion quectoseconds`, `one
  treoctogintillion rontoseconds`). Plain digits
  and the
  article/one-to-nine-hundred-ninety-nine-treoctogintillion/joined/spaced/conjoined/punctuated
  compounds unchanged; after `--`
  ignored. A treoctogintillion value overflows
  uint64_t, so it is carried as an exact
  digit string; a remainder breaking
  whole-millisecond exactness (`one
  treoctogintillion one quectoseconds`, `one
  treoctogintillion one rontoseconds`) stays
  not-a-count, never saturating into
  over-cap. Usage text names it. 8 new
  harness checks; stub and SDK counts in
  docs/M19-CI.md. Console
  `--vr-seconds=one treoctogintillion
  quectoseconds` exercised locally
  (named over-cap).
  UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand — see
  docs/M19-CI.md.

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
