# M9.7 voice level meter (Dec 4, 2026)

The last M9 item: the roster's speaking levels as a readout
in the headset and on the mirror window — who is loud, who
is quiet, a per-avatar level bar — plus the wearer's own mic
level. Display logic only; the levels themselves wait on
the `lp_*` voice surface in linkpoint-base (follow-up, not a
blocker). The Filament leg drawing the meter is
Windows-gated. Everything here is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
against a real headset and a real voice feed.

## What it is

`VoiceLevelMeter` (`include/linkpoint_oculus/xr_voice_levels.h`,
`src/xr_voice_levels.cpp`) is a read-only view over one
`SocialRoster` plus the wearer's mic level. It owns no
roster state: it enumerates the roster's ids with
`nearest(count, origin)` and reads each record with
`get()`, so a level the core stops refreshing goes stale
here exactly when the roster would prune it.

## Rules

- **Liveness (remote).** A level is live while the roster
  still holds the avatar and `now_s - last_seen_s` does not
  exceed the roster's own `stale_after_s` — the same
  exclusive boundary `prune_stale()` uses, so the meter and
  the roster agree on who is still here. A `now_s` before
  the record's `last_seen_s` reads as not live, never an
  error.
- **Liveness (local).** The wearer's mic level, fed by
  `set_local_level()` once the core reports it, is live for
  `local_timeout_s` (default 2 s) after its last report.
  The boundary is inclusive — exactly at the timeout the
  level still lives, like the chat bubble lifetime. A
  backwards clock or a non-finite / out-of-range level is
  refused and leaves the state untouched.
- **Muted shows nothing.** A muted avatar has no level in
  the readout: the wearer hears nothing from them, so a bar
  would lie about what reaches the wearer. The roster still
  stores their level, so unmuting restores the readout
  without a fresh report.
- **Loud / quiet.** `loud_at` (default 0.6) and
  `quiet_below` (default 0.15) split the 0..1 range: level
  >= `loud_at` is loud, level < `quiet_below` is quiet, the
  middle is neither. Both are config, with
  `quiet_below < loud_at`. Exactly at `loud_at` is loud;
  exactly at `quiet_below` is not quiet.
- **The lines.** `level_lines(now_s)` is the readout the
  mirror window and the in-headset panel draw: one line per
  live level, loudest first, ties by display name ascending
  ("You" for the wearer), capped at `max_display` (default
  32). Each line is `"<name> [<bar>] <level>"` with the
  level at two decimals — e.g. `Alice [########--] 0.80`.
  The bar has `bar_width` cells (default 10); filled cells
  = `floor(level * width + 1e-9)`, so 1.0 fills the bar and
  0.5 fills exactly half of a 10-cell bar.
- **The headline.** `loudest_line(now_s)` is the one-line
  summary: `Loudest: Alice (0.80)` — `You` when the wearer
  is loudest — or `""` when nothing is live.
  `loudest_name()` / `loudest_level()` give the same answer
  in pieces; a level that is not live reads as `-1.0`.

## What is NOT here

- The levels themselves: no `lp_*` voice surface exists in
  linkpoint-base yet. `set_local_level()` is the shell-side
  slot the core calls will feed when it lands.
- Voice chat transport (M5.6) — a base/core question, not
  in M9.
- The Filament leg drawing the meter, and where it floats
  in the headset — Windows-gated; where it sits is Joe's
  call.

## Verification

Harness: 4704 checks / 0 failures (148 new — config
validation, the invalid meter, the empty meter, the local
mic level incl. the inclusive timeout boundary and the
threshold edges, remote ordering / bars / the loudest
headline, the wearer sorting with the roster, remote
staleness at the roster's prune boundary, muted showing
no level with the readout restored on unmute, the display
cap and a narrow bar). Direct g++ `-Wall -Wextra` clean,
CMake build + ctest clean.

## The M9 queue is now complete

M9.1–M9.7 are all landed. The remaining communication
work is the `lp_*` chat / typing / presence / voice
surfaces in linkpoint-base (follow-ups, not blockers) and
the Filament legs (Windows-gated).
