# M8 in-VR awareness & navigation (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity,
M6 landed comfort, settings, and session polish, M7 landed
session continuity and integration. M8 is the awareness
pass: the wearer is in a headset and cannot glance at a
desktop — the shell has to tell them what is happening
around them and where they are, in the world, without a
panel open. Each item follows the same split as M1–M7 —
the harness-provable logic half lands here first, the
Filament / Win32 leg and any `lp_*` core surface follow
when their gates clear. The shell never reimplements
protocol: anything that needs the grid waits on
linkpoint-base.

## Queue (in order)

- [x] **M8.1 toast / notification queue** (Dec 4, 2026):
  `ToastQueue` — transient system messages in the headset
  (login succeeded / failed, teleport done, a friend
  arrived, the session is reconnecting, a chat message
  arrived while the log was closed): four kinds (info /
  success / warning / error), a 5 s default lifetime,
  a four-toast cap with the oldest dropping, a repeated
  kind + text refreshing the live toast instead of
  stacking, an exclusive expiry boundary, backwards-clock
  refusal — see docs/M8-TOAST.md. Pure shell presentation,
  no `lp_*` surface involved. The Filament leg drawing the
  toasts and where they float are Windows-gated; where
  they sit is Joe's call when work reaches it.
- [x] **M8.2 nearby radar** (Dec 4, 2026): `NearbyRadar` —
  the M4 roster + the M5.5 landmarks as facing-relative
  bearings and ground-plane distances from the rig's head
  pose, nearest first, distances clamped to a configurable
  range — see docs/M8-RADAR.md. Pure geometry on data the
  shell already holds; the Filament leg drawing the radar
  is Windows-gated.
- [x] **M8.3 nearby / friends panel** (Dec 4, 2026): `FriendsPanel` —
  the roster as clickable rows on the M7.1 panel pattern
  (distance, speaking indicator, local mute state, click to face
  the avatar) — see docs/M8-FRIENDS.md. Pure shell presentation
  on the M4 roster; the Filament leg drawing the panel is
  Windows-gated.
- [x] **M8.4 teleport history** (Dec 4, 2026): `TeleportHistory` —
  back / forward through the rig positions visited this session
  (a capped stack, a new teleport pushing the old feet and
  clearing the forward path) — see docs/M8-HISTORY.md. Pure
  shell state on data the shell already holds; the rig move is
  local only until the core agent-update path exists.
- [x] **M8.5 region info panel** (Dec 4, 2026): `RegionInfoPanel` —
  region name, parcel, and owner as a read-only panel on the
  M7.1 pattern, position and facing read live from the rig —
  see docs/M8-REGION.md. Display logic only: the region /
  parcel data waits on an `lp_*` surface in linkpoint-base.
- [x] **M8.6 session clock / play-time** (Dec 4, 2026):
  `SessionClock` + `PlayTimeStore` — elapsed time in-world
  this session and total play-time, `H:MM:SS` formatting, a
  mirror-window line and in-VR readout lines, the persisted
  total in `play_time.txt` — see docs/M8-CLOCK.md. Pure shell
  timekeeping on the app's clock; no grid traffic. The app
  wiring (store → clock at startup, session elapsed → store
  at stop) and the Filament leg drawing the readout are the
  next chunks.
- [x] **M8.7 object context menu** (Dec 4, 2026) — the M5.1
  picker's context action as a real menu (touch / sit / pay /
  ...) on the M7.1 panel pattern: the menu state machine is
  pure shell logic; executing touch / sit / pay waits on the
  `lp_*` object-action surface in linkpoint-base — see
  docs/M8-CONTEXT-MENU.md. **The M8 queue is now complete.**

## Not in M8

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M8 either; it moves when the core does.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
