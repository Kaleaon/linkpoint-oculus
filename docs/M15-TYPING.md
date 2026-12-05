# M15.1 typing indicator owned by the app (Dec 5, 2026)

## What it is

`VrApp` takes an optional trailing `TypingIndicator*` and owns
the M9.5 indicator: `note_local_keystroke()` feeds the wired
keyboard's draft into the indicator after every keystroke and
after a submit / dismiss, `set_remote_typing()` /
`clear_remote_typing()` mark and clear the remote typers as app
calls, and `tick()` prunes the indicator once per frame so a
remote typer who stopped typing expires on a frame and the
expiry is forwarded as the app's own `kTypingExpired` event.
It closes the follow-up the M14 queue left open: main.cpp stops
driving the indicator by hand, and the mirror window and the
in-headset readout read one `typing_line()` from the app — "You
are typing…", "Alice is typing…", "You and Alice are typing…" —
instead of asking the indicator themselves.

The indicator's own events are forwarded as the app's —
`kTypingStarted` / `kTypingStopped` / `kTypingExpired`,
carrying the avatar id and the time it happened at, in the
indicator's own order. An expiry carries the exact expiry time
(last report + remote_timeout_s), not the tick's time — the
tick may have landed after it, and the frame loop reads the
expiry off the app's events the way it reads the toast
postings. Local typing changes emit no events (the keyboard
already reports the keystrokes), so there is no local-typing
app event — the note is a note_* call, like `note_message()`.

## Why the calls require a session (and the reads do not)

Every app call that touches in-world state requires a session
running — the scope sets, the keyboard openings, the gesture
calls — and the typing calls follow them: the keyboard only
opens in-world (M13.6), so there is no draft to read before
login, and a remote typer is an avatar in-world, on the roster
the session registers. The mic is the documented exception
because it is process state the wearer drives from launch; a
typer is not that. But the reads never require a session —
`local_typing()` / `is_typing()` / `remote_typing_count()` /
`typing_ids()` / `typing_line()` are pure reads of the
indicator, and the mirror window prints the line before login
and after logout. The calls are clock calls, unlike the scope
sets: the indicator keeps a clock, so they take a `now_s`,
refuse a non-finite or backwards clock, and move the app's
clock floor on success, the way `start_session` /
`stop_session` / `tick` do.

## Why a stop clears the indicator

Typing is in-world state, not process state like the mic's
mute: the typers left the world at logout, and the local draft
is gone with the keyboard disarm, so a remote typer must not
read as typing on the first frame of the next session, and the
wearer's own typing must not survive a logout either.
`stop_session` clears the indicator silently — `clear()` emits
no events — and the clear joins the teardown's not-rolled-back
list with the panel close, the keyboard disarm, and the gesture
stop: cleared records are re-fed by the app, not restored. A
stop never touches the mic or the scope; only the typing ends,
because only the typing is the room that just closed.

## Rules

- The remote calls clear `events()` first and then forward
  the indicator's events, so `events()` always reads as "what
  this call did" — the `start_session` / `tick` pattern. The
  local note is the exception: it emits no app event, so it
  never clears `events()` and never moves them — the note_*
  pattern, not the mic pattern. A refused call leaves the
  indicator untouched, sets `last_error` from the indicator,
  and leaves `events()` empty (except a refused note, which
  leaves `events()` exactly as the last call left it).
- Refusals: an invalid app, no typing indicator wired, no
  session running, or an indicator refusal — an invalid id /
  name, a new id past the cap, a backwards clock (reachable
  only when something drove the indicator past the app clock
  by hand), or a local note with no keyboard wired (there is
  no draft to read). A wired indicator with a config outside
  the M9.5 ranges makes an invalid app, the way a wired
  keyboard with a bad config does.
- Clearing an id that is not typing is a no-op success with
  no event — that is a normal state, not an error, the way
  the indicator itself treats it — and it still moves the
  clock floor, the way any successful clock call does. The
  check reads liveness at `now_s`, so a record past its
  timeout but not yet pruned counts as not typing here, and
  the next tick's prune carries its expiry.
- `tick()` prunes the indicator once per successful tick,
  after the session check and alongside the notifier poll and
  the gesture tick: a refused prune never fails a frame — the
  indicator keeps its records and the expiry surfaces when
  the app clock catches up. A second prune at the same time
  is a no-op — the frame loop calls `app.tick()` and the
  indicator prune stays for the unwired case. Local typing
  needs no prune: it is a query off the last keystroke, and
  the wearer going quiet reads idle on the next read.
- The local feed is the Win32 leg's call after each keyboard
  press and after a submit / dismiss — the keyboard's
  keystroke events are the trigger, the way the mic's
  talk-button feed rides the frame loop's tick. The remote
  feed is the shell-side slot the core's typing reports will
  drive when the `lp_*` typing surface lands; until then the
  leg feeds it from the roster's own reports, and the shell
  invents no typing protocol.
- `typing()` exposes the wired indicator for the Win32 leg;
  the line itself is read through the app's `typing_line()`,
  the way the status block is read through the app.

## What it does not do

- It does not send typing state to the grid: there is no
  `lp_*` typing surface in linkpoint-base yet, and the shell
  invents no typing protocol. The indicator only records the
  reports it is fed, and the app only forwards them.
- It does not change the indicator, the keyboard, or the
  session lifecycle: the idle windows, the exclusive expiry
  boundary, and the typing-line wording are all M9.5's,
  unchanged, and the keyboard still emits its own keystroke
  events.
- It does not touch the Win32 leg: the leg feeding the local
  keystroke after each press and painting the typing line is
  still Windows-gated. No `lp_*` surface is involved.

## Verification

Harness section `apptyping` in
`tools/probe_harness.cpp`: the wired case (a fresh app keeps
the indicator and reads idle, with the line empty); the local
case (a keystroke counts while the draft is non-empty and
recent, exactly at the idle time still typing, past it idle,
an emptied draft clears typing at once, the note emits nothing
and clears nothing, the note moves the app's clock floor); the
remote case (a new typer starts with the started event, a
refresh emits nothing, a clear stops with the stopped event,
clearing a non-typer is a no-op success); the combined line
(the wearer plus one remote typer read as one line); the
tick-prune case (a remote typer expires on the frame past the
timeout, at the exact expiry time even when the tick lands
after it, exactly at the timeout still live, a tick with
nobody typing emits nothing); the stop case (a stop clears
the indicator silently — no remote typer, no local typing,
an empty line — and the next session starts clean); the
no-session case (the calls refuse before the first start and
after logout, the reads still work); refusals (no indicator
wired — the calls refuse and the reads fall back to idle /
empty / 0 / null; a note with no keyboard refuses while the
remote set still runs; a bad config makes an invalid app; a
backwards or NaN clock refuses with the typer untouched; an
empty id refuses; a negative note refuses). Harness total
rises from 8063 to 8170 checks (107 new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
