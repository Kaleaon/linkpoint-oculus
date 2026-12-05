# M14.3 chat search clear owned by the app (Dec 5, 2026)

## What it is

`VrApp::clear_chat_search()` clears the M10.5 filter
on the wired chat panel and, when the keyboard is
open for a search, closes the M13.6 opening too. It
closes the follow-up the M11.4 doc left open: "the
in-VR clear gesture is not designed yet
(`clear_search()` is the app-callable path)". This is
that app-callable path — one call the gesture will
call, and one call the mirror window calls, so the
filter is never cleared by hand from two places and
a search draft never survives its own clear.

## Why the clear closes the search opening

The search opening exists to type the query: the
wearer opens the keyboard from the Search row, types
"bob", submits, and the filter holds "bob". Once the
filter is cleared, that query — and the draft that
typed it — are done. Leaving the keyboard open
behind a cleared filter would leave the wearer
typing into a query that no longer exists, and the
next submit would re-filter on text the wearer
thought was gone. So the clear closes the opening
the same way `close_keyboard()` does: the dispatch
target disarms without routing and the draft clears.
A chat draft is different: it is still being typed,
and the filter has nothing to do with it — a clear
while the keyboard is open for a chat draft leaves
the keyboard alone, target and draft both intact.

## Rules

- The clear runs in this order: the panel's
  `clear_search()` first, then — only when the armed
  target is kSearch — `close_keyboard()`. A refused
  clear leaves the keyboard opening alone, so a
  failed clear never dismisses a keyboard the wearer
  is still typing in; the error is the panel's own
  (no filter attached, or an invalid filter).
- The panel does not need to be open or registered
  with the panel manager: the mirror window clears a
  hidden panel the same way the in-VR gesture clears
  the open one, and the clear never opens or closes
  the panel — it only empties the filter.
- The clear requires a session running, like
  `open_avatar_details()` and the keyboard openings:
  it is an in-session action, and a clear before the
  first start or after logout refuses with the filter
  untouched. `close_keyboard()` is the exception to
  that rule (idempotent cleanup, no session needed);
  the clear is not a cleanup — it is the wearer
  asking for the filtered view to end.
- A clear with no query live is a no-op success: the
  filter was already clear, and the panel still emits
  kSearchCleared, so the caller can treat "clear" as
  "the filter is empty now" without checking first.
- The clear emits no app event: the panel's own
  kSearchCleared and the dispatch's kTargetClosed
  carry the clear, the way the dispatch's own events
  carry the openings. It is not a clock call: it
  never moves the app's clock floor.
- A close refusal after a good clear is unreachable
  for a valid app (close refuses only an invalid app
  or neither a keyboard nor a dispatch wired, and a
  search target implies a dispatch is wired); the
  branch is defensive, and the filter stays cleared
  either way — the close is the cleanup, not the
  clear.
- With no chat panel wired the clear refuses ("no
  chat panel wired") before anything is touched; with
  no keyboard or dispatch wired the filter still
  clears and there is simply no opening to close.

## What it does not do

- It does not design the in-VR clear gesture: where
  the gesture lives (a panel row, a squeeze, a
  voice command) is still Joe's call when work
  reaches it. This is the app-callable path the
  gesture will call.
- It does not change the panel, the filter, the
  keyboard, or the dispatch: the filter's cap, the
  panel's rows, and the submit routing are all
  M10.5 / M11.4 / M12.3's, unchanged.
- It does not touch the Win32 leg: the leg calling
  the clear from the gesture or the mirror window is
  still Windows-gated. No `lp_*` surface is involved.

## Verification

Harness section `appclr` in
`tools/probe_harness.cpp`: the search-open case (a
live filter, the keyboard open for a search with a
half-typed draft — one clear empties the filter,
disarms the target, clears the draft, emits
kSearchCleared on the panel and kTargetClosed on the
dispatch, no app event, no clock move, nothing
posted to the log); the chat-draft case (the filter
clears, the keyboard stays open for chat, the draft
survives, the dispatch still holds only the open's
kTargetOpened); the keyboard-closed case (the filter
clears, nothing disarms); the no-query case (a
no-op success that still emits kSearchCleared); the
hidden-panel case (the mirror window clears a hidden
panel, which stays hidden); refusals (no chat panel
wired, no session running — before start and after
stop, the filter untouched — an invalid app, and a
panel with no filter while the keyboard is open for
a chat draft — the target and draft untouched). The
harness caught one of my own test bugs before
landing (the chat-draft case asserted the dispatch
events were empty, but the open's kTargetOpened is
still there — the clear correctly disarms nothing).
Harness total rises from 7676 to 7750 checks (74
new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
