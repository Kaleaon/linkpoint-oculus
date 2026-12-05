# M11.6 mirror status voice line (Dec 4, 2026)

The M7.3 block gains a sixth line: the wearer's mic (M10.2) +
the chat scope (M9.6) + the speaking count from the M4 roster —
all from data the shell already holds. The logic half lands
here; the Win32 leg that paints the block in the mirror window
is Windows-gated.

## What landed

- `SocialRoster::speaking_count()` (`include/linkpoint_oculus/
  xr_social.h`, header-inline next to `muted_count()`) — how many
  listed avatars are speaking right now, from the roster-owned
  speaking state after the hysteresis. Muted avatars never speak,
  so they never count; a speaking avatar that leaves, or whose
  voice level releases, stops counting.
- `MirrorStatus::voice_line()` (`include/linkpoint_oculus/
  xr_mirror_status.h` + `src/xr_mirror_status.cpp`) — the sixth
  line of the block. `MirrorStatus` takes three new optional
  trailing constructor pointers (`MicState*`, `ChatScopeSelector*`,
  `SocialRoster*`, all defaulting to null, after the resumer), so
  every existing call site compiles unchanged and reads
  "voice: no data" until the app wires the voice subsystems in.
  - All three unwired: `"voice: no data"`.
  - Otherwise: `"voice: <mic> | <scope> | <speaking>"` — the mic's
    `summary_line()` without its "Mic: " prefix ("live (open
    mic)" / "muted" / "live (push-to-talk)" / "push-to-talk (not
    talking)"), the scope selector's `summary_line()` without its
    "chat scope: " prefix ("nearby (20 m)" / "whisper to Ada
    (10 m)" / "whisper (no target)" / "shout (100 m)"; an invalid
    panel keeps "scope panel: invalid"), and the speaking count
    ("2 speaking" — listed avatars only; the wearer's own mic is
    the mic half). Each unwired part reads "no data" on its own.
  - The prefix strip is a small local helper that keeps a line
    whole when it does not start with the prefix, so the invalid
    panel's line survives; the summaries stay single-sourced in
    their own modules — the voice line never re-formats a mic or
    scope state itself.
  - The line reads the live subsystems, not copies: muting the
    mic after construction changes the next line.
- `block()` now returns six lines, the voice line last. The two
  M7.3 block-exact harness checks were updated to the six-line
  shape.
- A muted mic is deliberately not a warning — the wearer may
  mute on purpose — so the voice line never lights
  `warning_active()`.

## Verification

Harness **6116 checks / 0 failures (52 new)** — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest passed.
The 52 new checks: the roster's `speaking_count()` (empty /
one / two speaking, silent not counted, muted not counted,
unmute alone does not resume speaking, re-fed level speaks
again, release after five quiet updates, removal), the mic
half alone (open / muted / push-to-talk not talking / live,
the line tracking the live mic, muted mic no warning), the
scope half alone (nearby / shout / whisper to a target /
whisper with no target / invalid panel), the roster half
alone ("0 speaking" with nobody speaking, "1 speaking"),
and the fully wired line + six-line block exact.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the Win32
leg that paints the block in the mirror window has not been
written or run. No `lp_*` surface is involved — this is pure
shell presentation of shell state; the voice levels
themselves wait on the `lp_*` voice surface in
linkpoint-base (follow-up, not a blocker).

## Next workable step

M11.7 teleport panel history rows (Back / Forward rows on the
M7.5 panel from the M8.4 history), or the M2 Filament seam
once the Windows leg moves. Voice transport (M5.6) stays a
base/core question. Filament seam + grid content remain
Windows-gated.
