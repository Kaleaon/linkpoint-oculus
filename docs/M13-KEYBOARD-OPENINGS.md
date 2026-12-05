# M13.6 keyboard openings owned by the app (Dec 5, 2026)

The app owns the M6 keyboard's openings: answering the
chat panel's `kTypeRequested` / `kSearchRequested` arms
the M12.3 dispatch target and shows the keyboard in one
call, so the panel rows never arm the dispatch by hand
and a submit can never land on the wrong target because
the last opener forgot to re-arm it; closing disarms
the target without routing and clears the draft. Until
now the dispatch existed but nothing in the app joined
it to the panel rows — the frame loop or main.cpp would
have had to remember to arm the right target when a row
was clicked, and to disarm it when the keyboard panel
closed, and a stale target could survive a panel close
or a logout into the next session. This item closes
that gap: `VrApp` takes optional trailing
`VrKeyboard*` and `KeyboardDispatch*` pointers.

## What the app does

- **The wiring.** `VrApp` takes optional trailing
  `VrKeyboard*` and `KeyboardDispatch*` — null means
  that half is unwired, and the app behaves as before.
  The caller keeps the keyboard and the dispatch (and
  the log and filter behind the dispatch) alive for
  the app's lifetime, the same as every other
  subsystem. A wired dispatch must be valid: a
  dispatch with neither destination makes an invalid
  app, fail-closed, the same as a mis-wired summary,
  gate, or notifier. A wired keyboard must have a
  valid config — a `max_chars` outside [1, 4096]
  makes an invalid app the same way, since its keys
  would refuse every press.
- **Opening for chat.** `open_keyboard_for_chat(event)`
  answers the chat panel's `kTypeRequested`: it arms
  the dispatch's chat target and shows the keyboard in
  one call. The draft starts fresh — a stale draft from
  a dismissed opening never leaks into the new one —
  because the arm runs first and the clear runs after
  it, so a refused arm leaves the draft untouched and
  a successful open always leaves a fresh draft behind
  an armed chat target. The dispatch's own
  `kTargetOpened` ("chat") carries the arming; the
  app emits no event of its own, the way
  `open_avatar_details` emits none (the panel's own
  events carry the open).
- **Opening for search.** `open_keyboard_for_search(event)`
  answers the chat panel's `kSearchRequested` the same
  way: it arms the dispatch's search target and shows
  the keyboard, with the same fresh-draft rule. A
  `kTypeRequested` routed to the search opener (or a
  `kSearchRequested` routed to the chat opener) is
  refused — a wrong-kind event is a caller bug, not an
  opening — and the target and the draft are untouched.
- **"Shown" in the logic half.** The keyboard has no
  visibility flag of its own — the Filament leg draws
  the keyboard panel, and that leg is Windows-gated —
  so "shows the keyboard" here means the dispatch
  target is armed and the draft is fresh, which
  `keyboard_target()` (`kChat` / `kSearch` / `kNone`)
  and `keyboard_is_open()` report for the Filament leg
  to read. The app owns the open state; the leg only
  draws it.
- **Closing.** `close_keyboard()` disarms the dispatch
  target without routing and clears the draft, for
  when the keyboard was dismissed or the panel closed
  by another path (the dismiss key, the panel manager
  closing the keyboard panel) — the M12.3 expectation
  that a stale target never survives a panel close.
  Closing with no target armed succeeds with no event
  (nothing was open); the draft is still cleared, so a
  half-typed draft never survives a dismiss either.
  Unlike the other session methods it does NOT require
  a session running: closing is idempotent cleanup,
  and `stop_session` already closed the opening, so a
  defensive close after logout is a harmless no-op
  success instead of a refusal.
