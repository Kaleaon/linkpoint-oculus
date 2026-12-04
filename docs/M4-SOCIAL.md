# M4 social presence (Dec 3, 2026)

The first M4 chunk: nearby avatars, name tags, speaking indicators,
and local mute — the logic half, proven on the Linux dev VM.
Nothing here calls OpenXR, nothing renders, and nothing talks to
the grid.

## Files

- `include/linkpoint_oculus/xr_social.h` + `src/xr_social.cpp`
- Harness section in `tools/probe_harness.cpp` (49 new checks;
  harness now 618 checks / 0 failures, direct g++ -Wall -Wextra
  clean + CMake build + ctest green, 6 consecutive runs clean)

## What it is

- `AvatarPresence`: one nearby avatar — agent id (SL UUID as
  handed over by the core; the roster checks only non-empty,
  <= 128 chars), display name (non-empty, <= 128), world
  position (feet, SL world, z-up, metres), voice level 0..1.
  `speaking` and `last_seen_s` are roster-owned outputs.
- `SocialRoster`: owns the presence records and turns a stream
  of `update_presence()` calls into events. A new id emits
  `kAvatarArrived`; a refresh updates name / position / voice
  level and stamps `last_seen_s`. `prune_stale()` drops records
  unrefreshed for longer than `stale_after_s` (default 10 s,
  boundary exclusive — exactly stale stays), emitting
  `kSpeakingStopped` first when speaking, then `kAvatarLeft`.
  The roster cap (default 64) refuses new ids, never evicts.
  A backwards clock for an existing record is refused.
- Speaking hysteresis: speaking starts when the voice level
  reaches `speaking_on_level` (default 0.3) and stops only after
  `speaking_release_frames` (default 5) consecutive updates
  below `speaking_off_level` (default 0.1). One update at the
  off level resets the release count, so a voice packet gap
  never flickers the indicator.
- Name tags: `nametag_anchor()` is the avatar position plus
  `nametag_head_height_m` (default 0.35 m) on +Z.
  `nametag_visible()` checks the anchor against the wearer's
  head pose — within `nametag_max_distance_m` (default 32 m)
  and inside `nametag_half_fov_rad` (default 0.9 rad) of the
  head forward (xr_math forward = q*(1,0,0)).
- `nearest(limit, from)`: agent ids sorted by distance from a
  point, nearest first, ties broken by id.
- Local mute: `mute()` / `unmute()` / `is_muted()` over a
  per-agent set held in the shell. Muting a speaking avatar
  emits `kSpeakingStopped` and forces speaking off; a muted
  avatar's voice level is ignored by `update_presence()`, so it
  never speaks while muted. Muting an absent id is recorded, so
  a later arrival is already muted. Mute survives
  `remove_presence()` / `prune_stale()`. This is LOCAL only.

## What is NOT here (next chunks)

- The core feed: no `lp_*` presence / voice / mute surface
  exists in linkpoint-base yet. The roster is the shell-side
  state those calls will feed when the surface lands
  (follow-up, not a blocker); the shell invents no presence,
  voice, or mute protocol. The grid-synced mute list is part
  of that base follow-up.
- The Filament / Win32 leg that draws name tags and speaking
  indicators and feeds real voice levels — Windows-gated.
- In-VR text chat / chat bubbles: the second M4 chunk, after
  the presence feed exists.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the real
presence feed, voice levels, and any rendering of tags or
indicators have never run against a runtime or a Rift. The
logic half is harness-proven only.
