# M7 row-boundary epsilon — settings + logout panels

The settings and logout panels shared the teleport panel's latent
float bug in their identical `row_at()` formula, flagged as a
follow-up in docs/M7-TELEPORT.md. This note closes it.

## The bug

`row_at()` maps a click's `v` (1 top, 0 bottom) to a row with
`static_cast<int>((1.0 - v) * count)`, and a click exactly on a
boundary belongs to the row below it. The formula is exact only
when `(1.0 - v) * count` lands on or above the integer — binary
floating point can land it a hair under.

The settings panel (7 rows) had a live case: `1.0 - 1.0/7.0` is
one ulp below `6.0/7.0` — the same 6/7 boundary, produced by
subtraction from the top edge the way a ray hit computes `v`.
`(1.0 - v) * 7` is `0.9999999999999998`, so the click mapped to
row 0 (turn mode) instead of row 1 (snap angle). The existing
harness check used `6.0/7.0`, which happens to land just above
1.0 and passed — the bug was reachable only through the
subtraction-produced double, which is exactly what the real
ray-hit path produces.

The logout panel (2 rows) has no failing value: its only
boundary, 0.5, is exact in binary, and a scan of every
two-decimal `v` plus both forms of every fraction boundary
found no mismatch for count 2. The epsilon is applied there
anyway so all four panels share one formula and one convention.

## The fix

Both `row_at()` implementations now compute
`static_cast<int>((1.0 - v) * count + 1e-9)` — the same epsilon
the teleport and onboarding panels already carry (at most
1e-10 m on the panel). All four panels are now on the identical
formula; a grep for `(1.0 - v)` finds no un-epsiloned copy.

## Harness

5 new checks (2682 -> 2687, 0 failures):

- settings `row_at(1.0 - 1.0 / 7.0) == 1` — the ulp-below
  boundary belongs to row 1;
- settings end-to-end: a click at `v = 1.0 - 1.0/7.0` cycles
  the snap angle (45 -> 90) and leaves turn mode on snap;
- logout `row_at(1.0 - 1.0 / 2.0) == 1` — pins the convention
  for the subtraction-produced boundary value.

The harness caught the bug before the fix: with only the new
checks added, 3 failed (the row mapping and both halves of the
click test — the click had toggled turn mode instead). After
the fix: 2687 checks / 0 failures, direct `g++ -Wall -Wextra`
clean, CMake build clean, ctest passed, 5 sequential reruns
clean.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the Filament
leg that draws the panels is not written. No `lp_*` surface is
involved — pure shell logic.
