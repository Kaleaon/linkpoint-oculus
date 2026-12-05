# M15 the app owns the session-adjacent state (Dec 5, 2026)

M14 finished the follow-ups the earlier queues named and
did not land. M15 finishes the next layer of them: the
session-adjacent state the app still does not drive and
main.cpp (or the Win32 leg) still would have to join by
hand — the readouts and panels whose state the app already
touches on the way through a session, one per item. Each
item follows the same split as M1–M14 — the
harness-provable logic half lands here first, the
Filament / Win32 leg and any `lp_*` core surface follow
when their gates clear. The shell never reimplements
protocol: anything that needs the grid waits on
linkpoint-base.

## Queue (in order)

- [x] **M15.1 typing indicator owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `TypingIndicator*` and owns the M9.5 indicator — the
  wearer's own typing state fed from the wired
  keyboard's draft after every keystroke and after a
  submit / dismiss, and the remote typers marked and
  cleared as app calls, so the mirror window and the
  in-headset readout read one `typing_line()` from the
  app instead of driving the indicator by hand; `tick()`
  prunes the indicator once per frame, so a remote typer
  who stopped typing expires on a frame and the expiry is
  forwarded as the app's own `kTypingExpired` event, at
  the exact expiry time; a stop clears the indicator
  silently, so no typer survives into the next session —
  see docs/M15-TYPING.md. Pure shell lifecycle on a
  subsystem that already exists. The Win32 leg feeding
  the local keystroke after each keyboard press and the
  remote feed from the roster's reports are
  Windows-gated; the core typing feed waits on the
  `lp_*` typing surface.
- [x] **M15.2 name-tag options owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `NameTagOptionsStore*` and owns the M10.7 options
  through it — show / hide, the distance cutoff, and the
  speaking highlight as app calls, persisted
  write-through on every change, so the wearer's tag
  choices survive a relaunch the way the comfort settings
  do; the queue text named a bare `NameTagOptions*`, but
  only the store's setters save, so the app takes the
  store (see docs/M15-NAMETAG.md). The options are
  process state, not session state — the tags are read
  before login and after logout — so the calls do not
  require a session running, the way the mic calls do
  not, and a stop never touches them. Harness 8259
  checks, 0 failures (89 new). The Filament leg drawing
  the tags is Windows-gated; wiring the panel to the
  store's options is the leg's follow-up.
- [x] **M15.3 canned phrases owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `CannedPhrasesPanel*` (the panel already registers
  through `VrAppPanels`) and owns the M10.3 phrases —
  send a phrase straight to the M4 log as a local echo,
  or drop it into the M6 keyboard draft, as app calls,
  so the mirror window's quick replies and any Touch
  shortcut never drive the panel by hand; the panel's
  rows still drive it directly on a click, the way the
  gesture picker's rows still start the player. The
  target switch (draft vs send-direct) is an app call
  too. Harness 8352 checks, 0 failures (93 new) — see
  docs/M15-CANNED-PHRASES.md. Sending a phrase to the
  grid still waits on the `lp_*` chat surface in
  linkpoint-base.
- [x] **M15.4 mute panel owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `MutePanel*` (filled from `VrAppPanels.mute` when no
  trailing panel is given) and owns the M9.3 panel —
  unmute one avatar by id and unmute-all as app calls, so
  the mirror window's mute list and any Touch shortcut
  never drive the panel by hand; the panel's rows still
  unmute directly on a click, the way the gesture
  picker's rows still start the player. The unmutes are
  direct actions on the panel, not row clicks — they work
  whether or not the panel is visible, and they cover
  avatars past the display cap, who have no row to click
  (the click path shares the same core). The calls need
  no session running — the mute set is local state that
  survives a drop and a reconnect — and move no clock,
  and a stop never touches them. Harness 8412 checks, 0
  failures (60 new) — see docs/M15-MUTE-PANEL.md. Grid-side
  block / mute still waits on the `lp_*` presence surface
  in linkpoint-base.
- [x] **M15.5 voice level meter owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `VoiceLevelMeter*` and owns the M9.7 meter — the
  wearer's own mic level fed as an app call, so the
  frame loop feeds the level once per frame instead of
  driving the meter by hand, and the live levels read
  as one app call for the mirror window and the
  in-headset readout. The meter's own liveness windows
  are unchanged — a level reads live for 2 s and then
  goes quiet — and the app never invents a level: the
  feed carries the mic's measured level, and a missing
  feed reads as silence. Harness 8490 checks, 0
  failures (78 new) — see docs/M15-VOICE-LEVELS.md.
  The levels themselves still wait on the `lp_*` voice
  surface in linkpoint-base.
- [x] **M15.6 diagnostics auto-send owned by the app**
  (Dec 5, 2026): `VrApp` takes an optional trailing
  `DiagnosticsPrefs*` and owns the M1 auto-send toggle
  — the toggle as an app call, applied to the reporter
  at startup before the crash marker is restored, and
  persisted write-through on every change, so the
  mirror window's auto-send checkbox and the app agree
  on one value and the choice survives a relaunch. The
  queue text named only the prefs, but the toggle has
  two halves — the persisted choice and the live
  reporter flag — and the app call must move both in
  one call, so the app also takes an optional trailing
  `DiagnosticsReporter*` (see
  docs/M15-DIAGNOSTICS-AUTO-SEND.md). The toggle is
  process state, not session state, so the call does
  not require a session running. The transport still
  waits on the ingest endpoint; the Win32 leg wiring
  the mirror window's checkbox to the app call is the
  next chunk. Harness 8542 checks, 0 failures (52 new).
  **The M15 queue is now complete.**

## Not in M15

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M15 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
