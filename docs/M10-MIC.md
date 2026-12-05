# M10.2 push-to-talk / mic mute (Dec 4, 2026)

The local half of voice chat: `MicState`
(`include/linkpoint_oculus/xr_mic.h` +
`src/xr_mic.cpp`) — the wearer's mic mute toggle and the
push-to-talk hold state, as the shell state the M5.6
transport will read once it exists. There is no audio
capture here and no voice transport: the module only
answers `is_live()` — "is the mic live right now" — so
the transport (when the core grows one) never has to
reason about mute, mode, or the talk button.

## The state

- **Modes** — `kOpen`: the mic is live whenever it is not
  muted. `kPushToTalk`: the mic is live only while the
  talk button is held. The default is `kOpen`.
- **Mute wins over hold** — muting while the talk button
  is held silences the mic, and the hold itself is
  remembered: unmuting while still holding starts
  transmitting again immediately, with no fresh press.
  Muting never clears the hold; only a release does.
- **Mode changes clear the hold** — a held button in
  push-to-talk mode must not leak into open mode, and
  switching back to push-to-talk must not transmit on a
  stale hold the wearer is no longer pressing.
- **Events** — every mutating call clears `events()` first
  and then pushes that call's events, so `events()` always
  reads as "what this call did" (the GesturePlayer
  pattern). The action event comes first, then the
  live-change it causes: muting a live mic emits `kMuted`
  then `kTalkStopped`; unmuting into a live mic emits
  `kUnmuted` then `kTalkStarted`; a mode change that flips
  the live state emits `kModeChanged` then `kTalkStarted` /
  `kTalkStopped`. A call that changes nothing (muting an
  already-muted mic, pressing talk in open mode, releasing
  a talk button that is not held, setting the current mode)
  is a no-op success with no events.
- **Session drops** — the `MicState` is owned by the app
  for the whole process, not by the session: a drop and a
  reconnect (M7.2) never touch it, so the mute and the
  mode the wearer chose survive the drop. There is no
  `reset()` and nothing in the resumer calls one — mute
  and mode are the wearer's choices, not session state.
  The state is persisted to disk by the MicStateStore
  (M16.1, on the M6.2 store pattern) — an app restart
  comes back on the wearer's last mute + mode, applied
  by the app at startup; the talk hold is never
  persisted, it is a live button.
- **No clock** — the hold is edge-driven: the app reads
  the Touch button state each frame and feeds it with
  `set_talk_held()`, and repeated calls with the same
  value are no-ops. Nothing here is timed, so there is no
  `now_s` and no backwards-clock refusal.
- **Refusals** — the only refusal is an invalid mode
  (`set_mode()` with anything that is not `kOpen` or
  `kPushToTalk`): the state is left untouched and
  `last_error` is `"invalid mic mode"`. Queries never set
  an error.
- **Mirror window** — `summary_line()` is the one-line
  readout: `"Mic: live (open mic)"` / `"Mic: muted"` /
  `"Mic: live (push-to-talk)"` / `"Mic: push-to-talk (not
  talking)"`. Muted wins over the mode in the line, the
  way it wins over the hold in `is_live()`.

## What is NOT here

- Audio capture, the voice transport, and any `lp_*` voice
  surface in linkpoint-base — the transport that will read
  `is_live()` waits on it (follow-up, not a blocker); the
  shell invents no voice protocol. Voice transport (M5.6)
  stays a base/core question.
- The Win32 / Filament leg that binds the talk button and
  draws the mic indicator — Windows-gated. Where the
  indicator floats is Joe's call.
- Persistence across app restarts landed as M16.1 (see
  docs/M16-MIC-PERSISTENCE.md) — the MicStateStore +
  the app's write-through sets.

## Verification

Harness section "M10.2 push-to-talk / mic mute" in
`tools/probe_harness.cpp`: defaults (open, unmuted, live),
mute / unmute with the live flip and event order, mute
wins over hold with the hold remembered across the
toggle, press / release in push-to-talk mode, press in
open mode as a no-op, `set_talk_held()` idempotence, mode
switches clearing the hold and flipping live, the invalid
mode refusal, `summary_line()` in all four states,
`mic_mode_name()` / `event_name()`.

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and a
real voice feed.
