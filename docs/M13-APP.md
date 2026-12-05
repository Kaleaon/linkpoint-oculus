# M13 the app owns the session (Dec 4, 2026)

M12 built the VrApp that owns the session lifecycle and
the per-frame heartbeat, and wired the pairs it could
reach — input routing, keyboard dispatch, chat toasts,
the onboarding gate, the diagnostics flush, the live
mirror block. M13 finishes that job: the app owns the
remaining session wiring, the pieces the app still
does not drive and main.cpp (or the Win32 leg) still
would have to join by hand. Each item follows the same
split as M1–M12 — the harness-provable logic half
lands here first, the Filament / Win32 leg and any
`lp_*` core surface follow when their gates clear. The
shell never reimplements protocol: anything that needs
the grid waits on linkpoint-base.

## Queue (in order)

- [x] **M13.1 session summary at logout** (Dec 4, 2026):
  `VrApp` owns the M10.6 session summary — it forwards
  the session's events (chat messages, gestures played,
  genuine new teleports) to the summary, and a
  successful stop snapshots the summary's block while
  the clock is still running and keeps it as the
  post-logout block for the mirror window, then resets
  the counters so the next session starts at 0 — see
  docs/M13-SESSION-SUMMARY.md. Pure shell lifecycle on
  subsystems that already exist. The Win32 leg printing
  the stopped block at logout is Windows-gated.
- [x] **M13.2 friends panel → avatar details open chain**
  (Dec 4, 2026): when the M8.3 friends panel emits
  kFaced, the app opens the M9.2 avatar details panel
  for that avatar through the panel manager — the
  details panel is the one panel that opens for a
  specific avatar, so the app carries the id across
  the open the way the M11.1 router carries the
  object across the menu — see
  docs/M13-AVATAR-DETAILS-CHAIN.md. The face turn
  stays local only until the core agent-update path
  exists; the mute toggle on the details panel is
  local only until the `lp_*` presence surface
  exists. The Filament leg drawing the panels is
  Windows-gated.
- [x] **M13.3 panel registration owned by the app**
  (Dec 4, 2026): the app registers the panels it knows
  — settings, teleport, chat (through the show/hide
  form, so opening it still marks the log read), friends,
  help, mute, gesture picker, canned phrases, region, name
  tags, chat scope, avatar details, onboarding — with
  the panel manager at session start, so the one-open
  invariant holds from the first frame instead of
  depending on main.cpp remembering to register every
  panel before the first open. A panel already registered
  is skipped, so a stop / start registers nothing twice.
  LogoutFlow and ObjectContextMenu stay outside by
  design (they open with a mode / an object) — see
  docs/M13-PANEL-REGISTRATION.md. The Win32 leg painting
  the panels is Windows-gated.
- [x] **M13.4 VrApp startup: onboarding gate before first
  session** (Dec 4, 2026): the app owns `startup()` — it
  runs the M12.5 onboarding gate, and start_session refuses
  until the gate is open (fail-closed until
  `startup()` decides), so the Win32 leg cannot
  start a session past an unanswered first-run
  walkthrough by calling start_session first. A Skip
  opens the gate for the session only, the next
  launch offers onboarding again; completion
  persisted means startup skips straight to login —
  see docs/M13-STARTUP.md. The gate's `update()` after
  flow clicks is still caller-driven (a follow-up);
  the Win32 leg calling the app's `startup()` at
  launch is Windows-gated.
- [x] **M13.5 per-frame chat-toast polling** (Dec 4, 2026):
  the app owns the M12.4 notifier's poll — tick() drains
  the chat log into the toast queue once per frame, so a
  new message toasts without the frame loop driving the
  notifier by hand, the toasts it posted are forwarded as
  the app's own kToastPosted events, and the notifier's
  missed_messages() latch is visible to the app through
  missed_chat_messages() (the mirror window prints it)
  instead of sitting unread on a subsystem the app never
  asks. A poll refusal never fails a frame — the notifier
  keeps its place at the refused message and retries it
  on the next frame — see docs/M13-CHAT-TOAST-POLL.md.
  The app does not resync the notifier at session start
  (a follow-up decision); the Win32 leg calling tick()
  once per frame and the mirror window printing the
  latch are Windows-gated.
- [x] **M13.6 keyboard openings owned by the app**
  (Dec 5, 2026): the app owns the M6 keyboard's
  openings — opening for a chat draft (the M9.1 Type
  row) or a search query (the M11.4 Search row) arms
  the M12.3 dispatch target and shows the keyboard in
  one call, and closing it disarms the target without
  routing, so the panel rows stop arming the dispatch
  by hand and a submit can never land on the wrong
  target because the last opener forgot to re-arm it;
  a stop disarms the opening too, so a stale target
  never survives logout — see
  docs/M13-KEYBOARD-OPENINGS.md. The submit itself
  stays the dispatch's, driven by the keyboard's
  kSubmitted event; the Filament leg drawing the
  keyboard panel is Windows-gated. **The M13 queue is
  now complete.**

## Not in M13

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M13 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
