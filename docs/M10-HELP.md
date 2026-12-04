# M10 in-VR help / controls reference panel (Dec 4, 2026)

The M10.4 logic half: a new wearer can learn the Touch
controls without leaving the headset. `include/linkpoint_oculus/xr_help_panel.h`
+ `src/xr_help_panel.cpp`, harness 5241 checks / 0 failures
(5135 pre-existing + 106 new).

## What landed

- `HelpPanel` — a read-only panel on the M7.1 pattern
  (xr_settings_panel.h): five binding rows + Close, 0.1 m
  each, 0.9 m wide, centred 1.5 m in front at 1.6 m up,
  facing +X. The bindings are the ones the seams already
  implement — nothing invented:
  - **Left stick — Move (forward / strafe)** — M3 input
    seam: the left thumbstick moves, forward +Y, strafe +X,
    after the 0.15 deadzone.
  - **Right stick — Snap turn (45°)** — M3: the right stick
    X snap-turns in fixed steps. The row reads the live M6
    comfort settings when the panel has them, so it stays
    true when the wearer changes the turn mode in the M7.1
    settings panel: "Snap turn (30°)" / "Snap turn (90°)"
    for a configured snap angle, "Smooth turn" while smooth
    turning. Without settings it shows the default,
    "Snap turn (45°)".
  - **Squeeze + trigger (aim at ground) — Teleport** — M3:
    the squeeze past 0.5 arms it, a trigger press edge
    while armed fires it; the M3 rig teleports to the
    aim-ray / ground-plane target.
  - **Trigger — Click / select** — M3 laser-pointer UI: a
    trigger press + release on the same panel clicks it;
    M5.1 picking: the same click on an object touches it
    and selects it.
  - **Squeeze + trigger (aim at object) — Object menu** —
    M5.1: a press made with the squeeze held is the context
    action, the SL right-click equivalent, and opens the
    object menu (touch / sit / pay / ...).
- A click on a binding row is a no-op success with no event
  — the panel is a reference, not a control. Clicking Close
  hides the panel (kClosed, carrying the click's time).
  `handle_ui_event()` wires it to the frame loop the same
  way as every other panel (clicks on this panel's id only).
- Row geometry follows the family convention (a click exactly
  on a row boundary belongs to the row below it, +1e-9
  epsilon). Refusals — a hidden or invalid panel, non-finite
  coordinates / time, a v outside [0, 1] — leave the panel
  alone and set last_error. `summary_line()` reads
  "Help: 5 controls (snap turn 45°)" / "(smooth turn)" for
  the mirror window.

## What did NOT land (Windows-gated / follow-ups)

- The Filament / Win32 leg that draws the panel and feeds
  the real aim ray is the Windows-gated next chunk; where
  the panel floats in the world is Joe's call when work
  reaches it.
- **The squeeze + trigger overlap (open wiring question,
  not resolved here):** squeeze + trigger is both the
  teleport gesture (M3) and the object-context gesture
  (M5.1) — the two seams fire on the same press, and the
  app wiring must decide by aim target (ground / empty
  space -> teleport intent, object -> menu). The panel
  states the intended mapping; the wiring decision is
  owed to whichever run lands the app-level input routing.
- No `lp_*` surface is involved — the panel is pure shell
  presentation on seams that already exist.

## Verification (Linux VM, Dec 4, 2026)

- Direct `g++ -std=c++17 -Wall -Wextra`: no warnings.
- CMake build clean, `ctest` passes.
- `probe_harness`: **5241 checks, 0 failures** (5135
  pre-existing + 106 new). Pins: event / row-kind names,
  the five-row binding table + out-of-range nulls, default
  panel geometry, row kinds / labels / row_at (centres +
  the boundary-belongs-below epsilon case + NaN / out-of-
  range v), the turn row following live comfort settings
  (30° / 90° / smooth / back to snap keeping 90°) with
  the other rows untouched, binding-row clicks as no-op
  successes, Close hiding the panel with the click's time,
  hidden-panel / non-finite / out-of-range refusals,
  handle_ui_event id + kind filtering, and the invalid
  panel (bad geometry) refusing every click.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: no MSVC
build, no runtime, no Rift on this VM. The panel proves
the logic the Filament leg must draw; it proves nothing
about the headset.
