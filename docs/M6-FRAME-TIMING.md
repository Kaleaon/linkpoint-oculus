# M6.4 frame timing / performance HUD (Dec 4, 2026)

The M6.4 logic half: the rolling frame-time statistics the
viewer keeps while it runs, and the one-line HUD string the
mirror window prints — `FrameTiming`
(`include/linkpoint_oculus/xr_frame_timing.h` +
`src/xr_frame_timing.cpp`).

## What it holds

- **Rolling window** — the last 120 frame durations. The
  mean and the p95 are computed over the window only, so a
  hitch an hour ago does not haunt the HUD; older frames
  fall out of the window as new ones arrive.
- **Mean / p95 frame time** — in milliseconds. The p95 is
  the nearest-rank percentile: sort the window ascending and
  take element `ceil(0.95 * n) - 1`, so a few slow frames do
  not move it but a sustained slow tail does. With 19
  frames at 10 ms and 1 at 100 ms the mean is 14.5 ms and
  the p95 is still 10 ms; with 94 at 10 ms and 6 at 50 ms
  the p95 moves to 50 ms.
- **FPS** — `1000 / mean_ms`, so it follows the mean. At
  the 90 Hz target interval the fps reads 90.0.
- **Dropped-frame count** — frames whose duration passed
  2x the target interval: a frame that took two refresh
  periods to present. The count is cumulative since
  construction / `reset()`, not windowed — the HUD's
  dropped number is the session's total, the way a
  dropped-frame counter reads. A frame exactly 2x the
  target is NOT dropped; the boundary is exclusive.
- **Target interval** — defaults to 1/90 s, the Rift's
  90 Hz refresh; the frame loop sets 1/80 s for a Rift S.
  The dropped rule follows the interval in force: at
  80 Hz a 1/45 s frame is not dropped, a 1/30 s frame is.
  The setter refuses a non-finite interval or one outside
  [1/240, 1/10] s.
- **HUD line** — one line the mirror window can print:
  `"no frames yet"` with no frames, otherwise `"frame
  <mean> ms mean, <p95> ms p95, <fps> fps, <dropped>
  dropped"` with one decimal on the times and the fps.
  Example: `"frame 11.1 ms mean, 11.1 ms p95, 90.0 fps,
  0 dropped"`.
- **Refusals leave the state untouched** — a non-finite or
  non-positive frame duration records nothing (the frame
  count, the window, the dropped count, and the mean do not
  move); a bad target interval keeps the old one. Both set
  `last_error`.
- **Reset** — clears the window, the frame count, and the
  dropped total; the HUD goes back to `"no frames yet"`.
  The target interval survives a reset.

## What it is not

- No OpenXR calls: the frame durations come from the frame
  loop, which is Windows-gated — the frame loop passes the
  measured duration in when it has one.
- Statistics only, no rendering — the Filament leg drawing
  the HUD in the headset is Windows-gated; the mirror
  window prints `hud_line()`.
- No grid traffic — the timing is pure shell statistics, so
  no `lp_*` surface is involved and the shell invents no
  protocol.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves it against a real headset.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1446 checks / 0 failures (89 new) direct,
1446 checks / 0 failures via CMake + ctest (login-controller
tests included), 6 sequential reruns + 4 parallel runs all
green, no leftover temp dirs.