- **A stop disarms the opening.** `stop_session` closes
  the keyboard opening as part of the M7.4 teardown —
  after the open panel closes, before the play-time
  session stops — so a stale target never survives
  logout into the next session. Like the panel close
  it is not rolled back if the play-time stop then
  refuses: a disarmed target is re-armed by the app,
  not restored. Neither call can refuse on a valid app
  (`close()` refuses only an invalid dispatch, which
  would make the app invalid; `clear()` always
  succeeds).
- **Refusals.** An opening refuses on an invalid app,
  with no keyboard or dispatch wired, with no session
  running, or on a wrong-kind event — the dispatch
  target and the draft untouched, `last_error` set. A
  dispatch refusal (a target already armed, a chat
  open with no log, a search open with no filter or an
  invalid one) refuses the same way, with
  `last_error` from the dispatch — so a second opening
  while one is armed keeps the first target and its
  draft. A close refuses only on an invalid app, or
  when neither a keyboard nor a dispatch is wired.
  Half-wired apps still close what they have: a
  keyboard without a dispatch clears the draft, a
  dispatch without a keyboard disarms the target.

## What this closes

- The panel rows stop arming the dispatch by hand: one
  app call answers the row's event with the armed
  target and the shown keyboard, and a submit can never
  land on the wrong target because the last opener
  forgot to re-arm it — the target is the opening's,
  armed at the open and gone at the submit or the
  close.
- A stale target never survives a panel close or a
  logout: the close path disarms it, and the teardown
  disarms it again, so the next session starts
  unarmed.

## Harness

130 new checks (`appkbd:`), 7582 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7582 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers construction (a wired keyboard and
dispatch are kept and the app is valid, the target
starts at kNone; an invalid dispatch or a bad-config
keyboard makes an invalid app and every mutating call
refuses), the unwired app (the session starts as
before, the openings and the close refuse), the chat
opening (a stale draft clears, the dispatch arms
kChat and emits kTargetOpened "chat", no app event, a
second opening and a search opening while chat is
armed both refuse with the target and the draft
untouched, wrong-kind events refuse, opening before
the session starts refuses), the chat submit end to
end through the app's opening (type "hi", enter, the
keyboard's kSubmitted carries the text to the
dispatch, the log gains the local echo, the filter is
untouched, the target disarms, a second submit without
a fresh open refuses), the search opening (arms
kSearch, the query lands on the filter, the log gains
nothing, a wrong-kind event refuses), closing (an
armed opening disarms without routing and the draft
clears, closing with nothing armed succeeds with no
event, closing after logout is a harmless no-op
success), the stop disarming the opening (an armed
target and a half-typed draft are both gone after
logout, the next session starts unarmed and opens
fresh), the half-wired apps (a keyboard without a
dispatch cannot open but its close clears the draft; a
dispatch without a keyboard cannot open but its close
disarms), and a refused open leaving everything
untouched (a chat open on a filter-only dispatch
refuses with the draft intact, while the search open
on the same app runs). The harness caught two of my
own test bugs before landing (the no-app-event checks
read `events()` empty after a `start_session` had
already pushed kSessionStarted — the app's events
are start / stop / tick only, so the checks now read
the list unchanged).

## What is NOT here

- The submit itself stays the dispatch's (M12.3): the
  keyboard's `kSubmitted` event carries the text, and
  the app hands it to `submit_text()` — the Win32 leg
  calling `submit_text()` from that event is
  Windows-gated, and the Filament leg drawing the
  keyboard panel is Windows-gated. No `lp_*` surface
  is involved: sending chat to the grid waits on the
  chat surface in linkpoint-base (follow-up, not a
  blocker).
- `start_session` does not disarm a stale target: the
  invariant "no armed target outside a session" holds
  by construction — an opening requires a running
  session, and a stop disarms it — so there is nothing
  stale for a start to clear.
- The M13 queue is now complete (M13.1–M13.6). The
  next workable step is scoping an M14 queue, or the
  M2 Filament seam once the Windows leg moves. Voice
  transport (M5.6) stays a base/core question.
  Filament seam + grid content remain Windows-gated.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
