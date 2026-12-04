# M9.5 typing indicator (Dec 4, 2026)

The fifth item of the M9 queue (docs/M9-COMMUNICATION.md):
`TypingIndicator` — who is typing, in the headset and on
the mirror window. Two halves, both display logic only.

## What it is

- **Local typing, from the keyboard draft:** the wearer
  counts as typing while the M6 keyboard draft is
  non-empty and the last keystroke is recent (within
  `local_idle_after_s`, default 5 s). Typing stops when
  the draft empties (submit / dismiss / backspace to
  empty — the app reports the empty draft) or the wearer
  goes quiet. The idle boundary is inclusive: exactly at
  the idle time still counts as typing, like the chat
  bubble lifetime. The keyboard already emits the
  keystroke events, so local typing emits none of its
  own — the module only answers "am I typing now".
- **Remote typing, per avatar:** one record per nearby
  avatar — `set_remote_typing()` marks an avatar typing
  (kTypingStarted on a new record, silent on a refresh,
  which updates the stored display name and the
  last-report time), `clear_remote_typing()` clears it
  (kTypingStopped; the app calls this on the roster's
  kAvatarLeft event), `prune()` drops records whose age
  exceeds `remote_timeout_s` (default 10 s, the same
  window as the roster's staleness) with a kTypingExpired
  event at the exact expiry time. The expiry boundary is
  exclusive — exactly at the timeout the record still
  lives, like the roster's stale prune. Queries
  (`is_typing()`, `remote_count()`, `typing_ids()`) are
  expiry-aware without mutating: past the timeout reads
  as not typing even before prune() runs. New ids past
  `max_typers` (default 64) are refused.
- **The line:** `typing_line(now_s)` is the one line the
  mirror window and the in-headset readout draw: "" when
  nobody is typing, "You are typing…" for the wearer
  alone, "Alice is typing…" for one remote typer, "You
  and Alice are typing…" / "Alice and Bob are typing…"
  for two, "Alice, Bob and 1 other are typing…" for
  three or more (the first two names, then the count of
  the rest — "2 others", "3 others", …).
- **The clock is absolute seconds**, like the chat log,
  the toast queue and the gesture player: mutating calls
  take a now_s, a backwards clock is refused and leaves
  the state untouched, and a non-finite now is refused.
  Queries never set an error.

## What it is not

- **Not a grid-side typing feed.** There is no `lp_*`
  typing surface in linkpoint-base yet —
  `set_remote_typing()` is the shell-side slot the core
  calls will feed when that surface lands (follow-up,
  not a blocker), and the shell invents no typing
  protocol. Until then the remote half only ever shows
  what the app was told.
- **Not rendered yet.** The Filament leg drawing the
  indicator (over the avatar's name tag, or in the chat
  panel) and where it floats are Windows-gated; where it
  sits is Joe's call.

## Verification

Harness 4383 checks / 0 failures (103 new) — CMake build
clean, ctest passed, 3 sequential direct reruns clean,
console entry still prints the honest no-runtime /
not-linked lines.
Coverage: config validation (idle / timeout / cap bounds),
local typing (empty draft, one keystroke, the inclusive
idle boundary, backspace-to-empty, submit/dismiss empty
draft, backwards / NaN refusals leaving the state
untouched), remote records (invalid ids / names refused,
started / stopped / expired events with exact times,
refresh updating the name silently, the typer cap,
clear as a no-op false, expiry-aware queries without a
prune, backwards prune refused), the typing line (local
only, one remote, two, three, local + remote, the "1
other" singular), and clear() resetting both halves.
The harness caught two real bugs before landing: the
single-name line read "You is typing…" (the "You" case
needs "are"), and the three-or-more line read "1 others"
(the singular was not special-cased).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. The remote typing
feed waits on the `lp_*` typing surface in linkpoint-base
(follow-up, not a blocker); the Filament leg drawing the
indicator is Windows-gated.

## Files

- `include/linkpoint_oculus/xr_typing.h`
- `src/xr_typing.cpp`
- `docs/M9-TYPING.md` (this file)
- `docs/M9-COMMUNICATION.md` (M9.5 checked)
- `docs/SCOPE.md` (M9.5 checked)
