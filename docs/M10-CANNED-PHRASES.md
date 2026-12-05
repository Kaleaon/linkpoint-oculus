# M10.3 canned chat phrases (Dec 4, 2026)

Quick replies in the headset: `CannedPhrasesPanel`
(`include/linkpoint_oculus/xr_canned_phrases.h` +
`src/xr_canned_phrases.cpp`) — eight fixed phrases on the
M7.1 panel pattern, so the wearer can answer without
typing on the M6 keyboard. The phrases, in display order,
are "Hello!", "Follow me", "Thank you", "BRB", "LOL",
"Yes", "No", "Goodbye!" — then a Close row. Nine rows,
0.1 m each, 0.9 m wide, centred 1.5 m in front at 1.6 m
up, facing +X like the settings, teleport, and friends
panels.

## The two targets

A phrase click goes to one of two places, chosen by
`set_target()` (the default is the draft):

- **To draft (`kDraft`)** — the phrase drops into the M6
  keyboard draft through the new `VrKeyboard::insert_text()`
  (see below), with a single space separating it from
  whatever the wearer already typed, so "meet me" +
  "Follow me" reads as two words, not one. No separator
  on an empty draft, and no doubled space after a trailing
  space the wearer typed. The wearer can then edit the
  draft on the keyboard and submit it as usual. The
  keyboard's cap still applies: a phrase that would
  overflow the draft is refused and the draft is left
  untouched, with the keyboard's error.
- **Direct send (`kSendDirect`)** — the phrase posts
  straight into the M4 chat log as a local echo
  (`from_self`, the wearer's agent id / display name, the
  click's `now_s`), the same local echo the keyboard's
  `submit_to_log()` produces, so it appears in the same
  history and the same mirror-window list as remote chat,
  in order, and counts toward the unread badge. A
  backwards clock is refused by the log, and the panel
  refuses with the log's error.

Switching targets never moves text: a half-typed draft
stays in the keyboard, a sent phrase stays in the log.

## `VrKeyboard::insert_text()`

The paste path the draft target needed, added to the M6
keyboard (`xr_keyboard.h` / `xr_keyboard.cpp`): it appends
literal text to the end of the draft. The text goes in
verbatim — the one-shot shift is neither consumed nor
applied, so a phrase keeps the case it was written in —
and one `kCharTyped` event is emitted per appended byte,
in order, so the event stream reads the same as typing
the text. It refuses empty text, a bad config, or text
that would take the draft past the cap, leaving the
buffer and the shift untouched.

## Validity and refusals

The panel is valid only on a valid `UiPanel` and at least
one usable destination: a keyboard, or a log with a valid
identity (agent id / display name non-empty, <= 128 chars
each — the chat log's rule). A log with a bad identity is
no destination at all. A click refuses a hidden or
invalid panel, non-finite coordinates or time, a `v`
outside [0, 1], a click whose target has no destination
("no keyboard for draft insert", "no chat log for direct
send", "invalid sender identity"), a phrase the keyboard
refuses, or a post the log refuses; a refused click leaves
the draft and the log alone and sets `last_error`.

Row geometry follows the family convention: a click
exactly on a row boundary belongs to the row below it
(the higher index), with the same +1e-9 epsilon as the
settings, logout, teleport, friends, region, chat,
details, mute, scope, and gesture picker panels.

## What is NOT here

- Sending a phrase to the grid — that waits on the `lp_*`
  chat surface in linkpoint-base (follow-up, not a
  blocker); the shell invents no chat protocol.
- The Filament leg drawing the panel — Windows-gated.
  Where the panel floats is Joe's call.

Custom phrases landed as M16.3 (Dec 5, 2026): the wearer's
own phrases live in a `CustomPhrasesStore` on the M6.2
pattern and merge with the fixed eight on this panel — see
docs/M16-CUSTOM-PHRASES.md.

## Verification

Harness section "M10.3 canned chat phrases" in
`tools/probe_harness.cpp`: the phrase table and names,
default panel geometry, row kinds / labels / the row_at
boundary convention (including the epsilon case), draft
inserts with the space separator (and no doubled space),
Close hiding the panel and the hidden-click refusal, the
v / coordinate / time refusals, `handle_ui_event`
wiring (hover and other-panel clicks ignored),
`insert_text()` on the keyboard itself (verbatim paste,
shift untouched, per-byte events, cap refusal), the
draft-cap overflow refusal through the panel, direct
sends as local echoes with the wearer's identity and the
unread badge, the backwards-clock refusal, target
switching both ways, draft-only / log-only panels
refusing the missing destination, bad-identity panels,
and the invalid-target refusal.

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and a
real chat feed.
