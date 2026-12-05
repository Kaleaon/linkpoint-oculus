# M12 the app that owns the wiring (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity,
M6 landed comfort, settings, and session polish, M7 landed
session continuity and integration, M8 landed in-VR
awareness and navigation, M9 landed in-VR communication,
M10 landed interaction polish, and M11 wired the pieces
together two at a time. M12 is the queue that finishes that
job: the VrApp object that owns the session lifecycle and
the per-frame heartbeat, so main.cpp and the Win32 leg stop
driving five subsystems in the right order by hand and the
app itself knows what each frame did. Each item follows the
same split as M1–M11 — the harness-provable logic half
lands here first, the Filament / Win32 leg and any `lp_*`
core surface follow when their gates clear. The shell never
reimplements protocol: anything that needs the grid waits
on linkpoint-base.

## Queue (in order)

- [x] **M12.1 VrApp session lifecycle + per-frame tick**
  (Dec 4, 2026): `VrApp` — the app object: holds the
  play-time session, the idle tracker, and (optionally)
  the resumer, the panel manager, and the mirror status;
  `start_session()` / `stop_session()` in the M7.4
  teardown order (close the open panel, stop the
  play-time session, stop the resumer); `tick()` as the
  per-frame heartbeat (input notes activity, a quiet
  frame advances the idle timer, the resumer's retry
  schedule advances, away / returned forwarded as the
  app's events); `status_block()` reading the mirror
  block live — see docs/M12-APP-LIFECYCLE.md. Pure
  shell lifecycle on subsystems that already exist.
  The Win32 leg calling tick() once per frame and the
  frame-loop leg are Windows-gated.
- [x] **M12.2 per-frame input routing** (Dec 4, 2026):
  `FrameInput` — one tick joining the M3 input seam,
  the M11.1 router, the M3 laser-pointer UI, the M5.1
  picker, and the M3 rig: each frame the controller
  state becomes one router decision per hand (object
  menu / UI click / teleport), executed by the subsystem
  that already owns it, the seam's raw teleport fire
  masked to the router's decision, one teleport per
  frame — see docs/M12-INPUT-ROUTING.md. Pure shell
  routing on state the seams already produce; the
  Filament leg feeding the real aim ray is Windows-gated.
- [x] **M12.3 keyboard submit dispatch** (Dec 4, 2026):
  `KeyboardDispatch` — the app knows whether the M6
  keyboard is answering a chat draft (the M9.1 Type row)
  or a search query (the M11.4 Search row): one submit
  target per keyboard opening, the submitted text
  dispatched to the chat log or the chat filter, never
  both, never neither — see docs/M12-KEYBOARD-DISPATCH.md.
  Pure shell dispatch; sending chat waits on the `lp_*`
  chat surface.
- [x] **M12.4 new chat message → toast** (Dec 4, 2026):
  `ChatToastNotifier` — an incoming chat message (not the
  wearer's own echo) posts an M8.1 toast so the wearer sees
  it without a panel open — the M4 unread badge already
  counts it, this makes it visible. The toast text is the
  sender + message, truncated like the panel rows (the same
  80-character rule); seen tracking is anchored on the log's
  `posted_s` stamps with suffix matching, so a cap drop
  between polls neither re-toasts an old message nor
  swallows a new one at the same stamp; dropped-unseen
  messages latch `missed_messages()`; `resync()` attaches
  to a log that already holds history without toasting it
  — see docs/M12-CHAT-TOAST.md. Harness 6828 checks, 0
  failures (154 new). Pure shell presentation on the M4 log
  + the M8.1 queue; the Filament leg drawing the toasts is
  Windows-gated.
- [x] **M12.5 onboarding gate at startup** (Dec 4, 2026):
  `OnboardingGate` — the M7.6 flow owned by the app: when
  the persisted completion is absent the app runs onboarding
  before the first login, and the login gate waits for it
  (fail-closed until `startup()` decides; a Skip opens the
  gate for the session only, the next launch offers it
  again); when it is present the app skips straight to login
  — see docs/M12-ONBOARDING-GATE.md. Harness 6923 checks, 0
  failures (95 new). Pure shell lifecycle on the M7.6 flow +
  the M1 ToS record; the Win32 leg asking the gate before
  login is Windows-gated.
- [x] **M12.6 diagnostics flush at logout** (Dec 4, 2026):
  the M7.4 teardown gains the M1 flush — stopping the
  session flushes the queued report queue (on the
  background thread main.cpp already uses at launch) so a
  session's reports go out at logout instead of waiting
  for the next launch. Both teardown owners request it
  last — `LogoutFlow::confirm()` (step
  `diagnostics_flushed`) and `VrApp::stop_session()`
  (event `kDiagnosticsFlushRequested`) — via the hook
  pattern, so a refused stop requests nothing and an
  unwired teardown stops fine; a double request is
  benign (an empty-queue flush sends nothing). Harness
  6992 checks, 0 failures (69 new) — see
  docs/M12-DIAGNOSTICS-FLUSH.md. Pure shell wiring on
  the M1 reporter; delivery still waits on the ingest
  endpoint; the Win32 leg wiring the hooks to
  `flush_reports_async()` is the next chunk.
- [x] **M12.7 mirror status live assembly per frame**
  (Dec 4, 2026): the app refreshes the M7.3 block
  (including the M11.6 voice line) once per tick and
  hands the mirror window the fresh block, so the
  desktop view never shows a stale block while the
  headset runs — `VrApp::cached_status_block()` /
  `status_block_time_s()` ("" / -1 before the first
  tick, while no status is wired, or after the session
  stops), the refresh once per successful tick after the
  idle tracker and the resumer advance, a block refusal
  keeping the last good block, a live `status_block()`
  read never moving the cache, a successful stop
  clearing it — see docs/M12-MIRROR-STATUS-LIVE.md.
  Harness 7037 checks, 0 failures (45 new). Pure shell
  presentation; the Win32 leg painting the cached block
  is Windows-gated. **The M12 queue is now complete.**

## Not in M12

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M12 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
