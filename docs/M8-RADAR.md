# M8.2 nearby radar (Dec 4, 2026)

The wearer is in a headset and cannot glance at a desktop:
the shell has to tell them what is around them and where it
is, without a panel open. `NearbyRadar`
(`include/linkpoint_oculus/xr_radar.h` +
`src/xr_radar.cpp`) is the logic half: it reads the two
things the shell already holds — the M4 `SocialRoster`
(nearby avatars) and the M5.5 `LandmarkStore` (the wearer's
named places) — and turns them into one nearest-first
contact list, each contact a facing-relative bearing and a
ground-plane distance from the rig's head pose.

## Rules

- Two contact kinds — avatar / landmark — named by
  `radar_contact_kind_name()` ("avatar", "landmark";
  "unknown" for anything else).
- `refresh(head_position, head_orientation)` rebuilds the
  list from the live roster + store at the given head pose
  (the rig's `head_pose()` output: feet + eye height, yaw
  as a quaternion about +Z — or the tracked HMD pose the
  frame loop applies on top of it). The roster and the
  store are the app's, held as non-owning pointers, like
  the teleport panel; the app calls `refresh()` once per
  frame, so an avatar that moved, left, or was muted, and
  a landmark added or removed, all show up on the next
  refresh. The roster's staleness prune is the app's job
  (`prune_stale` once per frame) — the radar lists
  whatever the roster currently holds.
- Bearing — radians in (-pi, pi], 0 = straight ahead,
  positive = to the right. Forward = q\*(1,0,0), right =
  q\*(0,1,0), both projected onto the ground plane; a
  contact at the wearer's own x,y has bearing 0. The
  bearing follows the head yaw: at yaw +90 the wearer
  faces +Y, so +Y is ahead and +X is to the left.
- Distance — ground-plane metres (z ignored: a radar is a
  top-down view), clamped to `max_range_m` (default 64 m,
  configurable 0 < range <= 1000 m), so a contact at or
  beyond the range sits on the ring edge instead of off
  the display. Ordering is nearest first by the UNCLAMPED
  ground distance, so two contacts past the range still
  order by how far they really are; ties break by id.
- `max_contacts` (default 32, 1–512) caps the list,
  nearest first — the cap is a display limit, not a
  roster limit, and never drops a near contact for a far
  one.
- Avatars carry their speaking state and local mute state
  from the roster; landmarks carry speaking false and
  muted false.
- `refresh()` refuses a null / non-finite head position or
  orientation, an invalid radar (null roster / store / bad
  config), or a head orientation whose forward projects
  to ~nothing on the ground plane — the wearer looking
  straight up or down has no facing to measure a bearing
  against. A refused refresh leaves the contact list
  alone and sets `last_error()`. A zero-norm quaternion
  reads as the identity, per the xr_math seam rule.

## What the harness proved

- 136 new checks / 0 failures (harness 2930 total): kind
  names, config validation (range 0 / 1001 refused, 1000
  allowed; cap 0 / 513 refused, 512 allowed), invalid
  radars (null roster, null store, bad config) refusing
  every refresh, the four cardinal bearings from the
  identity head pose (+Y +pi/2 right, -Y -pi/2 left, -X
  +pi behind), bearings following a +90 yaw, height
  ignored in distance and bearing (an avatar directly
  overhead reads distance 0, bearing 0), distance
  clamping at the range with true-distance ordering past
  it, nearest-first ordering across avatars and landmarks
  in one list, speaking / mute state riding through from
  the roster (muting a speaking avatar forces it
  silent), the contact cap keeping the nearest and
  refilling after a removal, moves and removals showing
  up on the next refresh, every refusal (NaN head
  position / orientation, null head args, looking
  straight up / down) leaving the list alone, and the
  zero-norm quaternion reading as the identity.
- The harness caught my own test bug before landing: the
  "bad config" radar was built on a config variable that
  the validation section had left holding a valid value
  (cap 512) — the implementation was right.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the
Filament leg that draws the radar ring is not written;
where it sits is Joe's call when work reaches it. No
`lp_*` surface is involved — pure shell geometry on data
the shell already holds (the M4 roster + the M5.5
landmark store).
