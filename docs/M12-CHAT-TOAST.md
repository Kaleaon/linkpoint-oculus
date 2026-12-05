# M12.4 new chat message -> toast (Dec 4, 2026)

The M4 unread badge already counts a new chat message; this
is the object that makes it visible. `ChatToastNotifier`
joins two pieces that already exist — the `ChatLog` (M4) and
the `ToastQueue` (M8.1) — and adds the "what is new since
the last poll" state neither of them owns. The app calls
`poll()` once per frame; every incoming message posted
since the last poll becomes one toast.

## What changed

`ChatToastNotifier` (`xr_chat_toast.h` /
`xr_chat_toast.cpp`) holds the log and the queue as
non-owning pointers, like the chat panel holds its log and
the dispatch holds its destinations: the log and the queue
are the app's, and the caller keeps them alive for the
notifier's lifetime. It is valid only with both attached —
a notifier with neither, or only one, refuses every call.

## The drain rule

- `poll(now_s)` walks the log in arrival order and posts
  one kInfo toast per incoming message: the text is
  `"Name: text"`, truncated exactly like the M9.1 panel
  rows (the same 80-character rule — over-long labels
  keep their first 77 characters and gain `"..."`). The
  truncation is re-implemented here rather than calling
  `ChatPanel::truncate_label` because that helper is
  private to the panel; the rule is identical, and the
  harness checks the 80-character boundary against the
  panel constant.
- The wearer's own local echo is marked seen without a
  toast — the wearer wrote it, they know it arrived.
- One event per toast posted (`kToastPosted`, carrying the
  toast text), in arrival order. A poll with no new
  incoming messages emits nothing and still returns true.
- The toast queue's own dedup still applies: two
  identical incoming lines refresh the one live toast
  instead of stacking a second copy.

## Seen tracking: stamps, not indices

The notifier anchors on the log's `posted_s` stamps, not
on vector indices. The log refuses a backwards clock, so
`posted_s` never decreases down the history, and the
notifier remembers the messages it saw at the last-seen
stamp, in arrival order. A cap drop between polls can only
remove the oldest of those, so the survivors are always a
suffix of the remembered list: `poll()` skips exactly that
suffix, and anything after it at the same stamp is new.
An index-based watermark would get the cap boundary wrong
both ways — one new message past a full log shifts every
index by one, re-toasting an old message and swallowing
the new one. The harness proves the same-stamp + cap-drop
case explicitly.

The one case the notifier cannot tell apart is a genuinely
new message that is identical — same sender, same text,
same stamp — to one it already saw: the two are
indistinguishable, and the new copy may be skipped as
already seen.

## Dropped-unseen messages are reported

When a poll finds the log's oldest message newer than the
last one the notifier saw, messages were dropped (cap /
retention prune / clear) before the notifier saw them,
and `missed_messages()` latches true until `resync()`.
The notifier cannot count how many were dropped — the log
keeps no lifetime total — so it reports the fact, not a
number. In normal use the app polls once per frame, so a
drop between polls needs more than `max_messages`
arrivals in one frame (or a 300 s stall); the flag exists
so a busy session's lost toast is visible instead of
silent.

## resync()

`resync()` marks everything the log currently holds as
seen (and clears the missed flag), without posting a
toast — for when the app attaches the notifier to a log
that already holds history, or after the app clears the
log, so old chat never toasts as if it just arrived.

## Refusals

- An invalid notifier, a null log or queue, or a
  non-finite / negative `now_s` refuses the poll, leaving
  the seen state untouched.
- A toast-post refusal (the queue's clock rules) stops the
  drain at the refused message: that message stays unseen,
  so the next poll retries it, and the toasts posted
  before it in the same poll stay posted. `events()` is
  "what this call did", so a failed poll keeps the events
  for the toasts it did post. A refused poll never re-posts
  a toast it already posted.

## Not in this slice

- Whether a toast fires while the chat panel is open: the
  spec says the toast exists so the wearer sees a message
  without a panel open, but it does not say to suppress
  the toast when the panel is open, and the notifier holds
  no panel pointer — every incoming message toasts. If Joe
  wants the panel-open case suppressed, that is an app
  decision on the notifier's `poll()` call, not a change
  to the drain. Decided in M17.2 (Dec 5, 2026): suppress
  — see docs/M17-TOAST-SUPPRESSION.md.
- Sending chat to the grid still waits on the `lp_*` chat
  surface in linkpoint-base, which does not exist yet
  (follow-up, not a blocker). The Filament leg drawing
  the toasts and where they float are Windows-gated.
