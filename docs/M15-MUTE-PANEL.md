# M15.4 mute panel owned by the app (Dec 5, 2026)

`VrApp` owns the M9.3 mute panel
(`include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`):
`unmute_avatar()` unmutes one avatar by id and
`unmute_all()` unmutes the whole set, as app calls, so
the mirror window's mute list and any Touch shortcut never
drive the panel by hand. The panel's rows still unmute
directly on a click, the way the gesture picker's rows
still start the player.

## The app calls

- **`unmute_avatar(agent_id)`** — unmute one avatar by
  id. The panel's own event is forwarded as the app's
  `kMutePanelUnmuted`, carrying the id and the name shown
  on the row (the display name when the avatar is listed,
  the id when they left). Refuses on an invalid app, with
  no mute panel wired, on an empty id, or when the avatar
  is not muted — the roster untouched, last_error from
  the panel.
- **`unmute_all()`** — unmute the whole mute set. The
  panel's own event is forwarded as the app's
  `kMutePanelUnmutedAll`, carrying the count of avatars
  unmuted. Refuses on an invalid app, with no mute panel
  wired, or on an empty mute set — the roster untouched,
  last_error from the panel.
- **Reads** — `mute_summary_line()` (the panel's own
  summary line, "" when unwired) and the `mute_panel()`
  accessor.
- **No session, no clock.** The calls do NOT require a
  session running — the mute set is local state that
  survives a drop and a reconnect, the way the mic's mute
  does — and they are not clock calls: the panel keeps no
  time, so they take no now_s and never move the app's
  clock floor. A stop never touches the panel: the mute
  set survives logout, and the next session starts with
  the same mutes.

## Wiring

The app takes an optional trailing `MutePanel*`, filled
from `VrAppPanels.mute` when the trailing argument is
null — the caller names the panel once, in the struct, and
gets both the panel registration (M13.3) and the mute
ownership; a trailing panel, when one is given, wins (the
same fill rule as the canned phrases panel, M15.3). A
wired panel must be valid — a panel on a null roster, a
bad config, or an invalid UiPanel makes an invalid app,
the way a wired canned phrases panel does.

## The panel's direct actions

The unmutes are direct actions on the panel
(`MutePanel::unmute_avatar()` /
`MutePanel::unmute_all()` in
`include/linkpoint_oculus/xr_mute_panel.h` +
`src/xr_mute_panel.cpp`), not row clicks: they work
whether or not the panel is visible — visibility gates
clicks, not the mute state — and they cover avatars past
the display cap, who have no row to click. The click path
shares the same core (`unmute_one()` /
`unmute_everything()`), so a row click and an app call
unmute identically and emit the same events. The mirror
window's mute list shows the whole set (the summary line
lists it, not just the display-capped rows), so the app
calls must reach past-cap avatars too — a click-only
path could not.

## What is NOT here

- Grid-side block / mute — that waits on the `lp_*`
  presence surface in linkpoint-base (follow-up, not a
  blocker); the shell invents no mute protocol.
- The Filament leg drawing the panel and the Touch
  shortcut that calls the unmutes — Windows-gated.
- The per-frame `refresh()` the M9.3 doc names is still
  the frame loop's job, not the app's: no panel refresh
  runs in `tick()` today, for any panel — the leg wires
  it when the panels are drawn.

## Verification

Harness section "M15.4 mute panel owned by the app"
in `tools/probe_harness.cpp`: the wired case (no-session
unmute, no clock moved), the fill-from-panels case (and
the trailing-wins case), the in-session case (including a
muted avatar who left, unmuted by id with the id as the
name), the unmute-all case (one event, the count), the
past-cap case (a one-row panel, three muted — the app
calls reach the two with no row, unmute-all counts the
whole set), the refusals (no panel, not muted, empty id,
empty set — each leaves the roster alone and emits
nothing), the hidden-panel case (a hidden panel still
unmutes — a direct action, not a click), the stop case
(the mute set survives logout, the unmutes still run with
no session, the next session starts with the same mutes),
the invalid-panel-invalid-app case, and the two new event
names.

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and a
real roster.
