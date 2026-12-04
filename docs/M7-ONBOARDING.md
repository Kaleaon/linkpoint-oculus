# M7.6 first-run onboarding in VR (Dec 4, 2026)

The first-run walkthrough in the headset, so a first-time
wearer is not stranded at a desktop checkbox.
`OnboardingFlow`
(`include/linkpoint_oculus/xr_onboarding.h` +
`src/xr_onboarding.cpp`) is the logic half — the
walkthrough state machine, the panel geometry, the row
layout, the click mapping, and the labels, provable on
the Linux dev VM; the Filament leg that draws the panel,
shows the terms text, and decides where the panel floats
is the Windows-gated next chunk.

## The walkthrough

A four-step state machine on the M7.1 panel pattern: one
`UiPanel` (0.9 m wide, 0.1 m per row, centred 1.5 m out
at 1.6 m up — the settings panel's reach and row height),
`handle_ui_event()` taking a `UiPointer` click straight
off the aim ray, `row_label()` for the Filament leg. The
whole row is the button (u is ignored); v picks the row,
and a click exactly on a row boundary belongs to the row
below it, the same convention as the settings, logout,
and teleport panels. The panel height follows the live
step — `refresh()` recomputes it.

- **Welcome** (2 rows) — "Continue" walks on, "Skip
  onboarding" closes the flow without completing it, so
  the wearer can be onboarded later; `needs_onboarding()`
  stays true and `start()` runs again.
- **Terms** (2 rows) — "I accept the Terms of Service"
  records the acceptance in the M1 `TosAcceptance` record
  for this grid (exactly the same record the
  mirror-window checkbox writes, so the login gate then
  passes) and walks on; "Back" returns to Welcome. The
  step is SKIPPED automatically when the grid's ToS is
  already accepted — the wearer is never asked to accept
  twice. The terms themselves are shown by the Filament /
  Win32 leg from `terms_url()` (the M1 terms-URL table:
  Agni/Aditi point at Linden Lab's Second Life terms,
  other grids return ""); this module carries no terms
  text of its own.
- **Comfort** (5 rows) — the three choices that matter
  before a first session, as toggles on the live
  `ComfortSettings` (turn mode, locomotion, posture —
  the same wording as the M7.1 settings panel rows),
  then "Continue" to the last step and "Back", which
  retraces the path actually walked: Terms when the step
  was shown this run, Welcome when it was skipped for an
  already-accepted grid. A toggle forwards the settings'
  own `kSettingChanged` event.
- **Done** (1 row) — "Finish" writes the completion
  record (`onboarding_state.txt`, one `done=1` line —
  the DiagnosticsPrefs text-file pattern) and closes the
  flow; `needs_onboarding()` is false from then on,
  across restarts, until the file is deleted.

## Records

The completion record is per-app, not per-grid: the
walkthrough is a first-run thing. The ToS step is
per-grid by the record it writes — switching grids
(`set_grid_key()`, blank refused) restarts the flow at
Welcome, and the Terms step reappears for a grid whose
ToS is not accepted yet; a completed flow stays
completed across a grid change. `start()` refuses a
flow that is already complete or invalid. `refresh()`
recomputes the panel height and advances off the Terms
step when the ToS was accepted elsewhere (the mirror
checkbox) while the flow sat on it; it emits no events.
A hidden or invalid flow refuses clicks, non-finite
coordinates are refused, and a click on any other
panel's id is ignored — a stray click never accepts a
ToS the wearer cannot see, flips a setting, or completes
a walkthrough that never ran. In-memory mode (an empty
state path) finishes the same way but persists nothing:
a fresh instance starts incomplete again.

## Verification

Harness: **2682 checks / 0 failures (171 new)** — direct
`g++ -Wall -Wextra` clean, CMake build clean, ctest
passed, 5 sequential + 2 parallel runs clean, the
console entry still prints its honest no-runtime /
not-linked lines. The harness caught a real design bug
before landing: the first `previous_step()` read the
live ToS record to decide where Back from Comfort
goes, so after accepting the ToS in the flow itself
Back skipped Terms and landed on Welcome — Back now
retraces the path actually walked (`visited_terms_`,
reset on `start()` and on a grid change). The harness
proves: the names, the default geometry (0.9 m wide,
0.2 m high on Welcome), null ToS / null settings /
blank grid / invalid panel refusals, `start()` showing
the flow at Welcome and refusing when complete, the
Welcome Continue / Skip paths, the Terms Accept
(recording in the ToS record, then walking on) and
Back, the Terms step skipped when the grid is already
accepted and Back returning to Welcome then, the
Comfort toggles changing the live settings with
forwarded events and labels reading them back, the
Done Finish writing `done=1` and a fresh instance
reading it back, malformed state lines ignored (only
an exact `done=1` completes), the row mapping at five
rows including the 4/5 exact decimal boundary (the
`+1e-9` epsilon, as in the teleport panel), the
refusals leaving settings and the ToS record alone,
the UiPointer wiring, `refresh()` advancing off an
externally accepted Terms step, `set_grid_key()`
restarting at Welcome with the Terms step reappearing
for the new grid, and in-memory mode completing
without persisting.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the
Filament leg that draws the panel and shows the terms
text is not written, and no Windows + Rift run has
confirmed the flow. No `lp_*` surface is involved —
pure shell logic around the ToS record and the comfort
settings the shell already holds; the login gate the
Accept feeds is the M1 `LoginController` refusal.

## The M7 queue is now complete

M7.1–M7.6 are all landed. What remains for the shell is
the M2 Filament seam and the Windows-gated legs, the
first Windows build, the first run against a real
`linkpoint_base.dll` (Joe/hardware-gated), and M5.6
voice chat transport (a base/core question). The next
workable step is scoping an M8 queue, or the M2
Filament seam once the Windows leg moves.
