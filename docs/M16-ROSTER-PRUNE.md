# M16.6 roster staleness prune owned by the app (Dec 5, 2026)

`VrApp::tick()` prunes the wired M4 roster once per
frame, so a stale avatar leaves the roster — and the
radar, the friends panel, the voice meter, and the
name tags that read it — on a frame instead of
waiting for the frame loop to remember it by hand.
The radar doc already named this as the app's job.

## What changed

- `tick()` calls `roster_->prune_stale(now_s)` once
  per successful tick, right after the M16.5 chat log
  prune and before the M14.6 gesture player tick.
- The app takes an optional trailing `SocialRoster*`.
  The roster is a readout view, not a panel, so it is
  not in `VrAppPanels` — and there is no fill rule
  yet, the queue said; the landing decision is that
  it fills from the first wired panel that holds one,
  in `VrAppPanels` order: the friends panel's roster,
  then the mute panel's, then the scope selector's,
  then the avatar details panel's. The trailing
  argument wins over every panel. The scope selector
  and the details panel fill from the already-resolved
  trailing-or-struct member, so a selector or a
  details panel handed as a trailing argument fills
  the same way the struct's does. A panel with a null
  roster fills nothing, and the search moves on.
  The caller names the roster once, in the panel, and
  gets both the panel and the prune — the way the
  scope selector and the gesture player fill
  (M14.5 / M14.6). `roster()` reads the resolved
  pointer back, null when nothing is wired.
- The meter's roster never fills — it is `const`, a
  read-only view, and `prune_stale` is a mutating
  call — and neither does the radar's, the
  resumer's, or the status's: none of them is a panel
  the app registers. The caller hands a bare roster
  as the trailing argument when no panel holds it.
- A wired roster must be valid: a roster with a bad
  config makes an invalid app, the way a wired typing
  indicator with a bad config does — the prune would
  refuse every frame, so the mis-wiring fails closed
  at construction instead of silently never pruning.
  A bad config filled from a panel makes the app
  invalid the same way.
- A refused prune never fails a frame, the way a
  refused notifier poll never does — the roster keeps
  its records and the prune surfaces when the app
  clock catches up. In practice the refusal is
  unreachable on a valid app: the only refusal is a
  bad config, which the constructor already rejects,
  and a roster driven past the app clock by hand
  simply reads as not stale (a negative age never
  exceeds `stale_after_s`), so the frame runs and
  the prune drops the avatar once the clock catches
  up past the window. The `(void)` ignore is the
  same defensive shape as the toast queue tick's.
- The prune's own events stay on the roster: the app
  forwards nothing — it owns no avatar-arrival / left
  event kind — and the leg reads `roster->events()`
  after `tick()`, the way it reads the gate's events,
  before the next tick's prune clears them. The
  prune clears the roster's events first (the
  roster's own contract), so a presence feed the
  frame loop drove between ticks is replaced by this
  frame's prune events.

## Boundaries

- The staleness boundary is the roster's own
  exclusive one (M4): an avatar whose age is exactly
  `stale_after_s` (10.0 s by default) stays, so an
  avatar last seen at 101.0 is listed at 111.0 and
  gone at 111.1. The prune drops in roster order and
  only records older than the window.
- The prune runs only on a successful tick, after
  the session check — the same placement as the toast
  queue tick and the log prune. A tick with no
  session running never reaches the roster, so no
  avatar leaves before login.
- A second prune at the same time drops nothing, so
  the call is harmless when the frame loop also
  prunes the roster.
- The readers agree because they all read the one
  roster live: the voice meter reads silence for a
  pruned avatar (`level_of` -1.0), the chat scope's
  Whisper target reads not-ready once its avatar
  left, and the name-tag read takes the roster as a
  parameter, so the leg passes the pruned one. A
  remote typer who left still expires by the typing
  indicator's own timeout; the leg clears it early
  by reading the roster's `kAvatarLeft` after
  `tick()`, the way it already does for the friends
  panel.
- The mute set survives the prune: a muted avatar
  who leaves and comes back is still muted, the way
  `remove_presence` already kept it.

## Verification

Harness section `approsterprune` (72 checks): an
avatar lives exactly at the 10 s window and is gone
just past it, with the roster carrying the
`kAvatarLeft` and the app emitting nothing; the
fill precedence — trailing wins, then friends, then
mute, then the scope selector, then the avatar
details panel, with the trailing selector and the
trailing details panel filling the same way, and
nothing wired reading null; the prune following the
fill, so only the resolved roster drops its stale
avatar while another panel's roster keeps its own;
a speaking avatar's prune carrying
`kSpeakingStopped` then `kAvatarLeft` in order, with
the voice meter reading the live level before the
prune and silence after it; a roster driven past the
app clock by hand holding its avatar behind the
clock and pruning once the clock catches up; a tick
with no roster wired pruning nothing; and a bad
config making an invalid app, both as the trailing
argument and filled from a panel. Harness total
8952 checks, 0 failures.

No pre-existing check broke: no ticking app section
wired a roster before this item, so nothing ever
depended on a stale avatar lingering past a tick —
the `apprsy` / `appgate` / `appgesture` / `apptyping`
apps all build on empty `VrAppPanels` with no
trailing roster.

## Still open

- The Filament leg drawing the radar, the friends
  panel, and the name tags stays Windows-gated — the
  panels read the same roster, so they simply stop
  seeing pruned avatars.
- M16 is now complete (M16.1–M16.6). The next run
  scopes M17 the way M15.1 scoped M15 and M16.1
  scoped M16 — the next layer of deferred
  follow-ups — or picks the next item the queue
  names.

All of it is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run
proves it against a real headset.
