# M16 the app owns the leftovers the earlier queues named (Dec 5, 2026)

M15 finished the next layer of follow-ups. M16 finishes
the layer after that: the leftovers the earlier queues
explicitly deferred — the persistence one preference
still lacks, the panel whose clicks and the app's calls
cannot be wired at once, the custom phrases the fixed
table never held, and the three per-frame prunes the
frame loop still drives by hand. Full queue below, one
item per run, in order. Each item follows the same split
as M1–M15 — the harness-provable logic half lands here
first, the Filament / Win32 leg and any `lp_*` core
surface follow when their gates clear. The shell never
reimplements protocol: anything that needs the grid
waits on linkpoint-base.

## Queue (in order)

- [x] **M16.1 mic state persistence owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `MicStateStore*` and owns the M10.2 persistence
  follow-up — the wearer's mute + mode persisted across
  relaunches on the M6.2 store pattern
  (`mic_state.txt`: `muted=0|1`,
  `mode=open|push-to-talk`, malformed lines ignored,
  missing file means the open / unmuted defaults), the
  way the name-tag options persist (M11.2 / M15.2) —
  `startup()` applies the persisted muted + mode to
  the wired mic, and the app's `set_mic_muted` /
  `toggle_mic_muted` / `set_mic_mode` calls write
  through to the store on success, so the mirror
  window's mute button and mode switch never drive the
  mic by hand and the choice survives a relaunch the
  way the comfort settings do. The talk hold is never
  persisted — it is a live button, not a choice — and
  a stop never touches the store: the mute and the mode
  survive logout the way they survive a drop. See
  docs/M16-MIC-PERSISTENCE.md. Harness 8619 checks, 0
  failures (77 new). No audio capture; the
  transport stays a base/core question (M5.6).
- [x] **M16.2 name-tag panel wired to the store**
  (Dec 5, 2026): the follow-up the M15.2 doc left open
  — the M10.7 panel takes a `NameTagOptionsStore*`
  instead of a bare `NameTagOptions*`, so a panel click
  goes through the store's setters and persists
  write-through exactly like an app call, and the panel
  and the app agree because they share the one store's
  options instead of racing two copies of them. The
  bare-options constructor is gone on purpose: a bare
  pointer has no save path, so clicks through it
  mutated in memory and silently stopped persisting.
  See docs/M16-NAMETAG-PANEL.md. Harness 8649 checks, 0
  failures (30 new). The Filament leg drawing the tags
  stays Windows-gated.
- [x] **M16.3 custom canned phrases** (Dec 5, 2026):
  the follow-up the M10.3 doc left open — the phrase
  table is fixed in M10.3; a custom-phrase store (the
  M6.2 pattern for persistence) holds the wearer's own
  phrases, which the M10.3 panel merges with the fixed
  eight — added, renamed, and removed as app calls
  through the panel, persisted write-through, so a
  wearer's quick replies survive a relaunch the way the
  mic's mute does after M16.1. Sending a phrase to the
  grid still waits on the `lp_*` chat surface. The
  Filament leg drawing the panel stays Windows-gated;
  what the edit UI looks like is Joe's call when work
  reaches it. See docs/M16-CUSTOM-PHRASES.md. Harness
  8804 checks, 0 failures (155 new).
- [x] **M16.4 toast queue expiry owned by the app**
  (Dec 5, 2026): `tick()` ticks the wired M12.4
  notifier's toast queue once per frame, so an expired
  toast leaves the queue on a frame instead of waiting
  for the frame loop to remember to prune it by hand —
  the queue's own `tick()` already prunes, and the
  notifier already exposes the queue (`toasts()`); the
  app is the one caller that ticks every frame already.
  A refused queue tick never fails a frame, the way a
  refused notifier poll never does. Pure shell
  lifecycle on a subsystem that already exists. See
  docs/M16-TOAST-EXPIRY.md. Harness 8840 checks, 0
  failures (36 new).
- [x] **M16.5 chat log retention prune owned by the
  app** (Dec 5, 2026): `tick()` prunes the wired
  M12.4 notifier's chat log once per frame, so the M4
  retention window (300 s) actually runs — the poll
  ran first, so a line pruned on this frame was already
  drained, and the missed-messages latch now fires on
  a retention drop the way it already did on the cap.
  A refused prune never fails a frame. See
  docs/M16-CHAT-LOG-PRUNE.md. Harness 8880 checks, 0
  failures (40 new).
- [x] **M16.6 roster staleness prune owned by the
  app** (Dec 5, 2026): `tick()` prunes the wired M4
  roster once per frame (`prune_stale`), so a stale
  avatar leaves the roster — and the radar, the
  friends panel, the voice meter, and the name tags
  that read it — on a frame instead of waiting for
  the frame loop to remember it by hand. The radar
  doc already names this as the app's job. The app
  takes an optional trailing `SocialRoster*` — the
  roster is a readout view, not a panel, so it is not
  in `VrAppPanels` and there is no fill rule yet;
  whether it fills from the first wired panel that
  holds one is the item's own landing decision, the
  way M15.2's queue text named a bare
  `NameTagOptions*` and the landing corrected it to
  the store. The landing decision: it fills, in
  `VrAppPanels` order — friends, then mute, then the
  scope selector, then the avatar details panel, with
  the trailing argument winning over every panel; a
  panel with a null roster fills nothing. The meter's
  roster never fills (it is `const`), and neither
  does the radar's, the resumer's, or the status's:
  none of them is a panel the app registers. A
  refused prune never fails a frame. Pure shell
  lifecycle on a subsystem that already exists. See
  docs/M16-ROSTER-PRUNE.md. Harness 8952 checks, 0
  failures (72 new). **The M16 queue is now
  complete.**

## Not in M16

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M16 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.
- No panel `refresh()` runs in `tick()` — the M15
  mute-panel doc names that as the leg's job, not the
  app's: the leg wires the refresh when the panels are
  drawn. The radar's own per-frame `refresh()` stays
  out for the same reason — and it needs the rig's head
  pose, which the app does not own yet (a rig-wiring
  follow-up, not this queue). **Closed by M17.1 — the
  app now owns the refresh, see docs/M17-RADAR-REFRESH.md.**

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
