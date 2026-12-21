# M8.3 nearby / friends panel (Dec 4, 2026)

The M4 roster as clickable rows on the M7.1 panel pattern: one row
per nearby avatar, nearest first, plus a Close row. The wearer can
see who is around them and turn to face someone without taking the
headset off.

## What it is

`FriendsPanel` (`include/linkpoint_oculus/xr_friends_panel.h` +
`src/xr_friends_panel.cpp`) — the M7.1 panel pattern applied to the
M4 `SocialRoster`, wired to the M3 `AvatarRig`:

- **Rows, live from the roster.** Rows 0..N-1 are the roster's
  avatars in ground-plane nearest order from the rig's feet, and
  the last row is Close. The panel re-sorts by ground distance
  itself (enumerating the roster through `nearest(512, ...)` and
  re-sorting, exactly like the radar) — the roster's own ordering
  is 3D, so an avatar on a platform 100 m up but 5 m away
  horizontally is still the nearest row. Ties break by agent id.
  Labels and clicks always read the live roster, so an avatar who
  left after the panel opened simply stops being a row.
- **Labels carry the glanceable facts.** `"Ada — 12.3 m"`: display
  name plus the ground-plane distance in metres (z ignored, like
  the radar), with `" [speaking]"` while the roster says the avatar
  is speaking and `" [muted]"` when the roster's local mute set
  holds the id. A muted avatar never speaks, so the two markers
  never both show.
- **Click to face.** Clicking an avatar row turns the rig to face
  that avatar: yaw = atan2(dy, dx) in degrees, normalised to
  [0, 360), applied through `AvatarRig::reset()` with the feet
  unchanged — the wearer turns in place, they do not move. An
  avatar standing exactly on the wearer's feet has no direction
  to face and the click is refused. Clicking Close hides the panel.
- **Display cap.** At most `max_rows` avatars list (default 32, the
  same display cap as the radar): a display limit, not a roster
  limit — the nearest avatars win. An empty roster still shows the
  Close row, so the panel is never a blank rectangle.
- **Geometry follows the rows.** `refresh()` recomputes the panel
  height (0.1 m per row); the frame loop calls it once per frame (the
  roster moves every frame) and the constructor calls it once.
  `row_at()` uses the same `+1e-9` epsilon as the settings,
  logout, and teleport panels, so a click exactly on an exact
  decimal boundary (v = 0.8 with five rows) lands on the row
  below it, not the row above.

## Verification

Harness 3069 checks / 0 failures (139 new) — direct `g++ -Wall
-Wextra` clean, CMake build clean, ctest passed, 5 sequential
reruns clean, console entry still prints the honest no-runtime /
not-linked lines. The harness caught a real design issue before
landing: the first version ordered rows with the roster's
`nearest()`, which sorts by 3D distance — an avatar 5 m away
horizontally on a platform 100 m up sorted behind avatars 10–20 m
away on the ground while its label said "5.0 m". The panel now
re-sorts by ground-plane distance, like the radar. The harness
also caught my own test bug before landing (the UI-event click
test started the rig already facing the avatar, so the yaw check
passed trivially — the rig now starts turned away).

## What is NOT here

- The turn is local only: sending it to the grid waits on the
  core agent-update path, which does not exist in linkpoint-base
  yet (follow-up, not a blocker) — exactly the M3 rig's caveat,
  and the shell invents no movement protocol.
- No mute toggle on the friends panel itself (decided
  M17.6, Dec 20, 2026): the toggle lives on the details
  panel the friends click opens, owned by the app as
  `toggle_mute()` / `mute_avatar()` — a u-zone split of
  the friends row would key off the release u/v the
  click event carries, not the press. See
  docs/M17-FRIENDS-MUTE-TOGGLE.md.
- The Filament leg that draws the panel and where it floats in
  the world are Windows-gated; where the panel lives is Joe's
  call when work reaches it.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing here has
run against a real headset. No `lp_*` surface is involved — pure
shell presentation on data the shell already holds.
