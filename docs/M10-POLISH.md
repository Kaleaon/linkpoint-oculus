# M10 in-VR interaction polish (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity,
M6 landed comfort, settings, and session polish, M7 landed
session continuity and integration, M8 landed in-VR
awareness and navigation, M9 landed in-VR communication.
M10 is the polish pass on the interactions themselves: the
follow-ups the earlier queues explicitly deferred, and the
small pieces that make the headset usable for a whole
session without reaching for the desktop. Each item follows
the same split as M1–M9 — the harness-provable logic half
lands here first, the Filament / Win32 leg and any `lp_*`
core surface follow when their gates clear. The shell never
reimplements protocol: anything that needs the grid waits
on linkpoint-base.

## Queue (in order)

- [x] **M10.1 gesture picker panel** (Dec 4, 2026):
  `GesturePickerPanel` — the M9.4 GesturePlayer as rows on
  the M7.1 panel pattern (one row per gesture, Stop, Close),
  so the wearer can pick an emote from inside the headset —
  see docs/M10-GESTURE-PICKER.md. Pure shell presentation on
  the M9.4 player; sending a gesture to the grid waits on the
  `lp_*` animation surface. The Filament leg drawing the
  panel is Windows-gated.
- [x] **M10.2 push-to-talk / mic mute** (Dec 4, 2026):
  `MicState` — the local half of voice chat: a mic mute
  toggle and a push-to-talk hold state (mute wins over
  hold, the state survives a session drop), as the shell
  state the M5.6 transport will read once it exists — see
  docs/M10-MIC.md. No audio capture here; transport stays
  a base/core question.
- [x] **M10.3 canned chat phrases** (Dec 4, 2026):
  `CannedPhrasesPanel` — eight fixed quick replies
  ("Hello!", "Follow me", "Thank you", "BRB", "LOL", "Yes",
  "No", "Goodbye!") on the M7.1 panel pattern, a click
  dropping the phrase into the M6 keyboard draft (with a
  space separator, via the new `VrKeyboard::insert_text()`)
  or posting it straight to the M4 log as a local echo,
  the target switchable — see docs/M10-CANNED-PHRASES.md.
  Sending to the grid waits on the `lp_*` chat surface.
  The Filament leg drawing the panel is Windows-gated.
- [x] **M10.4 in-VR help / controls reference panel** (Dec 4, 2026):
  `HelpPanel` — a read-only panel on the M7.1 pattern
  listing the Touch bindings the seams already implement
  (left stick move, right stick snap / smooth turn from the
  live M6 comfort settings, squeeze + trigger teleport,
  trigger click / select, squeeze + trigger on an object
  for the object menu), binding-row clicks as no-ops, Close
  hiding the panel — see docs/M10-HELP.md. Pure shell
  presentation; the Filament leg drawing the panel is
  Windows-gated. Open wiring question carried in the doc:
  squeeze + trigger is both the teleport gesture (M3) and
  the object-context gesture (M5.1), and the app routing
  must decide by aim target.
- [x] **M10.5 chat log search / filter** (Dec 4, 2026):
  `ChatLogFilter` — filter the M4 chat log by text
  (case-insensitive substring over sender + text, newest
  first, the unread badge unaffected by the filter), logic
  half only — see docs/M10-CHAT-FILTER.md. Pure shell
  presentation on the M4 log; sending chat waits on the
  `lp_*` chat surface. The Filament leg drawing the
  filtered rows and the Search row + M6 keyboard wiring on
  the chat panel are Windows-gated / not yet designed.
- [x] **M10.6 session summary** (Dec 4, 2026):
  `SessionSummary` — end-of-session stats assembled from
  the subsystems that already exist (play time from M8.6,
  messages sent / received from M4, gestures played from
  M9.4, teleports from M8.4), one block for the mirror
  window at logout — see docs/M10-SESSION-SUMMARY.md. The
  counts are kept as the app forwards the events (a live
  read would undercount: the M4 log caps and prunes, the
  gesture player holds only the playing gesture, the
  teleport history is a capped back-stack); history
  navigation is never counted as a teleport. Pure shell
  state; the Win32 leg painting the block at logout is
  Windows-gated.
- [x] **M10.7 name-tag display options** (Dec 4, 2026):
  `NameTagOptions` + `NameTagPanel` — shell preferences
  on the M4 roster (show / hide name tags, the distance
  cutoff, the speaking highlight), wired to the M7.1
  settings panel pattern — see docs/M10-NAMETAG.md. The
  options' cutoff replaces the roster config's via the new
  `SocialRoster::nametag_visible_at()`; the panel is its
  own four-row panel on the M7.1 pattern, not four more
  rows on the settings panel (whose seven-row contract is
  landed). Pure shell presentation on the M4 roster; the
  Filament leg drawing the tags is Windows-gated.
  Persistence is a follow-up (the M6.2 pattern). **The
  M10 queue is now complete.**

## Not in M10

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M10 either; it moves when the core does.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
