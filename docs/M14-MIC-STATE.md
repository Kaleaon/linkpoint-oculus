# M14.4 mic state owned by the app (Dec 5, 2026)

## What it is

`VrApp` takes an optional trailing `MicState*` and owns
the M10.2 mic: `set_mic_muted()` / `toggle_mic_muted()`,
`set_mic_mode()`, and `set_mic_talk_held()` are app
calls, and the mic's own events are forwarded as the
app's (`kMicMuted` / `kMicUnmuted` / `kMicTalkStarted` /
`kMicTalkStopped` / `kMicModeChanged`, in the mic's own
order — the action first, then the live change it
caused). It closes the follow-up the M14 queue left
open: main.cpp stops driving the mic by hand, and the
M11.6 voice line reads state the app itself keeps
current (the line is assembled from the same mic, and
the app's per-tick cached block refresh already carries
it to the mirror window).

## Why the mic calls do not need a session

Every other app call that touches a subsystem requires
a session running — the keyboard openings, the details
open, the search clear. The mic is the exception, and
it is deliberate: the M10.2 doc owns the mic to the
app for the whole process, not to the session. A drop
and a reconnect never touch it, there is no reset, and
the mute and the mode are the wearer's choices, not
session state. So the wearer mutes before login, the
frame loop feeds the talk button from launch, and the
mute survives logout — a mic call before the first
start or after a stop succeeds exactly like one
mid-session. The calls are not clock calls either: the
mic keeps no time, so they take no `now_s` and never
move the app's clock floor — the talk-button feed rides
the frame loop's `tick()`, which already validates the
clock.

## Rules

- A successful call clears `events()` first and then
  forwards the mic's events, so `events()` always reads
  as "what this call did" — the `start_session` /
  `tick` pattern, not the `clear_chat_search` pattern
  (which emits no app event and leaves `events()`
  alone). A no-op success (muting an already-muted mic,
  setting the current mode, feeding the same hold twice,
  feeding a hold in open mode) emits no events. A
  refused call leaves the mic untouched, sets
  `last_error` from the mic, and leaves `events()`
  empty.
- Refusals: an invalid app, or no mic wired. The mic
  itself is always valid — it keeps no clock and no
  pointers — so a wired mic never makes an invalid app.
  An invalid mode refuses with the mode untouched.
- A mode switch clears the talk hold, the way the mic
  itself does: a held button never leaks into the new
  mode, and switching back to push-to-talk never
  transmits on a stale hold.
- Muting while the talk button is held silences the mic
  and remembers the hold: unmuting while still holding
  starts transmitting again immediately, with no fresh
  press — the mic's own rule, forwarded unchanged.
- A stop never touches the mic: the mute and the mode
  the wearer chose survive logout, and a hold left over
  from a button still down at logout is corrected by
  the first feed of the next session — the hold is only
  ever set by the live button feed, never invented by
  the app. A start never touches it either.
- The mic's `is_live()` is what the M5.6 transport
  will read when the core grows one; nothing here
  changes it. `mic()` exposes the wired mic for the
  Win32 leg to read `is_live()` / `summary_line()`.

## What it does not do

- It does not capture audio and does not transport
  voice: the M5.6 transport stays a base/core question.
- It does not change the mic, the mirror status voice
  line, or the session lifecycle: the mute, the mode,
  and the hold are all M10.2's, unchanged, and the
  voice line still reads them through the `MirrorStatus`
  pointer it already holds.
- It does not touch the Win32 leg: the leg reading the
  Touch talk button each frame and feeding
  `set_mic_talk_held()`, and the leg binding the mute
  toggle to a button or a mirror-window control, are
  still Windows-gated. No `lp_*` surface is involved.

## Verification

Harness section `appmic` in
`tools/probe_harness.cpp`: the mute toggle case (live
open mic mutes to `[kMicMuted, kMicTalkStopped]` and
unmutes to `[kMicUnmuted, kMicTalkStarted]`, a repeated
mute is a no-op success with no events, no clock move);
the mode switch case (open -> push-to-talk stops a live
mic, the talk feed starts it, push-to-talk -> open
starts it again, an invalid mode refuses with the mode
untouched); the open-mode feed case (feeding a hold in
open mode records nothing and emits no app event); the
mute-while-held case (the hold survives the mute and
resumes on unmute); the no-session case (mute, mode,
and the talk feed work before the first start and after
logout, and neither start nor stop touches the mic);
refusals (no mic wired — all four calls refuse with an
error and no events; an invalid app — all three probed
calls refuse with the mic untouched). The harness
caught no implementation bug this run; two of my own
test bugs were fixed before landing (the open-mode
feed case and the no-mic refusal case both asserted
the start's `kSessionStarted` was still in the app's
events, but the mic calls clear `events()` first — the
implementation was right). Harness total rises from
7750 to 7845 checks (95 new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
