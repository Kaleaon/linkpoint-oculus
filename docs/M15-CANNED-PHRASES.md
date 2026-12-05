# M15.3 canned phrases owned by the app (Dec 5, 2026)

`VrApp` owns the M10.3 canned phrases
(`include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`):
`use_canned_phrase()` applies a phrase row as an app call
— the phrase drops into the M6 keyboard draft, or posts
straight to the M4 chat log as a local echo, whichever
target the panel holds — and `set_canned_phrase_target()`
switches the target as an app call, so the mirror window's
quick replies and any Touch shortcut never drive the panel
by hand. The panel's rows still drive it directly on a
click, the way the gesture picker's rows still start the
player.

## The app calls

- **`use_canned_phrase(row, now_s)`** — rows 0..7 only
  (the fixed phrases; since M16.3 the custom rows follow
  them — rows 0..phrase_row_count()-1 — see
  docs/M16-CUSTOM-PHRASES.md).
  It clicks the row's centre (v = 1 − (row + 0.5) / 9, u =
  0.5) through the panel's own `handle_click()`, so the
  app never reimplements the row geometry: the centre
  sits half a row from every boundary, and the panel's
  row_at convention lands on the row whatever the binary
  rounding. The panel's own events are forwarded as the
  app's (`kCannedPhraseInserted` / `kCannedPhraseSent`,
  carrying the phrase and the time). The Close row (8)
  is not a phrase: it refuses here — the panel closes
  through the panel manager, not through a phrase call —
  the same way a row outside the table refuses. A hidden
  panel, a target with no destination, a phrase the
  keyboard refuses past the draft cap, or a post the log
  refuses all refuse with the panel's error, leaving the
  draft and the log untouched. Requires a session
  running — a phrase is the wearer speaking in-world —
  and is a clock call: it takes a now_s, refuses a
  non-finite or backwards clock, and moves the app's
  clock floor on success, the way `play_gesture()` does.
- **`set_canned_phrase_target(target)`** — the draft or
  the direct send, as an app call. The app emits one
  `kCannedPhraseTargetChanged` carrying the target after
  the call (the panel emits nothing on a switch); a
  switch to the target already held is a no-op success
  with no event, the way a scope set that changes
  nothing is. Switching never moves text: a half-typed
  draft stays in the keyboard, a sent phrase stays in
  the log. It does NOT require a session running — the
  target is a preference that survives logout, the way
  the name-tag options do — and is not a clock call: it
  never moves the app's clock floor.
- **Reads** — `canned_phrase_target()` (the panel's
  target, kDraft when no panel is wired),
  `canned_phrases_summary_line()` (the panel's own
  summary line, "" when unwired), and the
  `canned_phrases()` accessor.

## Wiring

The app takes an optional trailing `CannedPhrasesPanel*`,
filled from `VrAppPanels.canned_phrases` when the trailing
argument is null — the caller names the panel once, in the
struct, and gets both the panel registration (M13.3) and
the phrase ownership; a trailing panel, when one is given,
wins (the same fill rule as the gesture player from the
picker, M14.6). A wired panel must be valid — a panel on
an invalid UiPanel or with no usable destination makes an
invalid app, the way a wired notifier or dispatch does.

## Session behaviour

A stop never touches the panel: the target the wearer
picked survives logout, and the draft is cleared by the
keyboard disarm (M13.6). The panel needs no per-frame
work — there is nothing to prune — so `tick()` does not
touch it.

## What is NOT here

- Sending a phrase to the grid — that waits on the `lp_*`
  chat surface in linkpoint-base (follow-up, not a
  blocker); the shell invents no chat protocol.
- The Filament leg drawing the panel and the Touch
  shortcut that calls `use_canned_phrase()` —
  Windows-gated.

Custom phrases landed as M16.3 (Dec 5, 2026): the wearer's
own phrases live in a `CustomPhrasesStore`, merge with the
fixed eight on the panel, and are added / renamed / removed
as app calls through the panel — `use_canned_phrase()` now
takes rows 0..phrase_row_count()-1, not just 0..7 — see
docs/M16-CUSTOM-PHRASES.md.

## Verification

Harness section "M15.3 canned phrases owned by the app"
in `tools/probe_harness.cpp`: the wired case, the
fill-from-panels case (and the trailing-wins case), the
draft case (two phrases join with the space separator),
the target switch (no session, no clock, no-op repeat,
invalid target), the direct-send case (a local echo with
the wearer's identity, unread badge), the refusals (no
panel, no session, bad rows including Close, NaN /
backwards clock, hidden panel, draft-cap overflow),
the destination cases (log-only refuses a draft insert
and sends direct; keyboard-only refuses a direct send),
the stop case (the target survives logout, a use after
the stop refuses, the next session uses phrases again),
the invalid-panel-invalid-app case, and the four new
event names.

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and a
real chat feed.
