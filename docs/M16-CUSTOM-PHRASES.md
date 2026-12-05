# M16.3 custom canned phrases (Dec 5, 2026)

The follow-up the M10.3 doc left open: the phrase table was
fixed, and a wearer who wanted their own quick replies had
nowhere to put them. A `CustomPhrasesStore`
(`include/linkpoint_oculus/xr_custom_phrases.h` +
`src/xr_custom_phrases.cpp`) holds the wearer's own phrases
on the M6.2 store pattern, and the M10.3 panel merges them
with the fixed eight — added, renamed, and removed as app
calls through the panel, persisted write-through, so a
wearer's quick replies survive a relaunch the way the mic's
mute does after M16.1.

## The store

- **File:** `custom_phrases.txt`, one `phrase=<text>` line
  per custom phrase, in the order they were added, in the
  per-user app-data dir (`%LOCALAPPDATA%\Linkpoint\` on
  Windows, `~/.local/share/linkpoint/` on the Linux console
  build — the same parent as the comfort settings file). No
  secrets ever live in it — a handful of quick replies.
- **Defaults:** a missing file starts on an empty list (not
  an error). Malformed lines and unknown keys are ignored;
  a bad value leaves the list alone and never touches the
  other phrases. Every value passes the same gate the
  setters use, so the file can never smuggle in a value the
  setters would refuse. A later duplicate line for a phrase
  already loaded is ignored; the first copy wins. Lines are
  read with a trailing carriage return stripped, so a
  CRLF-edited file loads cleanly. The split is on the first
  `=`, so a phrase containing `=` loads whole
  (`phrase=a=b` is the phrase `a=b`).
- **Write-through:** every successful add / rename / remove
  saves immediately, so a crash right after adding a phrase
  still leaves it on disk. A refused call returns false,
  leaves the list untouched, and does not rewrite the file.

A phrase must pass four gates (the store is the gate, the
file is data):

- Non-empty, at most 128 bytes (the chat log's identity
  rule uses the same 128 — a quick reply is short, and 128
  sits well under the keyboard's 1024-byte draft cap, so a
  stored phrase can always be inserted).
- A single line: no `\n` or `\r` anywhere — one phrase is
  one line in the file, so a newline in a phrase would
  corrupt the list on the next load.
- Distinct: no phrase already in the list. (The panel
  additionally refuses a phrase already in the fixed eight
  — the store does not know the fixed table, and the panel
  is the one place the two lists meet.)
- At most 8 custom phrases: the fixed table holds eight,
  so eight custom phrases keep the merged panel at 17 rows.
  The cap is the landing decision, and it can be raised
  without changing the file format.

`rename_phrase(index, text)` to the text already held is a
no-op success with no rewrite; `remove_phrase(index)`
shifts the list. `last_error()` carries the refusal reason
for the panel and the app to report.

## The merged panel

The M10.3 panel takes an optional trailing
`CustomPhrasesStore*` (null when no custom phrases are
wired — the panel is then just the fixed eight + Close,
exactly as M10.3 built it). With a store wired, the rows
are the eight fixed phrases, then the custom phrases in
store order, then Close — nine rows with no customs, up
to seventeen at the cap. `row_count()` is live off the
store, `row_at()` uses it, and `refresh()` recomputes the
panel height (`row_count()` rows of 0.1 m, the M7.5
teleport panel's pattern) — the constructor calls it when
a store is wired, and a successful add / remove calls it
again, so the panel grows and shrinks with the list. The
static `phrase_for_row()` still answers the fixed table
only; the instance `phrase_at_row()` answers the merged
view (fixed rows, then the store's phrases, `""` for the
Close row). The summary line gains the customs when any
are wired: "Canned phrases: 8 phrases + 2 custom (to
draft)" — with none wired it reads exactly as before.

The panel's own add / rename / remove are direct actions,
not row clicks — they work whether or not the panel is
visible, the way the M15.4 unmutes do. They take a custom
index (0..custom_phrase_count()-1), refuse with no store
wired, and refuse a phrase already in the fixed eight, so
the merged panel never shows the same reply twice. A click
on a custom row behaves exactly like a click on a fixed
row: draft insert with the space separator, or a direct
send as a local echo, under the same target.

## The app calls

`VrApp` owns the custom phrases through the panel it
already drives (M15.3) — no new wiring: the store arrives
inside the panel, the way the gesture player arrives
inside the picker (M14.6).

- **`add_custom_phrase(text)`** — through the panel's
  store, persisted write-through, the panel growing by one
  row. Emits the app's own `kCustomPhraseAdded`, carrying
  the phrase and the new phrase's custom index (the panel's
  add emits nothing itself).
- **`rename_custom_phrase(index, text)`** — through the
  panel's store, persisted write-through. Emits
  `kCustomPhraseRenamed`, carrying the new phrase and the
  index. A rename to the text already held is a no-op
  success with no event, the way a scope set that changes
  nothing is.
- **`remove_custom_phrase(index)`** — through the panel's
  store, persisted write-through, the panel shrinking by
  one row. Emits `kCustomPhraseRemoved`, carrying the
  removed phrase (read before the call, since it is gone
  after it) and the index.
- **`custom_phrases()`** — the store's list, or empty
  when no panel is wired or the panel has no store.
- **`use_canned_phrase(row, now_s)`** — rows now run
  0..phrase_row_count()-1: the eight fixed phrases, then
  the custom phrases in store order. The row range is
  checked against the panel's own `row_kind()` now, and the
  row-centre `v` against the panel's live `row_count()`,
  so the app never reimplements the row geometry. The
  Close row (the last row) still refuses, the same way a
  row outside the table refuses.

The add / rename / remove do NOT require a session
running — the phrase list is a preference that survives
logout, the way the name-tag options do — and they are
not clock calls: the store keeps no time, so they take no
`now_s` and never move the app's clock floor. A stop
never touches the store: the phrases survive logout the
way the mic's mute does, and the next session starts on
the same list. A panel with no store wired refuses all
three, the way an unwired panel refuses the use calls.

## What is NOT here

- Sending a phrase to the grid — that waits on the `lp_*`
  chat surface in linkpoint-base (follow-up, not a
  blocker); the shell invents no chat protocol.
- The edit UI the wearer uses to add / rename / remove a
  phrase from inside the headset — the app calls are the
  path the mirror window and any Touch shortcut use, and
  what the in-VR editor looks like is Joe's call when
  work reaches it.
- The Filament leg drawing the panel — Windows-gated.

## Verification

Harness section "M16.3 custom canned phrases" in
`tools/probe_harness.cpp`: the caps and the default path,
the store alone (add / rename / remove, the empty /
over-long / newline / duplicate / full-list refusals, the
no-op rename, the remove shifting the list), the count cap
(the ninth refused, room after a remove), the file (exact
`phrase=` lines, reload in order, the no-op rename leaving
the file, the remove rewriting it), load robustness
(malformed lines, unknown keys, an empty phrase line, an
over-long phrase, a duplicate, `=` inside a phrase, CRLF
stripping, a file past the cap loading only the first
eight), the panel merge (row kinds / labels / the row_at
boundary convention at eleven rows, the height growing to
1.1 m and shrinking back, the summary line with customs,
a custom click into the draft with the space separator, a
custom direct send as a local echo, the moved Close row,
the fixed-duplicate refusal, rename and remove through the
panel shifting the rows and the file), the storeless panel
(nine rows, the custom calls refusing), and the app calls
(add / rename / remove before any session, the three new
event names with phrase + index, the no-op rename emitting
nothing, the refusals, a use of a custom row in-session,
the Close row refusing through the app, the phrases
surviving logout and working in the next session, the
unwired app refusing).

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and a
real chat feed.
