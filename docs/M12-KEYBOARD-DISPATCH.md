# M12.3 keyboard submit dispatch (Dec 4, 2026)

The M11.4 follow-up: the app knows whether the M6 keyboard
is answering a chat draft (the M9.1 Type row) or a search
query (the M11.4 Search row) — and this is the object that
knows. `KeyboardDispatch` joins three pieces that already
exist — the `VrKeyboard` (M6.6), the `ChatLog` (M4), the
`ChatLogFilter` (M10.5) — and adds the one-submit-target
state none of them owns.

## What changed

`KeyboardDispatch` (`xr_keyboard_dispatch.h` /
`xr_keyboard_dispatch.cpp`) holds the log and the filter as
non-owning pointers, like the chat panel holds its filter:
the log and the filter are the app's, and the caller keeps
them alive for the dispatch's lifetime. It holds no
keyboard pointer on purpose — it routes submitted text, and
the keyboard is the app's, not the dispatch's (see below).

## The one-target rule

One submit target per keyboard opening:

- `open_for_chat()` arms the chat target (the Type row);
  `open_for_search()` arms the search target (the Search
  row). Opening while a target is already armed is refused
  — the armed target is the opening's purpose, and a second
  opening has to wait for a submit or a close.
- `submit_text(text, agent_id, display_name, now_s)` routes
  the submitted text to the armed target and disarms: a chat
  draft posts to the log as a local echo (`from_self`, the
  log stamping `posted_s` from `now_s`), a search query sets
  the filter's query verbatim. Never both, never neither —
  a submit with no target armed is refused, and a successful
  submit reaches one destination only (the chat submit never
  touches the filter, the search submit never touches the
  log). One submit per opening: after a success the target
  is gone until a fresh `open_for_*`.
- `close()` disarms without routing, for when the keyboard
  was dismissed or the panel closed by another path (the
  panel manager closing the keyboard panel, the wearer
  pressing dismiss): the target is forgotten, nothing is
  posted or filtered. Closing with no target armed succeeds
  with no event — nothing was open.

## Where the text comes from

The dispatch never reads the keyboard's draft itself and
never drives the keyboard. The keyboard's enter key already
submits and clears the draft, carrying the text on its
`kSubmitted` event, and the mirror window drives `submit()`
the same way — the app hands that event text to
`submit_text()`. That is why the dispatch takes the text as
a parameter instead of the keyboard: the keyboard has
already consumed the draft by the time the app routes it,
on both the in-VR path and the mirror-window path.

## Refusals

A refused submit leaves the target armed, so the app can
retry with the same text — the text is the app's to keep,
the dispatch never holds a copy past the call:

- Chat: the log enforces its own clock (finite, `>= 0`,
  never backwards) and message rules (agent / display
  non-empty and `<= 128` chars, text non-empty and within
  the log's cap); the log's own error is carried into
  `last_error`.
- Search: an over-cap query is refused by the filter and
  the previous query stays live; the filter's own error is
  carried into `last_error`.
- Empty text is refused for both targets: the keyboard
  refuses an empty submit, and an empty draft can never
  clear the filter by itself — `clear_search()` on the
  panel is the app path for that.
- `open_for_chat()` refuses without a log;
  `open_for_search()` refuses without a filter or with an
  invalid filter. A dispatch built with neither destination
  is invalid and refuses every call.

The dispatch carries no clock of its own — it holds no
time-dependent state, the log enforces its own clock on
chat submits, and search has no clock. Every mutating call
clears `events()` first and then pushes that call's events
(`kTargetOpened` carrying `"chat"` / `"search"`,
`kSubmittedToChat` / `kSubmittedToSearch` carrying the
text, `kTargetClosed`); a refused call emits no events.

## Verification

Harness 6545 checks + 129 new = 6674 checks / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed). The new checks cover: construction and
validity (log-only, filter-only, neither), opening (one
target at a time, the second open refused, close disarms
and is a no-op success with nothing open), opening without
the destination (search without a filter, chat without a
log, search with an invalid filter), the chat submit end to
end through the real keyboard (type "hi", enter, the
keyboard's `kSubmitted` event, the log gains the local
echo, the filter untouched), the search submit end to end
(the query lands on the filter, the rows filter newest
first, the log gains nothing, a late message still matches
live, a second search replaces the query, a chat submit
afterwards keeps the live query), never-neither (a submit
with no target armed posts and filters nothing), refusals
leaving the target armed with a retry (backwards log clock,
over-cap query, empty text on both targets, bad agent id),
one submit per opening, `close()` routing nothing, and the
target / event names.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. Sending chat to the
grid waits on the `lp_*` chat surface in linkpoint-base
(follow-up, not a blocker); the Filament leg drawing the
keyboard panel and the Win32 leg calling `submit_text()`
from the keyboard's `kSubmitted` event are Windows-gated.
The panel manager closing the keyboard panel is expected
to call `close()` so a stale target never survives a panel
close — that wiring is the app's, not this object's.
