# M16.1 mic state persistence owned by the app (Dec 5, 2026)

`VrApp` owns the M10.2 mic persistence
(`include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`,
`include/linkpoint_oculus/xr_mic_store.h` +
`src/xr_mic_store.cpp`): the wearer's mute + mode
survive a relaunch, on the M6.2 store pattern the
comfort settings and the name-tag options already use.
This closes the follow-up the M10.2 doc left open —
an app restart used to come back open and unmuted.

## The store

- **`MicStateStore`** — the persisted half of the mic
  state, in `mic_state.txt` (`%LOCALAPPDATA%\Linkpoint`
  on Windows, `~/.local/share/linkpoint` on the Linux
  console build — the same parent as the comfort
  settings file). Two lines, in fixed order on save:
  `muted=0|1`, `mode=open|push-to-talk` — the mode as
  the word, not a number, so the file reads like the
  choice it holds. A missing file starts on the M10.2
  defaults (open, unmuted — not an error). Malformed
  lines and unknown keys are ignored; a bad value leaves
  that one setting alone and never touches the other; a
  later valid line wins, a later invalid line does not
  clobber the earlier valid one. Every value goes
  through the MicState setters' own gates — the mode
  setter refuses anything that is not `kOpen` or
  `kPushToTalk` — so the file can never smuggle in a
  value the setters would refuse. Write-through on
  every successful set. The talk hold is never
  persisted: it is a live button, not a choice.

## The app calls

- **The mic sets persist** — `set_mic_muted()` /
  `toggle_mic_muted()` / `set_mic_mode()` write the new
  choice through to the wired store on success, so the
  mirror window's mute button and mode switch never
  drive the mic by hand and the choice survives a
  relaunch the way the comfort settings do. A no-op set
  (the mute already held) still saves — the write is
  idempotent. With no store wired the calls run exactly
  as before and nothing persists; with a store wired but
  no mic, the calls still refuse — the mic is the live
  half, the store only the persisted half. The sets need
  no session running and move no clock, the way the mic
  calls never did, and the mic's events still forward
  (a mute of a live mic forwards `kMicMuted` then
  `kMicTalkStopped`, the action first, then the live
  change).
- **`set_mic_talk_held()` never persists** — the hold is
  a live button, so no store call rides the feed.
- **`startup()` applies the persisted state** — when a
  store and a mic are both wired, the stored muted +
  mode are applied to the mic on the success path
  (after the gate decision, beside the M15.6 diagnostics
  application), so a relaunch comes back on the
  wearer's last choices instead of open and unmuted.
  The mode goes first, then the mute; the hold is false
  at startup anyway. Silent — the mic's own events
  carry the change, no app event is forwarded. With
  either half unwired there is nothing to apply.

## Wiring

The app takes one optional trailing argument: a
`MicStateStore*` (24th, after the diagnostics
reporter). The store is always valid — it keeps no
invalid state and its mode setter gates the value —
so a wired store never makes an invalid app, the way
a wired diagnostics prefs never does. It is not in
`VrAppPanels`: it is not a panel, and there is no fill
rule — the caller hands it as the trailing argument,
the way the prefs is handed (M15.6). The queue text
named only the store, because the live half (the
`MicState`) is already wired from M14.4.

## What is NOT here

- Audio capture, the voice transport, and any `lp_*`
  voice surface in linkpoint-base — the transport that
  will read `is_live()` still waits on it (M5.6); the
  shell invents no voice protocol.
- The Win32 leg wiring the mirror window's mute button
  and mode switch to the app calls — the buttons still
  drive the mic directly today, the same two calls the
  app calls now make, so the two paths agree; the leg's
  switch to the app calls is the next chunk
  (Windows-gated).
- Any change to the mic itself — the modes, the
  mute-wins-over-hold rule, and the event order are
  untouched.

## Verification

Harness section "M16.1 mic state persistence owned by
the app" in `tools/probe_harness.cpp`: the store case
(missing file starts open + unmuted, the setters
persist write-through in the fixed line order, a fresh
store over the same file reads the choice back), the
malformed case (bad values and unknown keys ignored,
later valid wins, an invalid mode refused with the file
untouched), the in-memory case (no path, no file, sets
still run), the wired case (the app's sets write
through to the store and the file, the mute still
forwards action + live change, the sets move no clock
and need no session, in-session and post-stop sets run,
the stop leaves the store alone), the startup case
(a file holding muted + push-to-talk mutes an open
mic, a file holding open + unmuted unmutes a muted
mic, the application emits no app event), the hold
case (pressing talk leaves the file exactly as the
last mute / mode set left it), the relaunch case (one
app mutes and switches mode, a second app on a fresh
mic over the same file comes back muted and
push-to-talk after startup), the mic-only case (sets
run, no file appears), the store-only case (sets
refuse, the store untouched, startup applies nothing),
and the invalid-app case.

Harness 8619 checks, 0 failures (77 new).

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and
a real mute button.
