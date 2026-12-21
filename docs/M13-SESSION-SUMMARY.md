# M13.1 session summary at logout (Dec 4, 2026)

The app owns the M10.6 session summary. Until now the
summary was a subsystem with no owner: the M10.6 doc
says "the counts are kept as the app forwards the
events", but nothing forwarded them, and nothing built
the block at logout — the M12.7 note calls the summary
"the post-logout block instead" of the cached status
block, but no code assembled it. This item closes that
gap: `VrApp` takes an optional `SessionSummary*`
(trailing, after the hooks — existing call sites are
unaffected), forwards the session's events to it, and
publishes its block at the stop.

## What the app does

- **Forwarding.** `note_message(from_self)` counts one
  chat message — sent when from_self is true, received
  otherwise. `note_gesture(kind)` counts one gesture
  played (an invalid kind is refused, the count
  untouched). `note_teleport()` counts one genuine new
  teleport — back / forward history navigation is not a
  new teleport, and the app never calls this for it.
  Each refuses on an invalid app, with no summary
  wired, or with no session running — the counters
  untouched, last_error set. A forward is not a clock
  call: it never moves the app's clock floor, and it
  emits no app event. The caller that already owns the
  event (the chat log post, the gesture start, the
  teleport record) calls the matching note in the same
  place — the app does not watch those subsystems, it
  is told. Since M17.3 the chat note is the exception:
  when a chat-toast notifier is wired, `tick()` watches
  the log and notes newly-seen lines itself, so the
  caller stops calling `note_message()` by hand (and
  must not call it for a line the watch will see, or
  the line counts twice) — see
  docs/M17-SUMMARY-CHAT-WATCH.md. The gesture note is
  the same since M17.4: when a player is wired,
  `play_gesture()` notes the play at call time and the
  tick notes the panel-driven starts, so the caller
  stops calling `note_gesture()` by hand (and must not
  call it for a play the watch will see, or the play
  counts twice) — see
  docs/M17-SUMMARY-GESTURE-WATCH.md. The teleport note
  is the same since M17.5: when a teleport panel is
  wired, `tick()` drains its events and notes a
  genuine teleport itself, so the caller stops calling
  `note_teleport()` by hand (and must not call it for
  a panel teleport the watch will see, or it counts
  twice) — see docs/M17-SUMMARY-TELEPORT-WATCH.md.
- **Live read.** `summary_block(now_s)` reads the
  summary's block live — the five lines in order, the
  time read live from the play-time clock. "" when no
  summary is wired or the block refuses the clock
  (last_error set from the summary's own error). A
  read-only call: it never moves the app's clock floor,
  and it never moves the stopped block.
- **Stop snapshot.** A successful `stop_session(now_s)`
  builds the block at now_s *before* the play-time
  session stops — while the clock is still running, so
  the time line reads the live elapsed — and keeps it
  as `stopped_summary_block()` / `summary_block_time_s()`,
  the post-logout block for the mirror window, then
  resets the summary's counters. The snapshot is built
  into a local first and published only if the stop
  succeeds: a refused stop discards it, and the
  counters and the stopped block stay untouched (the
  one partial case — a play-time refusal after the
  panel closed — leaves the snapshot unpublished too).
  An unwired app publishes an empty block with time -1.
- **Start reset.** A successful `start_session(now_s)`
  resets the summary's counters and clears the stopped
  block from the last session, so a new session starts
  at 0 and the mirror window never prints the old
  session's numbers as this one's. The reset runs only
  after the play-time start succeeded, so a refused
  start leaves the counters alone.

## Wiring rules

- The summary is optional, like the resumer, the panel
  manager, and the mirror status: an unwired app runs
  fine, notes refuse, both reads stay empty.
- A wired summary must be built on the play-time
  session's own clock — the app's time line is that
  clock's. A summary on any other clock (or on no
  clock) makes an invalid app, fail-closed: every
  mutating call refuses. The caller builds the summary
  on `play_time->clock()`.
- The summary's counters are the session's counts, and
  only the session's: notes before the first start and
  after the stop refuse, so nothing from outside a
  session leaks into the next one's numbers.

## Harness

75 new checks (`sessum:`), 7112 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7112 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers the wired app (live block reading
zero before the session, notes refused before the
start, the counters reading 1 each mid-session with
the live block reading "In-world: 0:01:40" at 200 s,
a tick leaving the stopped block empty, the stop
snapshotting exactly the live block at 300 s with
"Messages: 1 sent, 2 received", the counters reset
while the snapshot keeps the finished numbers, a
refused stop leaving the stopped block and its time,
and a second session snapshotting only its own
numbers — "In-world: 0:01:40 (total 0:05:00)",
"Messages: 1 sent, 0 received"), the unwired app
(notes refuse, both reads empty, start / tick / stop
run), the mis-wired summary on another clock (the
app invalid, start and notes refused), and the
invalid app (null play-time with a summary — start
and notes refused).

## What is NOT here

- The Win32 leg printing the stopped block at logout
  is Windows-gated (main.cpp does not construct VrApp
  yet). The block is the app's to hand over; painting
  it is the leg's.
- The app now watches the chat log (M17.3): `tick()`
  notes newly-seen lines into the summary, so the
  caller stops calling `note_message()` by hand when a
  notifier is wired. The app now watches the gesture
  player too (M17.4): `play_gesture()` notes the play
  at call time and `tick()` notes the panel-driven
  starts, so the caller stops calling `note_gesture()`
  by hand when a player is wired. The app now watches
  the teleport panel too (M17.5): `tick()` drains its
  events and notes a genuine teleport, so the caller
  stops calling `note_teleport()` by hand when a panel
  is wired. All three M13.1 watches are landed.
- Sending anything in the summary to the grid is out
  of scope — the summary is a mirror-window block,
  not a grid statistic. No `lp_*` surface is involved.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
