# M11.4 chat panel search row + keyboard wiring (Dec 4, 2026)

The M10.5 follow-up: a Search row on the M9.1 chat panel
that opens the M6 keyboard, the typed query feeding the
M10.5 filter, the filtered rows replacing the panel rows
while the filter is live. It joins three pieces that
already exist — the `ChatPanel` (M9.1), the `ChatLogFilter`
(M10.5), the `VrKeyboard` (M6.6) — and adds no new
subsystem of its own.

## What changed

`ChatPanel` (xr_chat_panel.h / xr_chat_panel.cpp) holds an
optional `ChatLogFilter*` as a non-owning pointer, like the
keyboard: constructors take it, `set_filter()` attaches or
detaches it at runtime, `filter()` reads it back. A null
filter is the same as the old panel — the Search row is
refused and the rows are always the unfiltered log.

## Rows

Top to bottom, read live every time they are needed:

- Rows 0..N-1: the listed messages, in arrival order
  (oldest first at the top). Unfiltered this is the log's
  most recent `max_rows` messages, as before. While a
  filter query is live it is the filter's most recent
  `max_rows` matches — `filtered()` is newest first, so
  the panel takes the most recent matches and reverses
  them back to arrival order.
- Search row: opens the keyboard for a filter query.
- Type row: opens the keyboard for a chat draft, as before.
- Close row: hides the panel, as before.

The panel height follows the live row count (0.1 m per
row); with an empty log it is now 0.3 m (Search + Type +
Close), where it was 0.2 m. `refresh()` recomputes it, the
the frame loop calls it once per frame, and the constructor calls it
once.

## Labels

- Message rows: `"Name: text"` / `"You: text"`, truncated
  to 80 characters with `"..."`, as before.
- Search row: `"Search..."` — or `"Search: <query>"`
  while a filter is live (truncated like a row label),
  `"Search... (no keyboard)"` without a keyboard,
  `"Search... (no filter)"` without a filter. The
  keyboard takes precedence in the label: without a
  keyboard the wearer cannot type anything at all.
- Type row / Close row: unchanged.

## Behaviour

- Clicking the Search row emits `kSearchRequested`: the
  app opens the keyboard panel. The wearer types the
  query there and submits; the app hands the submitted
  text back with `apply_search_query()` — the panel never
  types itself and never reads the keyboard's draft on
  its own, so the same keyboard serves both the Type row
  (a chat draft) and the Search row (a filter query) and
  the app always knows which one the wearer was
  answering. The submitted text is carried on the
  keyboard's `kSubmitted` event, so the app applies it
  before the draft clears.
- `apply_search_query(query)` sets the filter's query and
  emits `kSearchSet` for a non-empty query,
  `kSearchCleared` for an empty one. An empty query
  clears the filter. A query past the filter's cap is
  refused and the previous query stays live (the filter's
  own error is carried into `last_error`).
  `clear_search()` is the same as applying `""` — the
  app's in-VR / mirror-window clear path, since the
  keyboard refuses an empty submit and an empty draft
  can never clear the filter by itself.
- Clicking Search is refused without a keyboard ("no
  keyboard attached"), without a filter ("no filter
  attached"), or with an invalid filter ("filter
  invalid"). `apply_search_query()` / `clear_search()`
  refuse the same way, plus an invalid panel.
- The rows re-read live: a message that arrives while a
  filter is set shows up (if it matches) without the app
  re-running the search, and a match that prunes away
  drops out. Detaching the filter (`set_filter(nullptr)`)
  returns the rows to the unfiltered log at once; the
  filter's own query is untouched, so re-attaching it
  restores the same filtered view. Attaching an invalid
  filter is allowed — the rows fall back to the log and
  the Search row is refused until the filter is valid.
- The unread badge is untouched by all of this — the
  filter never calls `mark_read()` — so filtering cannot
  clear (or fake) the badge; `show()` still marks the
  log read while a filter is live.
- `filter_line()` reads the filter's live summary line
  for the mirror window (`"chat filter: 2 of 12 matching
  'bob'"`, `"chat filter: no filter (12 messages)"`,
  `"chat filter: invalid"`, or `""` with no filter
  attached). `search_query()` / `is_filtering()` expose
  the live query state.
- Row kinds / events gained `kSearch` and
  `kSearchRequested` / `kSearchSet` / `kSearchCleared`.

## Verification

Harness 5807 checks + 147 new = 5954 checks / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed). The new checks cover: Search-row geometry
and labels (empty, filtering, long-query truncation, no
keyboard, no filter), Search clicks (requested + the
three refusals), filtered rows (only matches, oldest
first, the cap on matches, no match at all, live arrival
and prune while filtering, the badge untouched),
`apply_search_query` / `clear_search` (set, clear,
over-long refusal keeping the previous query, no-filter
/ invalid-filter / invalid-panel refusals),
`set_filter` attach/detach, and the end-to-end path the
app will wire (laser-pointer click on the Search row,
type "hello" on the keyboard, submit, apply the submitted
text, the rows filter). The harness caught three of my
own test bugs before landing: the Search row is row 1
when a message is listed (not row 0), so the click and
label checks aimed at the message row; and a long query
that matches nothing moves the Search row to row 0, so
the truncation test now posts a matching 100-x message
first.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. Sending chat to the
grid waits on the `lp_*` chat surface in linkpoint-base
(follow-up, not a blocker); the Filament leg drawing the
panel is Windows-gated. The in-VR clear gesture (which
button clears the search from inside the headset) is
not designed yet — `clear_search()` is the app-callable
path until then.
