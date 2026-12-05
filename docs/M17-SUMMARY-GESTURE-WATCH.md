# M17.4 session summary gesture watch owned by the app (Dec 5, 2026)

## What it is

`VrApp` notes gestures into the wired session summary
itself — sent from the player events it already
forwards — so the caller stops calling `note_gesture()`
by hand. It closes the second of the three M13.1
watches: "The app does not watch the chat log, the
gesture player, or the teleport history: the caller
that owns each event calls the matching note. Wiring
those call sites into the frame loop is the next chunk
(M13.5 owns the toast poll; the note call sites ride
the same per-frame join)". The gesture watch rides
that same per-frame join, with one half at call time:
`play_gesture()` notes the play when it succeeds, and
`tick()` notes the starts a picker-panel click drove
directly, reading the player's leftover events before
the tick clears them.

## Why two halves, not the queue text's sketch

The M17 queue text sketches the watch as
"`tick()` notes gestures into the wired summary from
the player events it already forwards (M14.6)" — the
forwarded `kGestureStarted` events as the whole feed.
That does not work as written, and the run landed the
two halves instead. Two facts break the sketch:

- A panel-driven start never reaches the app's
  forwarded events. The tick forwards only the tick's
  own events — `player_->tick(now_s)` clears the
  player's buffer first, and the forward runs after
  it — so the panel-click harness case asserts the
  tick's events are exactly `{finished}`: the start
  the picker drove is gone before the forward runs.
  A watch that noted only what the tick forwards
  would miss every panel-driven play.
- A pure tick-only watch loses a play replaced by
  another play before any tick saw it. The player's
  `events()` is a single-slot "what this call did"
  buffer: the second start clears the first's events,
  so the first play is unobservable by the next tick.
  The same loss bites a play on the last frame before
  logout, when no tick runs between the play and the
  stop snapshot.

The watch therefore notes in both places. The
call-time half (`play_gesture()` notes the play when
it succeeds) closes both losses for app-driven plays:
the play counts even if the session stops before the
next tick, and a second play before the next tick is
not lost when it clears the buffer. The tick half
reads the player's leftover events before the tick
clears them, so a panel-driven play counts on the
first frame after the click. A start already noted is
skipped by the remembered (kind, at_s) — the dedup
the walk uses, since the start the app just noted is
still sitting in the buffer on the next tick.

## Rules

- The watch needs both a summary and a player wired:
  the player is the only gesture source the app
  drives, and without it there is no play to note.
  With a summary but no player, the caller keeps
  calling `note_gesture()` by hand, the way it did
  before this item — and must not call it for a play
  the watch will see, or the play counts twice.
- A play that replaces a playing gesture notes the
  new one, the way the forward already carries the
  stop-then-start: the old gesture's stop is not a
  play and is never noted; only the start counts.
  A finish is not a play either, and a stop is not
  one — the summary counts plays, the player holds
  only the gesture playing now.
- A stop or finish for the remembered gesture clears
  the memory, so a restart of the same kind at the
  same time after a stop still counts as a new play:
  `stop_gesture()` (and `stop_session`'s silent stop)
  forget the noted start at once, not on the next
  tick's walk — the restart overwrites the stop in
  the player's events buffer, so the walk would never
  see the stop.
- `start_session` resets the watch with the summary
  counters: a play in the new session never reads as
  already noted from the last one. The reset is
  defensive in practice — start times strictly
  increase across sessions, so a remembered (kind,
  at_s) from the last session could never collide
  with a new session's play — but the watch is reset
  with the counters all the same, the way the chat
  watch is.
- A panel-driven play replaced by another
  panel-driven play before any tick saw it is never
  counted: the player keeps only the gesture playing
  now, and the app has no hook at click time — the
  first play is unobservable by the time the tick
  runs. That is the gesture analog of the chat
  watch's dropped-unseen line (M17.3): the missed
  record there is the notifier's latch; here there
  is none, because the picker click is not a loss
  the shell reports — it takes two picker clicks in
  one frame, and the frame loop ticks every frame.
- The watch emits no app event, the way
  `note_gesture()` emits none: the summary's counts
  are read through `summary_block()`, not through
  the event list. A refused note never fails a frame
  or a play — the note is simply skipped, and unlike
  the chat watch there is no retry: the tick clears
  the player's events, so a refused start has no
  buffer left to retry from. A refusal is
  unreachable for a valid app (the kind was just
  validated by the player's own start), so the
  branch is defensive.
- A refused tick notes nothing: the watch sits after
  the session check, so a tick with no session
  running or on a backwards clock leaves the
  counters alone, and the next good tick counts the
  panel-driven play — the player's events are still
  sitting in the buffer, because the refused tick
  never ran the player's tick.

## What is NOT here

- The teleport watch (M17.5) is the next item: the
  third M13.1 watch drains the teleport panel's
  events. `note_teleport()` stays hand-called until
  it lands.
- The Filament leg drawing the avatar doing the
  gesture is Windows-gated (main.cpp does not
  construct VrApp yet). No `lp_*` surface is
  involved: the watch reads the shell-side player
  only.
- Sending a gesture to the grid still waits on the
  `lp_*` animation surface in linkpoint-base, which
  does not exist yet (follow-up, not a blocker), and
  the shell invents no gesture protocol.
- The summary stays a mirror-window block, not a
  grid statistic.

## Verification

Harness section "M17.4 session summary gesture watch
owned by the app" (`appsummgesture`) in
`tools/probe_harness.cpp`: the basic watch (an
app-driven play counts at call time, a tick counts
nothing twice, the watch emits no app event), the
replacement case (a play that replaces a playing
gesture counts the new one, and two plays before any
tick both count — the case a pure tick-only watch
would lose), the panel half (a picker click counts
nothing before a tick and counts on the first tick
after it, a one-shot the picker started finishes on
the app's frame with the count already in, and the
tick forwards only the finish), the lost case (two
panel clicks before any tick count only the second —
the documented loss), the same-kind same-time
restarts (an app replay and a picker replay after a
stop both count as new plays), the refused case (a
backwards tick notes nothing, the next good tick
counts the panel-driven play), the no-player case (a
summary without a player counts nothing by the watch,
hand notes still work), the no-summary case (a player
without a summary drives and ticks with nothing to
note into), and the second-session case (the stop
snapshots the count, the next start resets it, and
the new session counts only its own plays). Harness
9357 checks, 0 failures (84 new), all passing on the
first run; direct g++ -Wall -Wextra clean; five
sequential ctest runs clean. Three ctest runs in the
batch failed; the one captured in detail showed 10
failures, all `resume-fail:`- / `app-resume:`-
prefixed, no `appsummgesture` failure — the known
pre-existing load flake the M15.5 run recorded. The
other two failures lost their detail to the tail pipe
before it was captured, so they are recorded as
unexplained, not attributed — the way the M14.5 run
recorded its second unexplained ctest failure.
The M14.6 summary block is updated to the new
contract in the same landing (the play counts at call
time; the hand note remains only when no player is
wired).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
