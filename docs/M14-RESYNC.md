# M14.1 chat-toast resync at session start (Dec 5, 2026)

## What it is

`VrApp::start_session` resyncs the wired M12.4
`ChatToastNotifier` before the session starts, so the
toast stream starts fresh at the chat log's current
end. It closes the follow-up the M13.5 doc left open:
"The app does not resync the notifier at session
start (a follow-up decision)". The decision is yes,
and the start is where it belongs — the app owns the
session boundary, so it owns the toast stream's fresh
start too.

## Why

Without the resync, the notifier's seen watermark is
whatever the last session left behind. Two cases leak
old chat into the new session as if it just arrived:

- A fresh app on a live log. The log outlives the app
  (the caller keeps it, the same as every other
  subsystem), so a VrApp constructed after the log
  already holds history would toast the whole history
  on its first tick — the notifier's watermark starts
  at nothing seen. `resync()` is exactly the call the
  M12.4 doc names for attaching to a log that already
  holds history; the app now makes it at the one
  moment the log is known to hold history: session
  start.
- The previous session's tail. The notifier object
  persists across a stop / start, so messages it
  already saw do not re-toast — but the missed latch
  does persist: a cap drop the last session never
  cleared stays latched into the new session, and the
  mirror window would print a stale "missed messages"
  for a session that missed nothing. The start resync
  clears it, so each session's latch is its own.

## Rules

- The resync runs in `start_session`, after the
  onboarding-gate check, the panel registration, and
  the idle reset, and before the play-time session
  starts — so a refusal leaves the session untouched,
  the same as a registration or idle refusal. The
  summary reset still runs after the play-time start
  succeeds, unchanged.
- A refusal refuses the start with `last_error` from
  the notifier. The panels are already registered and
  the idle tracker already reset by the time the resync
  runs, the same as the idle-reset refusal that sits
  next to it: a refused start after registration leaves
  the panels registered (a stop / start registers
  nothing twice) and the idle tracker merely noted
  activity. The play-time session is untouched, which
  is the part that matters.
- The refusal is unreachable for a valid app:
  `resync()` refuses only on an invalid notifier (or
  a null log), and the app constructor already rejects
  an invalid wired notifier — so the branch is
  defensive, and there is no harness case for it, the
  way there is none for a registration refusal on a
  real panel.
- With no notifier wired the start runs as before —
  the resync is a no-op, not a requirement.
- The resync emits no app event: `start_session`
  still emits exactly one `kSessionStarted`, and the
  notifier's own events stay empty (a resync posts
  nothing).
- `stop_session` does nothing to the notifier — the
  next start resyncs, so there is nothing to clean
  up at stop.

## What it does not do

- It does not change what `tick()` polls, or the
  missed latch's meaning mid-session: a cap drop
  between two ticks of one session still latches, and
  only the next start (or a hand `resync()`) clears
  it.
- It does not clear the log, the toast queue, or the
  summary: the log's history stays for the chat panel
  to show, the toasts already posted stay posted, and
  the summary reset is still M13.1's job, after the
  play-time start.
- It does not touch the Win32 leg: the mirror window
  printing the latch is still Windows-gated, and the
  leg still calls `tick()` once per frame.

## Verification

Harness section `apprsy` in
`tools/probe_harness.cpp`: history posted before the
start never toasts on the first tick (the resync
marked it seen, `seen_count` counts it); a missed
latch from the previous session is cleared by the
next start and the old tail does not re-toast; a
message posted while the session is stopped is marked
seen by the restart, not toasted; a start with no
notifier wired runs as before. Harness total rises
from 7582 to 7620 checks (38 new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
