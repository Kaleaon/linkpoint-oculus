# M17.6 friends panel mute toggle (Dec 20, 2026)

## What it is

The decision the M8.3 doc deferred — "No mute toggle
on the panel: the queue asked for the mute *state* in
the label and click-to-face; toggling mute from the
panel is a later decision, not smuggled in here". The
decision is yes. `VrApp::toggle_mute()` toggles the
details panel subject's local mute and
`VrApp::mute_avatar(agent_id)` mutes that subject by
id, forwarding the panel's `kMuted` / `kUnmuted` as
the app's `kAvatarMuted` / `kAvatarUnmuted` (event
kinds 30 / 31, carrying id + name), so the mirror
window can print "Muted Ada". It is the last M17
item; the M17 queue is now complete.

## Why the details panel, not a friends-row zone

The queue text said "a row action on the friends
panel", corrected here the way M17.3/M17.4 corrected
theirs. Each friends row already spends its one
action on the face turn, and the toggle already
existed one click away: the M9.2 details panel's mute
row, which the M13.2 chain opens from the friends
click. The literal alternative — a u-zone split of
the friends row (left faces, right toggles) — breaks
on a seam fact: the `UiPointer` click event carries
the **release** u/v, not the press u/v (the press
position is stored but never emitted). A wearer who
presses on the face zone and drifts across the zone
boundary before releasing would mute instead of
facing, or the reverse. Making the split safe needs
a seam change (emit the press u/v, or require press
and release in the same zone) for a ~0.18 m target
with no visible affordance. Option B — the app owns
the existing details toggle, the M15.4 pattern —
needs no convention break, no seam change, and no
new input idiom.

## Rules

- Roster-local only, the way the details toggle and
  the mute panel already are. Grid-side block / mute
  still waits on the `lp_*` presence surface; the
  shell invents no mute protocol.
- `AvatarDetailsPanel::toggle_mute()` is new: the
  mute row's action as a direct call. It works
  whether or not the panel is visible (the subject
  survives Close) and after the subject left —
  pre-muting an absent id sticks (the M4 rule). From
  the friends panel a left avatar has no row, so it
  cannot be toggled there; from the details panel it
  can. That asymmetry is the design, not a bug.
- `mute_avatar(id)` refuses a non-subject id and an
  already-muted subject, roster untouched — it is
  the focused avatar's mute, not a general mute-by-id
  (the M15.4 `unmute_avatar(id)` stays the general
  unmute, through the mute panel).
- Muting a speaking avatar stops its speaking (the
  roster rule); the friends label never shows both
  markers.
- Neither call requires a session and neither is a
  clock call, like the M15.4 unmutes: the mute set
  survives a drop, a reconnect, and logout. A stop
  never touches it.
- A details row click's own `kMuted` / `kUnmuted` is
  not forwarded by the app — the leg reads the panel
  directly, the way it reads the friends panel's
  `kFaced` before answering it. Only the app calls
  forward.

## Harness

Section `appfriendsmute` in `tools/probe_harness.cpp`:
toggle on / off (roster state, forwarded id + name,
friends label, details row label, no clock moved),
`mute_avatar` subject / non-subject / already-muted
refusals, speaking avatar muted, toggle after leave
+ mute surviving stop / restart, no-panel refusals.
See docs/M17-APP.md for the check count.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET, and
UNVERIFIED-AGAINST-REAL-DLL — nothing here has run on
Windows or a Rift.
