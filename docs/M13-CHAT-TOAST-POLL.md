# M13.5 per-frame chat-toast polling (Dec 4, 2026)

The app owns the M12.4 notifier's poll: `tick()` drains
the chat log into the toast queue once per frame, so a
new message toasts without the frame loop driving the
notifier by hand, and the notifier's `missed_messages()`
latch is visible to the app (the mirror window prints
it) instead of sitting unread on a subsystem the app
never asks. Until now the notifier lived outside the
app — the frame loop had to remember to poll it every
frame, and nothing read the latch at all, so a busy
session's dropped toast was silent. This item closes
that gap: `VrApp` takes an optional trailing
`ChatToastNotifier*`, and `tick()` polls it.

## What the app does

- **The notifier.** `VrApp` takes an optional trailing
  `ChatToastNotifier*` — null means no toast drain is
  wired, and the app behaves as before. The caller
  keeps the notifier (and its log and queue) alive for
  the app's lifetime, the same as every other
  subsystem. A wired notifier must be valid: a
  notifier on a null log or queue makes an invalid
  app, fail-closed, the same as a mis-wired summary
  or gate.
- **tick() polls once per frame.** After the idle
  tracker and the resumer have advanced, the tick
  polls the wired notifier at the frame's `now_s`
  and forwards the toasts it posted as the app's own
  `kToastPosted` events, in order, carrying the toast
  text — so the frame loop reads one list to learn
  what the frame did, the way the idle away /
  returned transitions are already forwarded. The
  drain itself is the notifier's own rule (M12.4):
  one kInfo toast per incoming message in arrival
  order, the wearer's own echo marked seen without a
  toast, the text truncated like a chat-panel row.
- **A poll refusal never fails a frame.** A
  toast-post refusal (the queue's clock rules) stops
  the drain at the refused message — the notifier
  keeps its place and retries it on the next frame,
  and the toasts it did post before the refusal are
  still forwarded. The tick returns true: the retry
  schedule is the notifier's business the way the
  resumer's is, and a toast must never fail a frame.
  The notifier's own `last_error()` stays readable
  through `notifier()` for whoever wants the reason.
- **The missed latch is visible.** `missed_chat_messages()`
  returns the notifier's `missed_messages()` latch —
  true once a poll has observed that messages were
  dropped from the log before the notifier saw them
  (cap / retention prune / clear between polls),
  latched until the notifier's `resync()` clears it.
  False while no notifier is wired. A read-only call:
  the app never clears the latch, the mirror window
  prints it. The event name for the forwarded event
  is `"toast-posted"` (`VrApp::event_name`).
- **Refusals.** A tick still refuses on an invalid
  app, a bad / backwards clock, or no session
  running — and a refused tick never polls, so the
  log stays undrained and the next good tick drains
  it. `start_session` / `stop_session` need no
  notifier check of their own: the drain only runs
  inside a tick, and a tick requires a running
  session.

## What this closes

- The frame loop no longer drives the notifier by
  hand: one `tick()` per frame is the whole contract,
  and a new chat message toasts from the same call
  that advances the idle tracker and the resumer.
- A busy session's lost toast is visible: the
  missed-messages latch is one call away on the app
  the mirror window already reads, instead of
  sitting on a subsystem the app never asked.

## Harness

82 new checks (`apptst:`), 7452 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7452 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers construction (a wired notifier is
kept and the app is valid; an invalid notifier makes
an invalid app and every mutating call refuses), the
unwired app (the session starts and ticks run, nothing
toasts, nothing is missed), one incoming message
(toasts on the next tick, forwarded as the app's own
event with the text, a second tick posts nothing),
the self echo (no toast, still seen) with several
messages in arrival order, the cap drop (the latch
reads true through the app, the survivors still
toast, resync clears it), the poll refusal (the tick
still returns true, nothing posts, the message stays
unseen, the next frame retries it once the clock has
caught up), and the refused tick (a backwards clock
never polls, the next good tick drains). All 82 new
checks passed on the first run — the harness caught
no implementation bug this run. Adding the `text`
field to `VrAppEvent` tripped `-Wmissing-field-initializers`
on the five existing event constructions; they now
pass `""` explicitly and the build is warning-clean
again.

## What is NOT here

- Resync at session start: the app does not call the
  notifier's `resync()` when a session starts, so a
  notifier attached to a log that already holds
  history toasts that history on the first tick —
  the notifier's own contract (M12.4). Whether the
  app should resync at `start_session` so only
  in-session arrivals toast is a follow-up decision,
  not part of this slice.
- Whether a toast fires while the chat panel is open
  was the app's decision on the poll call — decided in
  M17.2 (Dec 5, 2026): suppress, the tick marks new
  lines seen instead of posting them while the wired
  panel is visible; see docs/M17-TOAST-SUPPRESSION.md.
- The Win32 leg calling the app's `tick()` once per
  frame and the mirror window printing the missed
  latch are Windows-gated (main.cpp does not
  construct VrApp yet). The Filament leg drawing the
  toasts is Windows-gated. No `lp_*` surface is
  involved.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
