# M17 the app owns the last joins the earlier queues named (Dec 5, 2026)

M16 finished the layer after M15. M17 finishes the
layer after that: the leftovers the earlier queues
explicitly deferred — the radar refresh the rig-wiring
follow-up left open, the toast decision the chat-toast
poll left open, the three summary watches the session
summary left open, and the mute toggle the friends
panel deferred. Full queue below, one item per run, in
order. Each item follows the same split as M1–M16 — the
harness-provable logic half lands here first, the
Filament / Win32 leg and any `lp_*` core surface follow
when their gates clear. The shell never reimplements
protocol: anything that needs the grid waits on
linkpoint-base.

## Queue (in order)

- [x] **M17.1 radar refresh owned by the app**
  (Dec 5, 2026): `tick()` refreshes the wired M8.2
  nearby radar once per frame, with the wired
  `AvatarRig`'s `head_pose()`, so the radar's contact
  list is the frame's own instead of waiting for the
  frame loop to refresh it by hand — the follow-up the
  M16 "Not in M16" section left open ("the radar's own
  per-frame `refresh()` stays out ... it needs the
  rig's head pose, which the app does not own yet (a
  rig-wiring follow-up, not this queue)"). The app
  takes optional trailing `AvatarRig*` + `NearbyRadar*`
  arguments; the rig fills from the first wired panel
  that holds one, in `VrAppPanels` order — teleport,
  then friends, then region, then the scope selector,
  then the avatar details panel — the trailing rig
  wins, and the radar never fills (it is a readout
  view, not a panel). The refresh runs after the
  roster prune, so a stale avatar the prune just
  dropped is already gone from the list on the same
  frame. A refused refresh never fails a frame, and
  the refresh emits no event. See
  docs/M17-RADAR-REFRESH.md. Harness 9019 checks, 0
  failures (67 new). The Filament leg drawing the
  radar ring stays Windows-gated.
- [x] **M17.2 toast suppression while the chat panel
  is open** (Dec 5, 2026): the follow-up decision the
  M13.5 doc left open — "Whether a toast fires while
  the chat panel is open is still the app's decision
  on the poll call". The decision is suppress: while
  the wired chat panel is visible, the wearer is
  already reading the chat, so a toast would duplicate
  it — the per-frame poll marks the new lines seen
  instead of posting them (the notifier's `resync()`
  is the shape it would take: seen without a toast),
  and the missed-messages latch never fires for a
  suppressed line, because the wearer read it in the
  panel. A toast already posted stays until its M16.4
  expiry; only new arrivals are suppressed. Sending
  chat to the grid still waits on the `lp_*` chat
  surface. See docs/M17-TOAST-SUPPRESSION.md.
  Harness 9116 checks, 0 failures (97 new).
- [x] **M17.3 session summary chat watch owned by the
  app** (Dec 5, 2026): the follow-up the M13.1 doc
  left open — "The app does not watch the chat log, the
  gesture player, or the teleport history: the caller
  that owns each event calls the matching note. Wiring
  those call sites into the frame loop is the next chunk
  (M13.5 owns the toast poll; the note call sites ride
  the same per-frame join)". `tick()` notes newly-seen
  log lines into the wired session summary — sent when
  `from_self`, received otherwise — riding the
  notifier's drain and the log's `messages()`, so the
  caller stops calling `note_message()` by hand. The
  watch keeps a stamp watermark of its own (the
  `posted_s` of the last line noted, plus the lines at
  that stamp already noted) — the queue text's
  `seen_count()` tail does not work, because `resync()`
  resets the count to the log's current size and the
  summary would stop counting entirely while the chat
  panel is open once the log has ever dropped a line;
  see docs/M17-SUMMARY-CHAT-WATCH.md for the trace. A
  cap / retention drop between ticks is the landing
  decision: a line dropped before any tick saw it is
  never counted (its `from_self` is unrecoverable —
  the missed latch is the record), a line dropped
  after being seen was already counted. The summary
  stays a mirror-window block, not a grid statistic.
  Harness 9273 checks, 0 failures (157 new).
- [x] **M17.4 session summary gesture watch owned by
  the app** (Dec 5, 2026): the second of the three
  M13.1 watches — `tick()` notes gestures into the
  wired summary from the player events it already
  forwards (M14.6), so the caller stops calling
  `note_gesture()` by hand. The player is the only
  gesture source the app drives, so the forwarded
  `kGestureStarted` events are the whole feed; a play
  that replaces a playing gesture notes the new one,
  the way the forward already carries the stop-then-
  start. The queue text's sketch does not work as
  written — a panel-driven start never reaches the
  app's forwarded events, and a pure tick-only watch
  would lose a play replaced before any tick saw it —
  so the watch has two halves: `play_gesture()` notes
  the play at call time, and `tick()` notes the
  panel-driven starts from the player's leftover
  events before the tick clears them; see
  docs/M17-SUMMARY-GESTURE-WATCH.md for the trace.
  A panel-driven play replaced by another panel-driven
  play before any tick saw it is never counted (the
  player keeps only the gesture playing now). Sending
  a gesture to the grid still waits on the `lp_*`
  animation surface. Harness 9357 checks, 0 failures
  (84 new).
- [x] **M17.5 session summary teleport watch owned by
  the app** (Dec 20, 2026): the third of the three
  M13.1 watches — `tick()` drains the wired teleport
  panel's events and notes a genuine teleport into
  the wired summary, so the caller stops calling
  `note_teleport()` by hand. `kTeleported` is noted;
  `kWentBack` / `kWentForward` are history navigation,
  never noted — the panel already tells them apart,
  "so the app can tell a history step from a fresh
  teleport" (M11.7). The watch consumes the buffer
  (new `TeleportPanel::clear_events()`), so every
  click counts exactly once, including a repeat
  teleport to the same landmark whose event is
  byte-identical to the last — a remember-the-last-
  event watch would undercount that repeat. Sending
  the move to the grid still waits on the core
  agent-update path. See
  docs/M17-SUMMARY-TELEPORT-WATCH.md. Harness 9427
  checks, 0 failures (70 new).
- [x] **M17.6 friends panel mute toggle** (Dec 20,
  2026): the decision the M8.3 doc deferred — "No
  mute toggle on the panel: the queue asked for the
  mute *state* in the label and click-to-face;
  toggling mute from the panel is a later decision,
  not smuggled in here". The decision is yes, with
  the queue text corrected the way M17.3/M17.4
  corrected theirs: the toggle is on the details
  panel the friends click opens (M13.2), not a
  u-zone split of the friends row — the click event
  carries the release u/v, not the press, so a zone
  split would mute or face by where the trigger was
  released. `VrApp::toggle_mute()` /
  `mute_avatar()` drive the details subject (the
  M15.4 pattern) and forward `kMuted` / `kUnmuted`
  as `kAvatarMuted` / `kAvatarUnmuted` (30 / 31),
  reusing the roster mute set the M9.3 panel owns.
  Grid-side block / mute still waits on the `lp_*`
  presence surface. See
  docs/M17-FRIENDS-MUTE-TOGGLE.md. Harness 9476
  checks, 0 failures (49 new). **The M17 queue is
  now complete.**

## Not in M17

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M17 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.
- No panel `refresh()` runs in `tick()` — the M15
  mute-panel doc names that as the leg's job, not the
  app's: the leg wires the refresh when the panels are
  drawn. The tight box bounds behind M5 picking stay
  base-gated on the prim shapes the base hands the
  shell.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
