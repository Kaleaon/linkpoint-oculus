# M5.7 — media on a prim / MOAP

## What landed

`MediaSurface` (`include/linkpoint_oculus/xr_media.h` /
`src/xr_media.cpp`): the logic half of shared media in world.

- One entry per prim (grid UUID string, non-empty, <= 128
  chars): a media URL (http:// or https://, non-empty, <= 2048
  chars, something after the scheme), playback state
  (stopped / playing / paused), volume (0.0–1.0), autoplay /
  loop flags, duration (seconds, -1 = unknown), and the
  playback clock.
- `set_media()` creates or replaces a prim's entry. A fresh
  entry is stopped at 0 s, volume 1.0, autoplay / loop off,
  duration unknown. Replacing an entry resets playback to
  stopped at 0 s, clears autoplay / loop / duration, and
  KEEPS the volume — a new video should not blast the
  user's ears. Invalid prim ids / URLs and a new prim past
  the surface cap (default 64, config 1–256) are refused.
- Playback is a strict state machine: play() only from
  stopped or paused, pause() only from playing, stop()
  only from playing or paused (and resets the clock to 0).
  Refusals leave the entry untouched.
- `tick(dt)` advances every playing entry's clock. A known
  duration ends playback at the end: loop off stops at the
  duration and emits kEnded; loop on wraps the clock
  (fmod, so a large dt can wrap more than once) and keeps
  playing with no event. Unknown-duration entries (live
  streams) never end on a tick. Negative / NaN dt is
  refused and advances nothing.
- `seek()` pins a too-far time to a known duration instead
  of refusing it; seeking a playing entry keeps it playing.
  `set_duration()` pins a clock that is past the new
  (shorter) duration. `set_volume()` refuses out-of-range
  values. Autoplay / loop / duration changes are silent
  config — no event; play / pause / stop / set / clear /
  volume / seek / end each emit one event, and every
  mutating call clears events() first, so events() always
  reads as "what this call did".
- `media_ids()` lists prims in ascending id order;
  `any_playing()` reports whether anything is playing.

## What did NOT land

- No `lp_*` media surface exists in linkpoint-base yet —
  the per-prim media state is the shell-side state the core
  calls will feed when that surface lands (follow-up, not
  a blocker). Nothing here fetches a URL, decodes video, or
  renders a media texture.
- The Filament leg drawing the media texture onto the prim
  and the in-VR media controls (play / pause / volume on
  the laser-pointer panel) are the Windows-gated next
  chunks.
- The shell never auto-plays on its own: autoplay is a flag
  the core reports, and playback starts when the core says
  so.

## Verification

- Direct `g++ -Wall -Wextra` clean; CMake build clean;
  `probe_harness` 1111 checks / 0 failures (113 new), 6
  sequential reruns + ctest all green.
- Labels: UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET
  and UNVERIFIED-AGAINST-REAL-DLL until a Windows + Rift
  run proves it against live grid data.
