# M18.1 play-time line on the mirror status block (Dec 20, 2026)

## What it is

`MirrorStatus::block()` gains a seventh line, last
after voice: `play: in-world 1:23:45, total
5:01:03`, read live from a wired `SessionClock`'s
`status_line(now_s)` — the mirror-window line M8.6
always named, which the M7.3 block never carried.
Unwired, the line reads `play: no data` and the
block keeps its seven-line shape, the way every
unwired subsystem reads. `play_line(now_s)` is the
per-line accessor, in the `voice_line()` style.

## Rules

- The clock is an optional trailing constructor
  argument (10th, after roster), non-owning like
  every other subsystem pointer. Existing
  constructions are unchanged and read
  `play: no data`.
- The clock argument goes in at the VrApp-assembly
  caller when it exists — the clock lives on the
  play-time session the app already owns — not
  main.cpp. No caller wires it yet, so the live
  block still shows the placeholder until the
  assembly leg lands; painting the block in the
  mirror window is the M7.3 leg half, separate.
- Play time is never a warning: a long session is
  the wearer's business, so the line never lights
  `warning_active()` — the voice line's rule.
- `now_s` is passed to `login_line` and `idle_line`
  and now `play_line`; it is used by `idle_line`
  and `play_line` always, by `login_line` only when
  a resumer is wired.
- The session-summary block stays five lines,
  untouched. docs/M11-VOICE-LINE.md's "now six"
  lines (:41/:61) are the M11.6 record and stay as
  written; the block is now seven.

## Harness

The M7.3 / M11.6 block-exact literals gain
`\nplay: no data` (the only check-name change:
"status-null: block is seven placeholders"), plus
the `status-null: play placeholder` check and a
wired-clock block (`playline:` — clock seeded
3600 s, started at 10, block read at 17: play line
`play: in-world 0:00:07, total 1:00:07`, idle line
moved with `now_s`, warning false). See
docs/M18-APP.md for the check count.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET, and
UNVERIFIED-AGAINST-REAL-DLL — nothing here has run on
Windows or a Rift.
