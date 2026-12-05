# M15.5 voice level meter owned by the app (Dec 5, 2026)

`VrApp` owns the M9.7 voice level meter
(`include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`):
`feed_local_voice_level()` feeds the wearer's mic level
as an app call, so the frame loop feeds the level once
per frame instead of driving the meter by hand, and the
live levels read as one app call
(`voice_level_lines()` / `loudest_voice_line()`) for the
mirror window and the in-headset readout. The meter's
own liveness windows are unchanged — a level reads live
for 2 s and then goes quiet, a remote level while the
roster still holds the avatar within its staleness
window — and the app never invents a level: the feed
carries the mic's measured level, and a missing feed
reads as silence.

## The app call

- **`feed_local_voice_level(level, now_s)`** — feed the
  wearer's mic level at now_s. The meter emits no events,
  so the feed emits none either — a successful feed
  clears events() and pushes nothing. Refuses on an
  invalid app, with no meter wired, or when the meter
  refuses (a level outside [0, 1], a non-finite level,
  or a backwards clock — reachable when something drove
  the meter past the app clock by hand) — the meter
  untouched, last_error from the meter.
- **Reads** — `local_voice_level(now_s)` (the wearer's
  level, -1.0 when not live or unwired),
  `voice_level_of(agent_id, now_s)` (one avatar's level,
  -1.0 when not live or unwired),
  `voice_level_count(now_s)` (how many live, 0 unwired),
  `voice_level_lines(now_s)` (the readout lines, loudest
  first), `loudest_voice_line(now_s)` (the headline, ""
  when nothing is live), and the `voice_meter()`
  accessor.
- **No session, but a clock.** The feed does NOT require
  a session running — the mic is process state, not
  session state, the way the mic's mute and talk feed
  are (M14.4), so the frame loop feeds from launch and
  the wearer speaks before login — but it IS a clock
  call: the meter keeps time (its local timeout, its
  backwards-clock floor), so the feed takes a now_s,
  refuses a non-finite or backwards clock, and moves
  the app's clock floor on success, the way
  play_gesture does. A feed before login moves the
  floor the same way, so a later start at an earlier
  time refuses — the frame loop's clock is monotonic,
  so that is the backwards-clock guard working, not a
  block.
- **No stop, no tick.** A stop never touches the meter:
  the local level goes quiet by its own 2 s timeout
  and the remote levels go stale by the roster's own
  windows, so the next session reads fresh levels.
  `tick()` does no meter work either: liveness is a
  pure function of now_s, so there is nothing to prune
  — unlike the typing indicator, whose remote records
  need a per-frame prune (M15.1).

## Wiring

The app takes an optional trailing `VoiceLevelMeter*`,
the last (21st) argument. A wired meter must be valid —
a meter on a null roster or with a bad config makes an
invalid app, the way a wired mute panel does. The meter
is a readout view, not a UiPanel, so it is not in
VrAppPanels and there is no fill rule: the caller hands
it as the trailing argument, the way the typing
indicator is handed (M15.1).

## What is NOT here

- The levels themselves: no `lp_*` voice surface exists
  in linkpoint-base yet. `feed_local_voice_level()` is
  the shell-side slot the core calls will feed when it
  lands — the Win32 leg feeding the mic's measured
  level once per frame is Windows-gated.
- Voice chat transport (M5.6) — a base/core question,
  not in M15.
- The Filament leg drawing the meter, and where it
  floats in the headset — Windows-gated.

## Verification

Harness section "M15.5 voice level meter owned by the
app" in `tools/probe_harness.cpp`: the wired case
(no-session feed, the lines loudest first, the headline,
the per-avatar reads, the feed moving the clock floor —
an earlier start refuses, a start at the floor runs),
the loudest-wearer case ("You" tops the lines and the
headline), the local timeout case (live exactly at 2.0 s,
quiet just after), the remote staleness case (live
exactly at the roster's 10 s window, gone just after,
the readout emptying with it), the muted case (a muted
avatar drops from the readout and returns on unmute
without a fresh report), the in-session + stop case (the
feed runs during a session, still runs after the stop,
the next session starts on the live feed), the level
boundaries (0.0 feeds an empty bar, 1.0 feeds a full
bar), the refusals (no meter, a level outside [0, 1], a
NaN level, an infinite time, a backwards clock — each
leaves the meter alone, emits nothing, and sets an
error — and a meter driven past the app clock by hand
refusing the next app feed with the meter's own error),
and the invalid-meter-invalid-app case.

Harness 8490 checks, 0 failures (78 new). One direct
run hit the known pre-existing resume-fail load flake
(8 failures, all `resume-fail:`-prefixed, no appvoice
failure); two direct runs after it were clean, and five
sequential ctest runs clean.

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and
a real voice feed.
