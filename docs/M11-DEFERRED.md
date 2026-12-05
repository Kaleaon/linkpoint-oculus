# M11 deferred wiring & persistence (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity,
M6 landed comfort, settings, and session polish, M7 landed
session continuity and integration, M8 landed in-VR
awareness and navigation, M9 landed in-VR communication,
and M10 landed interaction polish. M11 is the queue of
follow-ups those queues explicitly deferred: the wiring
between pieces that already exist, and the persistence the
polish pass named but did not land. Each item follows the
same split as M1–M10 — the harness-provable logic half
lands here first, the Filament / Win32 leg and any `lp_*`
core surface follow when their gates clear. The shell never
reimplements protocol: anything that needs the grid waits
on linkpoint-base.

## Queue (in order)

- [ ] **M11.1 input routing** (Dec 4, 2026):
  `SqueezeTriggerRouter` — the answer to the open wiring
  question carried in docs/M10-HELP.md: squeeze + trigger
  is both the M3 teleport gesture and the M5.1 object-menu
  gesture, and the app must decide by aim target (object
  -> menu, UI panel -> click, empty -> teleport), with the
  target latched at the squeeze press — see
  docs/M11-INPUT-ROUTING.md. Pure shell routing on state
  the seams already produce; the teleport / menu / click
  it names are executed by the subsystems that already own
  them. The Filament leg feeding the real aim ray is
  Windows-gated.
- [x] **M11.2 name-tag options persistence** (Dec 4, 2026):
  the M10.7 options saved across runs on the M6.2 store
  pattern (`nametag_options.txt`, exact `key=value` lines,
  malformed lines ignored, missing file means defaults,
  setters gate every value, write-through on success) —
  see docs/M11-NAMETAG-PERSISTENCE.md. Pure shell
  preferences, no `lp_*` surface involved.
- [x] **M11.3 play-time session wiring** (Dec 4, 2026):
  the M8.6 follow-up — a session object that loads the
  persisted total from the store at start, runs the clock,
  and writes the session's elapsed time back at stop, so the
  total actually accumulates across sessions instead of the
  store and the clock sitting unwired — see
  docs/M11-PLAY-TIME-SESSION.md. Pure shell timekeeping on
  the app's clock; no grid traffic.
- [x] **M11.4 chat panel search row + keyboard wiring** (Dec 4, 2026):
  the M10.5 follow-up — a Search row on the M9.1 chat
  panel that opens the M6 keyboard, the typed query
  feeding the M10.5 filter, the filtered rows replacing
  the panel rows while the filter is live — see
  docs/M11-CHAT-SEARCH.md. Pure shell presentation on
  the M4 log + M6 keyboard; sending chat waits on the
  `lp_*` chat surface. The Filament leg drawing the
  panel is Windows-gated.
- [x] **M11.5 panel manager** (Dec 4, 2026): one open panel
  at a time — opening a panel closes the one already open,
  Close closes it, and the app holds which panel (if any)
  is open as state instead of each panel tracking it alone
  — see docs/M11-PANEL-MANAGER.md. Pure shell state on the
  panels that already exist. LogoutFlow (mode at open time)
  and ObjectContextMenu (opens for an object) stay outside
  the manager by design.
- [x] **M11.6 mirror status voice line** (Dec 4, 2026): the M7.3
  block gains a voice line — mic state (M10.2) + chat scope
  (M9.6) + speaking count (M4 roster) — from data the shell
  already holds, as the block's sixth line ("voice: live (open
  mic) | nearby (20 m) | 2 speaking", "voice: no data" when
  none of the three is wired) — see docs/M11-VOICE-LINE.md.
  Pure shell presentation; the Win32 leg painting the block is
  Windows-gated.
- [x] **M11.7 teleport panel history rows** (Dec 4, 2026): the M7.5
  panel gains Back / Forward rows from the M8.4 history,
  so the wearer can step back through visited positions
  from the panel instead of only from the history object.
  Home / landmark teleports record their departure; Back /
  Forward step the history with their own event kinds and
  are never recorded — see
  docs/M11-TELEPORT-HISTORY.md. The rig move stays local
  only until the core agent-update path exists; the Filament
  leg drawing the panel is Windows-gated. **The M11 queue is
  now complete.**

## Not in M11

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M11 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
