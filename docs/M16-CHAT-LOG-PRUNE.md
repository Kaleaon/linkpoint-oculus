# M16.5 chat log retention prune owned by the app (Dec 5, 2026)

`VrApp::tick()` prunes the wired M12.4 notifier's chat
log once per frame, so the M4 retention window (300 s)
actually runs — today the cap drops the oldest line on
post, but nobody calls `prune()`, so a quiet log keeps
stale lines past the window and the notifier's
missed-messages latch only ever fires on the cap.

## What changed

- `tick()` calls `notifier_->log()->prune(now_s)` once
  per successful tick, right after the M16.4 toast queue
  tick and before the M14.6 gesture player tick. No new
  pointer: the log is the notifier's (`log()`), the way
  the toast queue is for M16.4. A wired notifier is only
  valid with a log, so `log()` is non-null where the call
  sits; the null check is defensive.
- A refused prune never fails a frame, the way a refused
  notifier poll never does — the log keeps its lines and
  the prune surfaces when the app clock catches up.
  Reachable only when something posted a message ahead
  of the app clock by hand, which makes the log refuse
  the prune as a backwards clock.
- The prune emits no events, so there is nothing to
  forward: a pruned line simply stops being history.
  The read watermark slides with the dropped prefix, so
  the unread count stays honest — a line the wearer
  already read does not come back as unread by leaving.

## Boundaries

- The retention boundary is the log's own exclusive
  one (M4): a line whose age is exactly `retention_s`
  (300 s) stays, so a line posted at 101.0 is live at
  401.0 and gone at 401.1. The prune drops from the
  front only, in arrival order, and only lines older
  than the window.
- The poll ran first on the same tick, so a line pruned
  on this frame was already drained — its toast was
  posted on the tick that first saw it, and the prune
  drops the history without re-toasting or latching.
  The missed-messages latch fires for a line the
  notifier never saw, the way a cap drop does: a prune
  between polls (the frame loop pruning by hand, or
  any outside caller) that drops an unseen line latches
  it on the next poll, and the next poll still toasts
  the survivors. That is the latch working as the M12.4
  doc named it ("cap / retention prune / clear") — the
  retention case simply never fired before, because
  nothing ever called `prune()`.
- The prune runs only on a successful tick, after the
  session check — the same placement as the toast
  queue tick. A tick with no session running never
  reaches the log, so no history prunes before login.
- A second prune at the same time drops nothing, so the
  call is harmless when the frame loop also prunes the
  log.

## Verification

Harness section `applogprune` (40 checks): a line lives
inside the window, lives exactly at 300 s, and is gone
just past it, with no app event and the unread count
honest after the drop; a line the poll already drained
is pruned without re-toasting or latching; a log driven
past the app clock by hand refuses the prune without
failing the frame, keeps the line, and the prune
surfaces once the clock catches up past the window; an
unseen line dropped by a prune between polls latches
missed_messages on the next poll while the surviving
line still toasts; and a tick with no notifier wired
prunes nothing and fails nothing. Harness total 8880
checks, 0 failures.

## Still open

- The Filament leg drawing the chat panel stays
  Windows-gated, as in M9.1 — the panel reads the same
  log, so it simply stops seeing pruned lines.
- M16.6 (roster staleness prune) is the same shape,
  one item per run, in order.

All of it is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run
proves it against a real headset.
