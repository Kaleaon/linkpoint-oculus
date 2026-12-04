# M5+ parity — the viewer feature queue (Dec 3, 2026)

M1–M4 landed the shell: login, stereo in-world, Touch locomotion +
laser UI, social presence + text chat. M5 is parity: the viewer
features a flat Linkpoint user expects, brought into VR one logic
half at a time. Each item follows the same split as M1–M4 — the
harness-provable logic half lands here first, the Filament / Win32
leg and any `lp_*` core surface follow when their gates clear. The
shell never reimplements protocol: anything that needs the grid
waits on linkpoint-base.

## Queue (in order)

- [x] **M5.1 object picking — touch / sit / pay** (Dec 3, 2026):
  `ObjectPicker` — ray/sphere hit, hover + press / release / click
  (touch + select) / context (squeeze + click → object menu) /
  deselect, `update_no_ray` never invents a click; harness 710
  checks, 0 failures — see docs/M5-PICK.md. Sit / pay execution
  waits on the `lp_*` object-action surface in linkpoint-base
  (follow-up, not a blocker); the Filament leg drawing the
  highlight is Windows-gated.
- [x] **M5.2 inventory in VR** (Dec 4, 2026): browse folders /
  items from the mirror-window list into a VR panel, wear / attach,
  rez an object. Logic half: `InventoryBrowser` — inventory tree
  walk + navigation + wear state machine (harness 859 checks, 0
  failures) — see docs/M5-INVENTORY.md. Base-gated: no `lp_*`
  inventory surface exists in linkpoint-base yet.
- [x] **M5.3 avatar appearance / wearables** (Dec 4, 2026): baked
  appearance, attachments, outfit changes in VR. Logic half:
  `AvatarAppearance` — wearable slots (4 body parts + 11
  clothing, replace on wear) + outfit snapshots + bake-dirty
  flag (harness 998 checks, 0 failures) — see
  docs/M5-APPEARANCE.md. Base-gated: appearance surface does
  not exist in linkpoint-base yet.
- [x] **M5.4 build / edit prims in VR** (Dec 3, 2026): select a
  prim (M5.1), move / rotate / scale it with the Touch
  controllers. Logic half: prim transform gizmo math —
  `TransformGizmo` (world-axis handles + centre sphere, grab /
  drag / release, translate / rotate / scale with snapping,
  harness 790 checks, 0 failures) — see docs/M5-GIZMO.md.
  Base-gated: no `lp_*` object-update surface exists yet, so the
  edited transform is carried, not sent. Design question: which
  edit surface the VR panel shows (Joe's call when work reaches
  it, batched with the other open questions).
- [x] **M5.5 search / directory + landmarks** (Dec 4, 2026): find
  people, places, and events; teleport to a landmark. Logic half:
  `SearchDirectory` — ranked result list (name matches first,
  then description-only, name ascending, id breaks ties;
  case-insensitive; empty query refused; results are a snapshot
  until re-searched) + `LandmarkStore` — named landmarks with
  `teleport_target()` handing the rig the feet position
  (harness 935 checks, 0 failures) — see docs/M5-SEARCH.md.
  Base-gated: no `lp_*` search surface exists yet.
- [ ] **M5.6 voice chat transport**: speaking indicators already
  have the shell side (M4 roster); the audio path is a base/core
  question — carried over from M4, still open.
- [x] **M5.7 media on a prim / MOAP** (Dec 4, 2026): shared media surfaces in
  world. Logic half: `MediaSurface` — media URL + playback state per prim
  (play / pause / stop state machine, volume, seek with pinning, duration,
  loop wrap, end-of-media event; harness 1111 checks, 0 failures) — see
  docs/M5-MEDIA.md. Base-gated: no `lp_*` media surface exists yet.

## Not in M5

- Anything SteamVR-specific; Quest standalone (different model,
  different repo if Joe ever wants it — see SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows build and
  first run against a real `linkpoint_base.dll` stay Joe/hardware-
  gated.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live grid data.
