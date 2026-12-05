# M10.5 chat log search / filter (Dec 4, 2026)

`ChatLogFilter` — a filter view over the M4 `ChatLog`, so the
wearer can find a message in a busy nearby-chat history
without taking the headset off. This is the logic half only:
the class, its harness section, and this doc. The Filament leg
that draws the filtered rows is the Windows-gated next
chunk; the in-VR text entry for the query itself (the M6
keyboard, wired to a Search row on the M9.1 chat panel)
landed as M11.4 (Dec 4, 2026) — see docs/M11-CHAT-SEARCH.md.

## What it does

- **Matching** — the query is a case-insensitive substring
  (ASCII fold, A-Z to a-z, the same fold as the M5.5 directory
  search) over the sender's display name plus the message text,
  joined as "Name text" — the M9.1 chat panel's row label
  without its colon, so a filter hit is always a row the wearer
  recognises. A query matching the name alone, the text alone,
  or spanning the join ("alice hello") all hit.
- **Newest first** — `filtered()` returns the matches newest
  first, so the most recent match is the one the wearer sees
  first. With no filter set it returns the whole log, newest
  first.
- **Empty query clears the filter** — every message matches.
  There is no "list everything" refusal here (unlike the M5.5
  directory search): the log is capped at 100 messages by the
  M4 config, so showing all of it is a panel, not a flood. Any
  other query is matched literally — a whitespace-only query
  matches any message whose joined string contains that
  whitespace, which is all of them, since the join always
  carries the separator space.
- **Live, not snapshotted** — `filtered()` re-reads the log on
  every call, like the chat panel re-reads its rows, so a
  message that arrives or prunes away after the query was set
  shows up or drops out without the app re-running the search.
  The filter keeps no copy of the messages.
- **The unread badge is untouched** — the filter never calls
  `mark_read()` and never touches the log's read watermark, so
  filtering cannot clear (or fake) the badge; a message that
  arrives while a filter is set still increments the unread
  count exactly as it would unfiltered.
- **Local echo** — a message the wearer sent matches on its
  stored display name, not on the "You:" label the chat panel
  paints for it. Searching "you" finds nothing; searching the
  wearer's name finds their own lines.
- **Refusals** — a query past `max_query_chars` (default 128,
  valid range 1–512) is refused and the previous query survives
  it. An invalid filter (null log, bad config) refuses every
  call. A refused call leaves the query untouched and sets
  `last_error`.
- **Mirror window** — `summary_line()` reads "chat filter: 3
  of 12 matching 'bob'" while filtering, "chat filter: no
  filter (12 messages)" when the filter is clear (singular
  "1 message"), and "chat filter: invalid" for an invalid
  filter.

## Files

- `include/linkpoint_oculus/xr_chat_filter.h` +
  `src/xr_chat_filter.cpp` (new)
- `tools/probe_harness.cpp` (M10.5 section)
- `CMakeLists.txt` (new source)
- `docs/M10-CHAT-FILTER.md` (this file)
- `docs/M10-POLISH.md` + `docs/SCOPE.md` (M10.5 checked)

## Verification (Linux)

- probe_harness: 5347 checks / 0 failures (106 new, all
  passing on the first run). Direct g++ -Wall -Wextra clean;
  CMake + ctest clean.
- Caught while writing the tests, before the first harness
  run: the first draft joined name and text as "Name: text"
  (the panel label verbatim), under which a spanning query
  like "alice hello" could never match — the join is now
  "Name text", and the spanning-query test proves it. The
  harness would have failed the spanning test under the old
  join.

## Not in this chunk

- Sending chat to the grid waits on the `lp_*` chat surface
  in linkpoint-base (follow-up, not a blocker).
- The Filament leg drawing the filtered rows is
  Windows-gated. The Search row + M6 keyboard wiring on
  the chat panel landed as M11.4 (Dec 4, 2026) — see
  docs/M11-CHAT-SEARCH.md.
- Everything here is UNVERIFIED-ON-WINDOWS /
  UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
  against live grid data.
