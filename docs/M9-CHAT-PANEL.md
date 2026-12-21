# M9.1 in-VR chat panel (Dec 4, 2026)

`ChatPanel` — the M4 chat log as rows on the M7.1 panel
pattern, so the wearer can read nearby chat and reply
without taking the headset off. It wires the M4 `ChatLog`
(xr_chat.h) to the M6 `VrKeyboard` (xr_keyboard.h) through
one `UiPanel` (xr_ui.h).

## Rows

Top to bottom, read live from the log every time they are
needed:

- Rows 0..N-1: the log's most recent messages, in arrival
  order (oldest first at the top — the newest message sits
  just above the Search row), at most `max_rows` of them
  (default 10). A message that pruned away after the panel
  opened simply stops being a row. While a filter query is
  live (M11.4) these are the filter's most recent matches
  instead, in arrival order — see docs/M11-CHAT-SEARCH.md.
- Third-to-last row: Search — asks the app to open the
  keyboard for a filter query (M11.4).
- Second-to-last row: Type — asks the app to open the
  keyboard panel.
- Last row: Close — hides the panel.

The panel height follows the live row count (0.1 m per
row); `refresh()` recomputes it, the frame loop calls it once per
frame, and the constructor calls it once. Row labels and
clicks always read the live log.

## Labels

- Message rows: `"Name: text"` for a remote message,
  `"You: text"` for a local echo, truncated to 80
  characters with `"..."` when longer.
- Search row: `"Search..."` — or `"Search: <query>"`
  while a filter is live, `"Search... (no keyboard)"`
  without a keyboard, `"Search... (no filter)"` without a
  filter (M11.4).
- Type row: `"Type..."` — or `"Type... (no keyboard)"`
  when the panel was built without a keyboard.
- Close row: `"Close"`.

## Behaviour

- Clicking a message row is refused — messages are
  read-only, like the region panel's rows.
- Clicking the Search row emits `kSearchRequested`: the
  app opens the keyboard panel, the wearer types the
  query and submits, and the app hands the submitted
  text back with `apply_search_query()` (M11.4).
- Clicking the Type row emits `kTypeRequested`: the app
  opens the keyboard panel (the keyboard is the M6 object;
  the panel never types itself). The wearer types there
  and submits; `submit_to_log()` posts the draft to this
  same log as a local echo, and the next `refresh()` shows
  it as the newest row. Without a keyboard the Type click
  is refused with `last_error` set.
- Clicking Close hides the panel and emits `kClosed`.
- `show()` makes the panel visible and marks the log read
  (`log.mark_read()`), so the unread badge clears the
  moment the wearer sees the messages — the same contract
  as opening a chat window on the flat viewer. Showing an
  already visible panel still marks read and still emits
  `kOpened`.
- `unread_badge()` reads the live log (`"3 unread"`, or
  `""` when nothing is unread) for the mirror window and
  for whatever in-headset badge the Filament leg draws.
- `draft_line()` reads the keyboard's live draft (`"Draft:
  hello"`, or `""` when there is no keyboard or no draft).
- `filter_line()` reads the filter's live summary line
  for the mirror window (M11.4).
- `summary_line()` for the mirror window: `"chat: N
  messages (M unread)"`.
- `row_at()` uses the family's `+1e-9` epsilon — a click
  exactly on a row boundary belongs to the row below it
  (see M7.5 / M7-ROW-AT.md).

## Verification

Harness 3658 checks + 145 new = 3803 checks / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed). The end-to-end check runs the whole path
the app will wire: post a message, aim the laser pointer
at the Type row (ray through the panel centre), press and
release, the panel asks for the keyboard.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. Sending chat to the
grid waits on the `lp_*` chat surface in linkpoint-base
(follow-up, not a blocker); the Filament leg drawing the
panel is Windows-gated.
