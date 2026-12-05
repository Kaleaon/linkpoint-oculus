# M16.4 toast queue expiry owned by the app (Dec 5, 2026)

`VrApp::tick()` ticks the wired M12.4 notifier's toast
queue once per frame, so an expired toast leaves the
queue on a frame instead of waiting for the frame loop
to remember to prune it by hand.

## What changed

- `tick()` calls `notifier_->toasts()->tick(now_s)` once
  per successful tick, right after the M13.5 notifier
  poll and its event forwarding, before the M14.6
  gesture player tick — the same slot the M15.1 typing
  prune occupies one step later. No new pointer: the
  queue is the notifier's (`toasts()`), the way the
  chat log is for M16.5. A wired notifier is only
  valid with a queue, so `toasts()` is non-null where
  the call sits; the null check is defensive.
- A refused queue tick never fails a frame, the way a
  refused notifier poll never does — the queue keeps
  its toasts and the expiry surfaces when the app
  clock catches up. Reachable only when something
  drove the queue past the app clock by hand.
- The queue's tick emits no events, so there is nothing
  to forward: an expiry is silent, the toast simply
  stops being visible. A second tick at the same time
  drops nothing, so the call is harmless when the
  frame loop also ticks the queue.

## Boundaries

- The expiry boundary is the queue's own exclusive
  one (M8.1): a toast whose age is exactly its
  lifetime is gone, so a default 5 s toast posted at
  101.0 is live at 105.9 and gone at 106.0. A toast
  the poll posted expires five seconds after the tick
  that posted it, not after the message's stamp — the
  poll posts at the tick's `now_s`.
- The queue tick runs only on a successful tick, after
  the session check — the same placement as the typing
  prune. A tick with no session running still polls
  the onboarding gate (M14.2) but never reaches the
  queue, so no toast expires before login.
- `visible()` already filters expired toasts against
  the queue's clock, so the mirror window never saw a
  stale toast; what this item changes is the queue's
  own state — the expired entries leave the backing
  vector on a frame, and the queue's clock advances
  even on a frame where the poll posts nothing.

## Verification

Harness section `apptoastexp` (36 checks): a
hand-posted toast lives at 105.9 and is gone at 106.0
with no app event; a poll-posted toast expires five
seconds after its posting tick; a queue driven past
the app clock refuses the tick without failing the
frame, keeps the toast, and the expiry surfaces once
the clock catches up; and a tick with an empty log
still advances the queue's clock (a post behind it
refuses). Harness total 8840 checks, 0 failures.

One pre-existing check changed with this item: the
M14.1 latch block expected the restart tick at 107.0
to still hold three toasts, counting the "Alice: one"
toast posted at 101.0 — that toast's 5 s lifetime
ended at 106.0, so under M16.4 the queue tick prunes
it and the restart tick holds the two survivors
posted at 104. The check now asserts exactly that
(the two survivors, in order), which is what
"posts nothing new" meant all along — the old count
only passed because nothing ever ticked the queue.

## Still open

- The Filament leg drawing the toasts stays
  Windows-gated, as in M8.1.
- M16.5 (chat log retention prune) and M16.6 (roster
  staleness prune) are the same shape, one item per
  run, in order.

All of it is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run
proves it against a real headset.
