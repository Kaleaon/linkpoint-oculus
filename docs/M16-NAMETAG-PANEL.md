# M16.2 name-tag panel wired to the store (Dec 5, 2026)

`NameTagPanel` binds to the `NameTagOptionsStore`
(`include/linkpoint_oculus/xr_nametag_panel.h` +
`src/xr_nametag_panel.cpp`): the panel takes a
`NameTagOptionsStore*` instead of the bare
`NameTagOptions*` it used to take, so a panel click
persists exactly like an app call. This closes the
follow-up the M15.2 doc left open — the panel's clicks
and the app's calls could not be wired at once, because
the panel held the live options and the store held its
own copy, and the two would have diverged.

## Why the panel takes the store, not the bare options

The queue text for this item offered two shapes — the
panel binds to the store, or the store hands the panel
a write-through view — and the landing takes the first,
the way M15.2 landed the app on the store: only the
store's setters write through, so only a panel built
on the store can persist a click. A bare options
pointer has no save path — clicks through it mutated
in memory and silently stopped persisting, which is
exactly the gap this item closes — and a second
write-through view would be a second interface over
the same three setters, drifting from the one the app
already uses. The bare-options constructor is gone on
purpose, not kept alongside: keeping it would leave
the footgun in place for the next caller, and nothing
in the repo constructed the panel on bare options
except the harness, which now builds on a store. The
panel still reads the live options for its labels, but
only through the store (`store()->options()`, read-only
— the panel never mutates through that pointer), and
every mutation goes through the store's setters.

## The wiring

- **Every row's action is a store call** — show tags
  toggles through `set_show_tags()`, the distance
  cycles through `set_max_distance_m()`, the highlight
  toggles through `set_speaking_highlight()`, reset
  through `reset()`. The store's setters call the
  options' setters (which emit the one
  `kSettingChanged` / `kReset` event) and then save,
  so the panel's `forward_events()` still copies
  exactly that click's events from the store's options
  — one event per click, the same shape as before,
  and the file already holds the new choice by the
  time the event is read.
- **The panel and the app agree because they share the
  one store** — the app's `set_nametag_*` calls and
  the panel's clicks both land in the store's options
  and both write the same file, so an app set shows in
  the panel's labels on the next read and a panel click
  shows in the app's `nametag_*` reads, with no second
  copy to drift. A refused click (hidden panel, null
  store, non-finite coordinates) leaves the store and
  the file exactly as they were, the way a refused app
  set does.
- **No session, no clock** — the panel's clicks need
  no session running and move no clock, the way the
  app's name-tag calls never did: the options are
  process state, and a click is a settings change, not
  a frame event. A stop never touches the store, so a
  click's choice survives logout the way an app call's
  does.

## What is NOT here

- Any change to the options, the store, or the app
  calls: the (0, 1000] cutoff range, the distance cycle
  (8 / 16 / 32 / 64 m), the 17-significant-digit file
  round-trip, the fixed three-line order, and the
  write-through save are all M10.7 / M11.2 / M15.2's,
  unchanged, and the app's calls are untouched.
- The Win32 leg: the leg constructing the store at
  startup and painting the tag rows is still
  Windows-gated, and the Filament leg drawing the tags
  is still Windows-gated. The leg now hands the panel
  the same store it hands the app — one store, two
  writers, no divergence — instead of handing it the
  store's options.
- The mirror window's name-tag rows, which still drive
  the options by hand today: they are the same two
  calls the panel and the app now make, so the three
  paths agree; the window's switch to the app calls is
  the next chunk (Windows-gated).
- No `lp_*` surface is involved: the options change
  what the shell draws, never what the grid sees.

## Verification

Harness section "M16.2 name-tag panel wired to the
store" in `tools/probe_harness.cpp`, plus the
M10.7 panel blocks rebuilt on a store: the clicks
persist (hide, distance cycle, and highlight all land
in the file, a fresh store over the same file reads
them back, a reset click puts the file back on the
defaults in the fixed three-line order); the panel
and the app agree (an app set of 16.5 m shows as
"Tag distance: 16 m" in the panel, a panel cycle
from 16.5 m lands 32 m in the app's reads and the
file, an app hide shows as "Name tags: hidden" in
the panel, a panel show lands in the app's reads);
the in-memory case (no path, no file, clicks still
run and land in the store); the refusal case (a
hidden click and a null-store click both leave the
file exactly as it was). The M10.7 blocks keep their
old coverage — geometry, row map, labels, event
names, click actions, refusals, `handle_ui_event` —
on the store instead of the bare options.

Harness 8649 checks, 0 failures (30 new).

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset
and a real panel click.
