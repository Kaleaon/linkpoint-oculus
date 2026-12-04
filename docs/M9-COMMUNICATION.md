# M9 in-VR communication & social polish (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity,
M6 landed comfort, settings, and session polish, M7 landed
session continuity and integration, M8 landed in-VR
awareness and navigation. M9 is the communication pass:
the pieces M4 (social + chat), M6 (keyboard), and M8
(friends panel, radar, toasts) already exist — M9 wires
them together so the wearer can actually talk to people
from inside the headset. Each item follows the same split
as M1–M8 — the harness-provable logic half lands here
first, the Filament / Win32 leg and any `lp_*` core
surface follow when their gates clear. The shell never
reimplements protocol: anything that needs the grid waits
on linkpoint-base.

## Queue (in order)

- [x] **M9.1 in-VR chat panel** (Dec 4, 2026): `ChatPanel` —
  the M4 chat log as rows on the M7.1 panel pattern (one
  row per recent message, oldest first, labels truncated
  to 80 characters), a Type row that asks the app to open
  the M6 keyboard, a Close row; opening the panel marks
  the log read so the unread badge clears; message rows
  are read-only — see docs/M9-CHAT-PANEL.md. Pure shell
  presentation on the M4 log + M6 keyboard; sending chat
  to the grid waits on the `lp_*` chat surface. The
  Filament leg drawing the panel is Windows-gated.
- [x] **M9.2 avatar details panel** (Dec 4, 2026):
  `AvatarDetailsPanel` — clicking a friends-panel row opens
  a details panel for that avatar (display name, distance,
  speaking state, local mute toggle) on the M7.1 pattern —
  see docs/M9-AVATAR-DETAILS.md. Pure shell presentation on
  the M4 roster; the mute toggle is the roster's local mute
  set. The panel survives the avatar leaving (the name row
  keeps the stored name, the live rows read "—", the mute
  toggle still works).
- [x] **M9.3 mute / block panel** (Dec 4, 2026): `MutePanel` —
  the local mute set as clickable rows (unmute per avatar,
  unmute-all, Close) on the M7.1 pattern — see
  docs/M9-MUTE-PANEL.md. Pure shell state on the M4 roster
  (plus a `muted_ids()` enumerator on the roster); the mute
  survives the avatar leaving (shown by id + " (left)");
  grid-side block/mute waits on the `lp_*` presence
  surface. The Filament leg drawing the panel is
  Windows-gated.
- [x] **M9.4 gestures / emotes** (Dec 4, 2026): `GesturePlayer` —
  wave, nod, point, shrug, bow, clap, laugh, dance as a local
  gesture state machine (start / stop / tick over an absolute
  clock, one-shot gestures finishing after their default
  duration, looping gestures playing until stopped, a start
  replacing the playing gesture with the old one stopped
  first) — see docs/M9-GESTURES.md. Pure shell state;
  sending a gesture to the grid waits on the core animation
  path. The Filament leg drawing the avatar doing the
  gesture is Windows-gated; there is no picker panel yet.
- [x] **M9.5 typing indicator** (Dec 4, 2026): `TypingIndicator` —
  the wearer's local typing state (typing / idle, from the
  keyboard draft — non-empty draft + a recent keystroke,
  5 s idle window) and the per-avatar typing records the
  roster will carry once the core reports them (10 s
  expiry, cap, kTypingStarted / kTypingStopped /
  kTypingExpired), with the one-line readout ("You are
  typing…", "Alice and Bob are typing…") — see
  docs/M9-TYPING.md. Display logic only; the remote feed
  waits on the `lp_*` typing surface in linkpoint-base.
  The Filament leg drawing the indicator is
  Windows-gated.
- [x] **M9.6 chat scope selector** (Dec 4, 2026): `ChatScopeSelector` —
  nearby / whisper / shout as a panel on the M7.1 pattern (the scope the
  next message goes to, the whisper target from the roster in
  ground-plane nearest order, `ready_to_send()` false for Whisper with
  no listed target, the target surviving a leave with " (left)" in the
  summary) — see docs/M9-CHAT-SCOPE.md. Logic half only; sending with
  a scope waits on the `lp_*` chat surface.
- [x] **M9.7 voice level meter** (Dec 4, 2026): `VoiceLevelMeter` —
  the roster's speaking levels as a readout (who is loud, who is
  quiet, a per-avatar level bar, the wearer's own mic level) —
  see docs/M9-VOICE-LEVELS.md. Display logic only; the levels
  themselves wait on the `lp_*` voice surface. **The M9 queue
  is now complete.**

## Not in M9

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M9 either; it moves when the core does.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
