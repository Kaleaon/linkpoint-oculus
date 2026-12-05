# M17.2 toast suppression while the chat panel is open (Dec 5, 2026)

## What it is

`VrApp::tick` suppresses the M13.5 chat-toast drain while
the wired chat panel is visible: the tick marks the new
lines seen instead of posting them, so a message that
arrives while the wearer is already reading the chat
never toasts. It closes the follow-up decision the M13.5
doc left open: "Whether a toast fires while the chat
panel is open is still the app's decision on the poll
call". The decision is suppress: the toast exists so the
wearer sees a message without a panel open (M12.4), and
while the panel is open the wearer is reading the same
lines as rows — a toast would duplicate them. The shape
is the same as M13.5's poll, with one branch the purpose
forces: visible means resync, hidden means poll.

## Why resync() is the shape

The notifier's `resync()` marks everything the log
currently holds as seen without posting a toast, and
clears the missed latch — exactly the suppressed tick's
job, with no new notifier surface. A suppressed line is
seen the way a toasted line is seen: the next tick never
re-posts it, whether the panel is still open or was
hidden again. The latch never fires for a suppressed
line, because the wearer read it in the panel — and a
resync on the first suppressed tick also clears a latch
left from before the panel opened, the way
`start_session`'s resync (M14.1) clears a latch from the
last session: the wearer is reading the log now, so the
mirror window stops reporting a loss the wearer has
already absorbed by reading. A toast already posted
stays until its M16.4 expiry — the suppression touches
only new arrivals, never the queue — and the queue's own
per-frame tick still runs, so a posted toast still
expires on a frame while the panel is open.

## Rules

- The app takes no new wiring: the chat panel it reads
  is the one in `VrAppPanels`, the same panel
  `start_session` registers with the panel manager
  (M13.3) and the same panel `clear_chat_search`
  (M14.3) drives. A panel wired only through the
  struct suppresses the drain the same way a trailing
  argument would — there is no trailing chat panel to
  name twice. With no chat panel wired, or the panel
  hidden, the poll runs as before: the suppression is
  one branch on the poll call, not a second drain.
- `visible()` is the read, not the panel manager's
  current panel: the panel owns its own flag —
  `show()` sets it, `hide()` clears it, registration
  hides it ("nothing is open until the app opens it",
  M11.5) — so the app reads the same flag the manager
  drives, and a panel the caller shows by hand
  suppresses the same way one the manager opened
  does. A panel that was never hidden (freshly built,
  visible by default) suppresses from the first tick.
- The suppression runs in `tick()`, in the poll's own
  place — after the session check, after the idle
  tracker and the resumer — and only on a successful
  tick: a tick with no session running, or on a
  backwards clock, refuses before either branch, the
  way it refuses before the poll, so a refused tick
  marks nothing seen and posts nothing. The gate poll
  (M14.2) stays the one per-frame drain that runs
  before the session check; the suppression is not an
  exception to that rule.
- A suppressed tick emits no app event, so there is
  nothing to forward: the app's events stay empty the
  way they do on a tick with nothing new, and the leg
  reads the panel's rows after `tick()` for what the
  frame showed, the way it reads the toast queue for
  what the frame posted. The notifier's own events
  stay empty too — `resync()` clears them, the way a
  poll with nothing new posts nothing.
- A suppressed tick never fails a frame and never sets
  the app's `last_error`: `resync()` refuses only on an
  invalid notifier, which the constructor already
  rejects, so the branch is defensive, the way the
  start_session resync's is. A poll refusal still
  never fails a frame either — the refusal path is
  untouched, the two branches share it.
- The log prune (M16.5) still runs after the poll
  branch, and the order still holds: a line pruned on
  this frame was already marked seen by the resync,
  so the missed latch only fires for a line the
  notifier never saw, the way a cap drop does — and a
  cap drop while the panel is open never fires it at
  all, because the resync saw the survivors first.

## What is NOT here

- The Filament leg drawing the toasts and the chat
  panel is Windows-gated (main.cpp does not construct
  VrApp yet). No `lp_*` surface is involved: the
  suppression reads the shell-side panel flag only.
- Sending chat to the grid still waits on the `lp_*`
  chat surface in linkpoint-base, which does not exist
  yet (follow-up, not a blocker), and the shell
  invents no chat protocol.
- No panel `refresh()` runs in `tick()` — the M15
  mute-panel doc names that as the leg's job, not the
  app's, and this item does not change it: the panel
  reads its rows live from the log, so a suppressed
  line is already a row without a refresh.
- The unread badge is untouched by all of this — the
  suppression never calls `mark_read()`, so the badge
  still clears only when the panel opens (M9.1), and
  a line that arrives while the panel is already open
  still counts unread until the wearer opens it again.

## Verification

Harness section "M17.2 toast suppression while the chat
panel is open" in `tools/probe_harness.cpp`: the
visible case (a message arriving while the panel is up
never toasts, counts as seen, and still reads as a
panel row), the toggle case (hide toasts, show
suppresses, hide again toasts only the new line — the
suppressed line never toasts later), the cap case (a
cap drop while the panel is open never latches, and
the drain resumes cleanly once the panel hides), the
already-posted case (a toast posted before the panel
opened stays up, and hiding again never re-posts the
suppressed line), the self-echo case (the echo never
toasts while shown, still counts as seen), the refused
case (a backwards tick marks nothing seen and posts
nothing, and the next good tick with the panel hidden
toasts the line), and the manager case (registration
hides the panel so the drain runs, the manager's open
suppresses, its close resumes). No existing section
wires a notifier and a chat panel together, so no
earlier check changes behavior under the new branch.
Harness 9116 checks / 0 failures (97 new), all passing
on the first run; direct g++ -Wall -Wextra clean;
three sequential ctest runs clean, no resume-fail flake
this run.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
