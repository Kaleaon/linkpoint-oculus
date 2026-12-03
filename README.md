# linkpoint-oculus

**Linkpoint Viewer for Oculus Rift** — a PC VR shell for Second Life / OpenSim, built over the shared `linkpoint-base` core.

Current release: **none yet** — M1 shell skeleton landed Dec 3, 2026 (see `docs/M1-SKELETON.md`); no Windows build has run yet. This page will show the current release up top once one is published.

## What this is

A stereoscopic VR viewer for the Oculus Rift family (Rift CV1 and Rift S) running on Windows PC VR. It is its own model in the Linkpoint family — its own repo, per the family rule — and it is **not** folded into `linkpoint-pc`: the desktop viewer and the VR viewer have different rendering, input, and comfort requirements.

| Linkpoint model | Repo |
|---|---|
| Android | `Kaleaon/Linkpoint-Android` |
| Windows desktop | `Kaleaon/linkpoint-pc` |
| iOS | `Kaleaon/Linkpoint-Apple` |
| macOS | `Kaleaon/linkpoint-mac` |
| Linux | `Kaleaon/linkpoint-linux` |
| Flip phones | `Kaleaon/Linkpoint-Flip` |
| **Oculus Rift (this repo)** | **`Kaleaon/linkpoint-oculus`** |
| Shared core | `Kaleaon/linkpoint-base` |

## Target and stack (decided at founding, Dec 3, 2026)

- **Runtime: OpenXR**, not the legacy Oculus PC SDK. The legacy SDK is deprecated and closed; OpenXR is the supported path for Rift / Rift S through the Meta (Oculus) OpenXR runtime, and the same build can also run under SteamVR. "Oculus Rift compatible" means: detects and runs correctly on the Oculus runtime with a Rift / Rift S headset and Touch controllers.
- **Shell: C++ (MSVC) on Windows**, like `linkpoint-pc`, sharing its conventions where they genuinely fit — and diverging where VR requires it.
- **Rendering: Filament on Vulkan**, rendering to OpenXR Vulkan swapchains — two views (left/right eye), per-eye projection, head-tracked camera driven by the OpenXR pose, with a desktop mirror window.
- **Core: `linkpoint-base`** (Kotlin Multiplatform) compiled to its native Windows DLL (mingwX64) with a C ABI. All grid protocol, session, chat, inventory and asset behaviour lives in the shared core; this repo is the VR shell only. Protocol behaviour is never re-invented here.
- **Input: Oculus Touch controllers** — laser-pointer UI interaction, thumbstick smooth locomotion, snap turn (default), teleport locomotion option, trigger = touch/select, grip = grab.
- **Login starts on the desktop mirror**: credentials are typed on the flat desktop window (typing passwords with a laser pointer is a last resort), then the session is entered in VR. In-VR login panels come later.

## Comfort and safety defaults

- Snap turn by default (smooth turn is an option), movement vignette on by default, seated and standing / room-scale modes both supported, fixed horizon option, and a frame-rate guard that drops render scale before it drops frames. VR sickness is a bug, not a user problem.

## Milestones

1. **M1 — Scaffold + login**: repo, architecture/scope docs, OpenXR session init that detects a Rift-class headset, desktop mirror window with the shared login flow calling into `linkpoint-base`, graceful flat fallback when no headset is present.
2. **M2 — In-world stereo**: log in to a real grid, head-tracked stereoscopic scene rendering (terrain + prims via the core/Filament path), seated mode.
3. **M3 — Touch interaction**: laser-pointer UI, object touch / sit, thumbstick + teleport locomotion, avatar movement synced to the core.
4. **M4 — Social in VR**: chat / IM panels, nearby people, voice where the grid offers it, inventory basics.
5. **M5+ — Full viewer parity** in milestones, following the shared Linkpoint roadmap.

## Honest status

- Nothing here has run on a Rift yet. Development starts on a Linux VM with **no MSVC, no Windows SDK, no OpenXR runtime, and no headset** — shell source is written against the OpenXR / Filament documentation and labelled **UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET** until it is run on real Windows + Rift hardware.
- Automated crash / log reporting follows the family-wide diagnostics spec (reports are redacted — no credentials or session keys — before they leave the device), as in every other Linkpoint shell.
- Linkpoint viewers are open source, per Second Life's viewer policy.

## Related

- Shared core: https://github.com/Kaleaon/linkpoint-base
- Desktop Windows viewer: https://github.com/Kaleaon/linkpoint-pc
