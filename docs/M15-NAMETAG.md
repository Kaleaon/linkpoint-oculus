# M15.2 name-tag options owned by the app (Dec 5, 2026)

## What it is

`VrApp` takes an optional trailing `NameTagOptionsStore*`
and owns the M10.7 options through the M11.2 store:
`set_nametag_show_tags()` / `set_nametag_max_distance_m()` /
`set_nametag_speaking_highlight()` / `reset_nametag_options()`
as app calls, so the settings panel's name-tag rows and the
mirror window never drive the options by hand, and
`nametag_tag_state_for()` as the app read the Filament leg
calls once per avatar per frame, on the M10.7 contract.
It closes the follow-up the M10.7 / M11.2 docs left open:
the options used to live in memory only in the app's hands
(or persisted only when something drove the store by hand)
— now the app's calls are the persisted calls, and the
wearer's tag choices survive a relaunch the way the comfort
settings do.

## Why the app takes the store, not the bare options

The queue text for this item named a bare
`NameTagOptions*`. That does not work, and the
implementation corrects it: the store owns the options
(M11.2) and its setters are the only write-through path —
a bare options pointer has no save path, so app calls
through it would mutate in memory and silently stop
persisting, which is exactly the gap this item closes.
Taking the store is also the M15.6 parallel:
`DiagnosticsPrefs*` is the persistence holder for the
auto-send toggle, and `NameTagOptionsStore*` is the
persistence holder for the tag options. The store is
constructed by the leg at startup (which loads the file),
and every app call goes through the store's setters, so
every change is written through at once. The queue text's
persistence clause — "the M11.2 store loads at startup
and saves on every change" — is true of this wiring and
would be false of the bare-options wiring.

## Why the calls need no session (and move no clock)

The options are process state, not session state — the
tags are read before login and after logout — so the
calls do not require a session running, the way the mic
calls do not. A stop never touches them: the wearer's tag
choices survive logout the way the mic's mute does, and
the next session starts on the choices the wearer last
picked. They are not clock calls either: the options keep
no time, so they take no `now_s` and never move the app's
clock floor — the frame loop's tick already validates the
clock, and a settings change is not a frame event.

## Rules

- The options' own events are forwarded as the app's —
  `kNameTagSettingChanged` / `kNameTagReset`, carrying the
  setting name and the new value (bools as 0 / 1), in the
  options' own order. The options emit on every successful
  set, even a set of the value already held, so the app
  forwards that too: the options are the authority on what
  changed, and the app never second-guesses them. A refused
  set leaves the options untouched, the file unwritten, and
  `events()` empty, with `last_error` from the options.
- The reads never require a session either:
  `nametag_show_tags()` / `nametag_max_distance_m()` /
  `nametag_speaking_highlight()` / `nametag_is_default()`
  read the store live, and fall back to the M10.7 defaults
  (shown, 32 m, highlight on, default) when no store is
  wired — nothing recorded means nothing hidden. A wired
  store is always valid — it keeps no invalid state and its
  setters gate every value — so a wired store never makes
  an invalid app, the way a wired mic never does.
- `nametag_tag_state_for()` is the M10.7 application half
  as an app read: visible is show_tags AND the roster's
  tag visibility at this cutoff; highlighted is visible
  AND speaking_highlight AND the avatar speaking. It
  refuses a null `out`, an unknown agent id, or bad head
  args — leaving `*out` untouched and setting `last_error`
  — and with no store wired. Hidden tags hide everything,
  even an unknown id, and that is not an error, the way
  the options themselves treat it.
- `reset_nametag_options()` restores every option to its
  default and persists that, forwarding the options'
  `kReset` as the app's `kNameTagReset` (an empty setting,
  value 0). It refuses only on an invalid app or with no
  store wired.

## What it does not do

- It does not change the options, the store, or the panel:
  the (0, 1000] cutoff range, the 17-significant-digit file
  round-trip, the fixed three-line order, and the
  write-through save are all M10.7 / M11.2's, unchanged,
  and the panel still emits its own events on a click.
- It does not wire the panel to the store: the panel
  takes a `NameTagOptions*` and the store exposes its
  options read-only, so the leg cannot point the panel at
  the store's live options without breaking write-through.
  Until that follow-up lands, the panel's clicks and the
  app's calls must not be wired at once — two writers on
  one options object would diverge, the panel's clicks
  never reaching the file. The follow-up is the leg's: the
  panel takes the store (like the app), or the store gains
  a panel-safe write path.
- It does not touch the Win32 leg: the leg constructing
  the store at startup and painting the tag rows is still
  Windows-gated, and the Filament leg drawing the tags is
  still Windows-gated. No `lp_*` surface is involved: the
  options change what the shell draws, never what the grid
  sees.

## Verification

Harness section `appnametag` in
`tools/probe_harness.cpp`: the wired case (a fresh app keeps
the store and reads the defaults, a quiet avatar in view
reads visible, not highlighted); the sets (each forwards
its setting-changed event and the file, read back, holds
exactly what the app set — show_tags=0, 16.5 m,
speaking_highlight=0 — and a repeat set of the value
already held still emits); persistence (a fresh store
built on the same path — the shape of the leg constructing
it at startup — loads exactly what the app saved, and a
fresh app on that store reads it too); reset (one
kNameTagReset, defaults restored, the file back to
defaults); the tag state through the app (40 m hidden at
the default 32, visible at 64; a speaking avatar
highlighted while the highlight is on, not highlighted
with it off; hidden tags hide everything, even an unknown
id, with no error; an unknown id with tags shown refuses
with `*out` untouched; null out and bad head args refuse);
the no-session case (the calls run before the first start
and after logout, the choices survive a stop, the sets
never move the app clock); refusals (no store wired — the
calls refuse and the reads fall back to the defaults; an
invalid app refuses; 0 / negative / NaN / 1001 m refuse
with the options and the file untouched, and 1000 m is
the largest cutoff the options take). Harness total rises
from 8170 to 8259 checks (89 new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
