# M13.2 friends panel → avatar details open chain (Dec 4, 2026)

The app owns the open chain from the M8.3 friends panel
to the M9.2 avatar details panel. Until now the chain
was two halves with no join: the friends panel turned
the rig and emitted kFaced, and the details panel
offered `open_from_friends_event()` taking a kFaced
event straight off it — but nothing called it, and
nothing kept the one-open invariant while the open
happened, so the frame loop would have had to open
the details panel by hand and remember to close the
friends panel itself. This item closes that gap:
`VrApp` takes an optional `AvatarDetailsPanel*`
(trailing, after the summary — existing call sites
are unaffected) and opens the details panel for the
faced avatar through the panel manager.

## What the app does

- **The open.** `open_avatar_details(event)` opens the
  details panel for the avatar a friends-panel click
  just faced. The kFaced event carries the agent id
  across the open the way the M11.1 router carries
  the object across the menu — the app does not look
  the avatar up itself, it hands the event to
  `details->open_from_friends_event(event)`, which
  refuses anything that is not a kFaced event or an
  avatar the roster no longer lists. The caller that
  already owns the event (the frame loop, driving the
  friends panel's click) calls this in the same place
  — the app does not watch the friends panel, it is
  told.
- **Order.** The details panel opens first, so the
  subject is set before the manager is touched: a
  refusal (the avatar left the roster since the
  click) leaves the friends panel open and the
  manager untouched. Then the manager opens
  `kAvatarDetails`, so the friends panel closes and
  the details panel is recorded as the open one —
  the manager's kClosed (friends) comes before its
  kOpened (details), and the details panel's own
  kOpened carries the agent id and display name.
  Re-facing for another avatar replaces the subject;
  re-facing for the same avatar re-reads the roster
  live and still emits kOpened.
- **Registration gate.** With a manager wired the
  details panel must already be registered with it
  before anything opens — registration is M13.3's
  job — so an unregistered id refuses before
  anything opens, rather than opening outside the
  manager and breaking the one-open invariant. With
  no manager wired the details panel opens directly
  and the friends panel stays as it was: the
  invariant needs the manager, and an unwired app
  does not pretend otherwise.
- **Refusals.** `open_avatar_details` refuses on an
  invalid app, with no details panel wired, with no
  session running, on a non-kFaced event, or when
  the details panel refuses the event — the panels
  untouched, last_error set. It is not a clock call:
  it never moves the app's clock floor, and it emits
  no app event (the details panel's own kOpened and
  the manager's kClosed / kOpened carry the open).
  The manager-open refusal after a successful
  details open is unreachable in practice (open's
  only refusals are kNone and unregistered, and the
  registration gate already passed) — if it ever
  fired, the details panel is closed again so the
  call leaves everything as it was.

## Wiring rules

- The details panel is optional, like the resumer,
  the panel manager, the mirror status, and the
  summary: an unwired app runs fine and the open
  refuses. A null details panel does not invalidate
  the app.
- The face turn stays the friends panel's — it
  already turned the rig when it emitted kFaced, so
  the app never touches the rig here. The turn stays
  local only until the core agent-update path
  exists, exactly the M3 rig's caveat.
- The mute toggle on the details panel stays local
  only until the `lp_*` presence surface exists —
  the app carries the id across the open, it does
  not invent a grid-synced mute.

## Harness

90 new checks (`appface:`), 7202 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7183 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers the wired app through the manager
(the open refused before the session starts, the
friends click facing Ada with yaw 0, the open showing
the details panel for "a1" / "Ada" with "Distance:
10.0 m" while the manager closes friends then opens
details and the app emits no event and the clock floor
stays at 100 s, the re-face switching the subject to
Bo with the rig at yaw 90, a kClosed event refused
with Bo still open, Ada leaving between the click and
the open refused with the roster's error and the
friends panel still open, an unknown id refused, and
a good event refused after the stop with the panels
untouched), the manager with details unregistered
(the open refused before anything opens), no manager
wired (the details panel opens directly and friends
stays visible), no details panel wired (the open
refuses in-session with friends still current), and
the invalid app (null play-time — the open refused,
details hidden).

## What is NOT here

- Panel registration owned by the app is M13.3 —
  until it lands, the caller registers the panels
  with the manager before handing the app over, and
  the registration gate above is what keeps an
  unregistered open from slipping through.
- The Win32 leg painting the panels is
  Windows-gated (main.cpp does not construct VrApp
  yet). The open chain is the app's to drive;
  drawing the panels is the leg's.
- The face turn is not sent to the grid — that waits
  on the core agent-update path, which does not exist
  in linkpoint-base yet (follow-up, not a blocker).
  The mute toggle is not grid-synced either — that
  waits on the `lp_*` presence surface. No `lp_*`
  surface is involved.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
