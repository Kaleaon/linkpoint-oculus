# M17.1 radar refresh owned by the app (Dec 5, 2026)

## What it is

`VrApp::tick` refreshes the wired M8.2 `NearbyRadar`
once per tick that passes validation, after the
session check and after the M16.6 roster prune, with
the wired `AvatarRig`'s `head_pose()`. It closes the
follow-up the M16 "Not in M16" section left open:
"The radar's own per-frame `refresh()` stays out for
the same reason — and it needs the rig's head pose,
which the app does not own yet (a rig-wiring
follow-up, not this queue)". The shape is the same as
M16.6's roster prune, with one difference the purpose
forces: the refresh needs a pose, not just a
subsystem, so the app takes the rig as well as the
radar.

## Why the refresh sits after the prune

The radar lists whatever roster it was built on, and
in practice that is the roster the app prunes. The
prune ran first on this frame, so a stale avatar the
prune just dropped is already gone from the radar's
list on this frame — the wearer never sees a stale
contact for one frame longer, and the friends panel,
the voice meter, and the name tags that read the same
roster agree with the radar, because they all read
the pruned roster. A refresh placed before the prune
would list the stale avatar once more; a refresh on a
different roster would be the caller's mis-wiring,
not something the app can detect.

## Rules

- The app takes optional trailing `AvatarRig*` +
  `NearbyRadar*` arguments, after the trailing
  `SocialRoster*`. The radar is a readout view, not a
  `UiPanel`, so it is not in `VrAppPanels` and there
  is no fill rule for it: the caller hands it as the
  trailing argument, the way the voice level meter is
  handed (M15.5). The rig fills from the first wired
  panel that holds one, in `VrAppPanels` order —
  teleport, then friends, then region, then the scope
  selector, then the avatar details panel — the
  trailing rig wins, a panel with a null rig fills
  nothing, and the search moves on. The caller names
  the rig once, in the panel, and gets both the panel
  and the radar refresh, the way the roster fills
  (M16.6). The scope selector and the avatar details
  panel fill from their trailing arguments the same
  way the struct's do, the way the roster fill does.
- A wired radar must be valid — a radar on a null
  roster or store, or with a bad config, makes an
  invalid app, the way a wired roster with a bad
  config does: the refresh would refuse every frame,
  so the mis-wiring fails closed at construction
  instead of silently never refreshing. A wired rig
  never makes an invalid app — `AvatarRig` keeps no
  invalid state and `head_pose()` refuses only a null
  out, which the app never passes — the way a wired
  mic never does.
- The refresh runs in `tick()`, after the session
  check and after the roster prune, and only on a
  successful tick — the radar is in-world state, so
  a tick with no session running refuses before any
  refresh, the way it refuses before the prune. The
  gate poll (M14.2) is the one per-frame drain that
  runs before the session check; the radar refresh is
  not an exception to that rule.
- A refused refresh never fails a frame and never sets
  the app's `last_error`: the radar keeps its last
  contact list and the refresh surfaces on the next
  frame. In practice the refusal is unreachable on a
  valid app — the rig's head pose is yaw-only, so its
  forward always projects fully onto the ground plane
  and never hits the looking-straight-up refusal, and
  the radar's config was validated at construction —
  so the branch is defensive, the way the roster
  prune's is.
- The refresh emits no events, so there is nothing to
  forward: the contact list simply is the frame's own.
  The app forwards nothing, the way it forwards
  nothing for the prune (M16.6). The leg reads
  `radar->contacts()` after `tick()`, the way it
  reads the roster's events.
- A refresh is harmless when the frame loop also
  refreshes the radar — a second refresh at the same
  head pose rebuilds the same list, the way a second
  roster prune at the same time drops nothing.

## What is NOT here

- The Filament leg drawing the radar ring is
  Windows-gated (main.cpp does not construct VrApp
  yet). No `lp_*` surface is involved: the radar
  reads the shell-side roster and store only.
- The tracked HMD pose the frame loop applies on top
  of the rig's head pose (xr_rig.h) stays the frame
  loop's: the app refreshes from the rig's pose, and
  the loop's tracked pose refines it when the loop
  refreshes by hand. The app never invents a head
  pose.
- No panel `refresh()` runs in `tick()` — the M15
  mute-panel doc names that as the leg's job, not the
  app's, and this item does not change it: the radar
  is a readout view with its own `refresh()`, not a
  panel.

## Verification

Harness section "M17.1 radar refresh owned by the app"
in `tools/probe_harness.cpp`: the wired case (an
avatar at 10 m ahead bears 0 at 10 m after one tick,
no app event), the turn case (a 90-degree rig reset
puts the same avatar at -pi/2, same distance), the
prune case (the avatar goes stale on the prune tick
and is gone from the radar's list on that same tick),
the fill case (teleport, then friends, then region,
then scope, then details, in `VrAppPanels` order;
trailing wins; the trailing scope / details fill the
same way; a null-rig panel fills nothing; no rig or
no radar anywhere reads null), the half-wired cases
(rig-only ticks fine, radar-only ticks fine with the
list never refreshed), the no-session case (the tick
refuses before any refresh), and the invalid-app
cases (a radar on a null roster and a radar with a
bad config both make an invalid app, and its start
refuses). Two of my own test bugs were caught before
landing: the prune case first passed no roster to the
app, so the app had nothing to prune and the avatar
stayed (the implementation was right — the app
prunes only the roster it resolved); and the
half-wired case shared one running session between
its two blocks, so the second start refused (each
block now runs its own session). Harness 9019 checks
/ 0 failures (67 new), all passing on the first run
after the fixes; direct g++ -Wall -Wextra clean;
three sequential ctest runs clean, no resume-fail
flake this run.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
