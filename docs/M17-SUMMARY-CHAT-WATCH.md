# M17.3 session summary chat watch owned by the app (Dec 5, 2026)

## What it is

`VrApp::tick` notes the newly-seen chat log lines into
the wired session summary — sent when `from_self`,
received otherwise — so the caller stops calling
`note_message()` by hand. It closes the follow-up the
M13.1 doc left open: "The app does not watch the chat
log, the gesture player, or the teleport history: the
caller that owns each event calls the matching note.
Wiring those call sites into the frame loop is the next
chunk (M13.5 owns the toast poll; the note call sites
ride the same per-frame join)". The chat watch rides
that same per-frame join: it runs in `tick()`, right
after the M13.5 poll branch and before the M16.5 log
prune, so a line pruned on this frame was already
noted into the summary.

## Why a stamp watermark, not the seen count

The M17 queue text sketches the watch as riding "the
notifier's `seen_count()` and the log's `messages()`" —
note the tail of the log of length `seen_count()` minus
the baseline. That does not work, and the run landed
the watermark instead. `resync()` resets the
notifier's `seen_count()` to the log's current size, so
once the log has ever dropped a line, the delta reads
zero (or negative) on every suppressed tick while the
log sits at its cap: the summary would stop counting
entirely while the chat panel is open — the busy-chat
case, not a corner. The watch therefore keeps a stamp
watermark of its own — the `posted_s` of the last line
noted, plus the lines at that stamp already noted —
the same shape as the notifier's own watermark, chosen
for the same reason the M12.4 doc gives: "An index
would do both at the cap boundary: one new message
past a full log shifts every index by one." The
notifier's `seen_count()` still bounds what the watch
can see — the watch notes only lines the drain just
saw — but the watermark, not the count, identifies
which lines those are.

## Rules

- The watch needs both a summary and a notifier
  wired: the notifier owns the drain the watch rides,
  and without it there is no seen state to follow.
  With a summary but no notifier, the caller keeps
  calling `note_message()` by hand, the way it did
  before this item — and must not call it for a line
  the watch will see, or the line counts twice.
- The watch runs on a suppressed tick too (M17.2):
  while the chat panel is visible the tick marks the
  new lines seen instead of posting them, and the
  watch notes those same lines into the summary —
  suppression stops the toast, not the count, because
  the wearer still read the line in the panel.
- `start_session` resets the watch with the summary
  counters: the watermark is set to the log's current
  end, so the history the log already holds never
  counts in the new session, the way the M14.1 resync
  never toasts it. A second session counts only its
  own lines, even though the log still holds the first
  session's tail.
- A line dropped from the log before any tick saw it
  is never counted: the log keeps no lifetime total,
  so its `from_self` is unrecoverable, and the watch
  never invents a count for a dropped line. The
  notifier's missed-messages latch
  (`missed_chat_messages()`) is the visible record of
  that loss — the same loss the toast drain reports.
  A line dropped after being seen was already counted
  on the tick that saw it, so a cap drop between ticks
  neither double-counts an old line nor swallows a new
  one.
- The watch emits no app event, the way
  `note_message()` emits none: the summary's counts
  are read through `summary_block()`, not through the
  event list. A refused note never fails a frame — the
  watch stops at the refused line and the next tick
  retries it, the way a refused poll keeps its place.
  A refusal is unreachable for a valid app (the
  constructor rejects a mis-wired summary), so the
  branch is defensive.
- A refused tick notes nothing: the watch sits after
  the session check, so a tick with no session running
  or on a backwards clock leaves the counters alone.
- The same-stamp caveat the notifier carries applies
  here too: a genuinely new message that is identical
  — same sender, same text, same stamp — to one
  already noted may be skipped as already seen when
  the original dropped and the copy takes its place
  in the stamp group. The two are indistinguishable
  in the log.

## What is NOT here

- The teleport watch (M17.5) is the next item: the
  third M13.1 watch drains the teleport panel's
  events. `note_teleport()` stays hand-called until
  it lands. The gesture watch (M17.4) has landed —
  see docs/M17-SUMMARY-GESTURE-WATCH.md: the watch
  has two halves, because the queue text's "from the
  player events it already forwards" misses the
  panel-driven starts, which never reach the app's
  forwarded events.
- The Filament leg drawing the summary block is
  Windows-gated (main.cpp does not construct VrApp
  yet). No `lp_*` surface is involved: the watch reads
  the shell-side log only.
- Sending chat to the grid still waits on the `lp_*`
  chat surface in linkpoint-base, which does not exist
  yet (follow-up, not a blocker), and the shell
  invents no chat protocol.
- The summary stays a mirror-window block, not a grid
  statistic.

## Verification

Harness section "M17.3 session summary chat watch
owned by the app" in `tools/probe_harness.cpp`: the
basic watch (a received line and a self echo counted
on one tick, the toast firing only for the received
line, the watch emitting no app event), the no-double
case (a second tick with nothing new counts nothing,
a new line counts once), the history case (lines
posted before the session never count, the first line
after the start does), the suppressed case (lines
arriving while the chat panel is open count into the
summary even though no toast posts), the cap case
(lines counted across cap drops, including while the
panel is open at the cap — the freeze the count-based
sketch would have shipped — with the missed latch
never firing), the missed case (a burst past the cap
between ticks latches missed, the dropped-unseen line
is never counted, the survivors are), the same-stamp
case (two distinct lines at one stamp both count),
the no-notifier case (a summary without a notifier
counts nothing by the watch, hand notes still work),
the no-summary case (a notifier without a summary
toasts fine and the tick runs), the refused case (a
backwards tick notes nothing, the next good tick
counts the line), and the second-session case (the
stop snapshots the counts, the next start resets them
and the old history never counts). Harness 9273
checks, 0 failures (157 new), all passing on the first
run after the two test fixes below — the harness
caught two of my own test bugs before landing (the
double-echo block forgot the first toast hits its 5 s
lifetime exactly at the tick, and the suppressed
panel labels a self echo "You: ..." not "Me: ...");
direct g++ -Wall -Wextra clean; three sequential
ctest runs clean, no resume-fail flake this run.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
