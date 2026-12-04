# M1 ToS / critical-message acceptance UI — landed Dec 3, 2026

The last workable M1 item: the mirror window now really asks the
user to accept a grid's Terms of Service and to read its critical
message, instead of passing 0 for both forever. This is the TPV
Directory 3-gap fix, part (b), in this shell — the same contract
Android landed (41e8d244 + 7d63ca88) and Linux specified
(docs/TPV-COMPLIANCE-PARAMETERS.md §3), translated to Win32.

## What landed

- `include/linkpoint_oculus/tos_acceptance.h` /
  `src/tos_acceptance.cpp` — platform-independent, harness-proven:
  - `terms_url(grid_key)`: Agni/Aditi return Linden Lab's Second
    Life terms URL; every other grid key (osgrid, kitely, local,
    custom, unknown, NULL, "") returns "". The base does not
    export `lp_grid_terms_url` yet (BF-TPV-2: no @CName exports),
    so this module carries the same table the base documents;
    switch to the base symbol when it exists.
  - `kNotLindenLabDisclosure`: the Android login screen's wording,
    verbatim, shown on the login surface.
  - `TosAcceptance`: per-grid PERSISTED acceptance (file
    `tos_accepted.txt`, one `gridkey=1` line per accepted grid, in
    the per-user app-data dir — `%LOCALAPPDATA%\Linkpoint\` on
    Windows, `~/.local/share/linkpoint/` on Linux; no secrets ever
    live in it, only grid keys and a 1). Blank grid key: lookup
    false, set no-op. Unchecking clears it; switching grids
    re-reads that grid's key. Malformed lines on load are skipped
    and never grant acceptance.
  - Session-only critical record: `mark_critical_shown(grid_key)`
    / `critical_shown(grid_key)` / `reset_session()`. NEVER
    persisted — a new session starts with no grid marked.
  - `can_log_in(grid_key)`: true exactly when this grid's ToS has
    been accepted in-app.
- `include/linkpoint_oculus/login_controller.h` /
  `src/login_controller.cpp` — the gate's second half:
  `start()` now refuses a login whose request carries
  `tos_accepted == 0` (new state `kTosNotAccepted`, no callback),
  checked before the bridge check so the refusal names the
  actionable cause. The controller still never SETS the fields —
  only real in-app user action does.
- `src/mirror_window.cpp` / `include/linkpoint_oculus/mirror_window.h`
  — the Win32 half (UNVERIFIED-ON-WINDOWS):
  - ToS checkbox ("I have read and accept the Terms of Service"),
    terms line (the grid's ToS link, or the fallback line "Before
    logging in, read the Terms of Service published by <grid> on
    its website." when the grid has none), and the disclosure line.
  - Grid change (`CBN_SELCHANGE`) re-reads that grid's acceptance
    — the dialog never shows Agni's acceptance while Aditi is
    selected. Ticking/unticking persists immediately.
  - The Log in button is disabled until the box is ticked for the
    selected grid (status explains why); the controller refusal is
    the backstop.
  - `on_login_clicked` passes `tos_accepted = 1` and
    `critical_read = 1` only when the grid's critical message was
    shown this session.
  - `on_login_done`: a `critical_message` failure shows the base's
    error text — which per the TPV fix IS the grid's message
    verbatim (label + " " + grid text) — records the grid as shown
    for this session, and tells the user to log in again; a
    `terms` failure says plainly to tick the box.
  - Window height 340 -> 390 for the three new lines.

## Verification (Dec 3, 2026, Linux development VM)

- Direct `g++ -std=c++17 -Wall -Wextra` (no warnings) + CMake
  build: **probe_harness 264 checks, 0 failures** (217 pre-existing
  + 47 new; 229 without the mock base). New pins: the terms-URL
  table (8), the disclosure verbatim (1), in-memory per-grid
  acceptance + blank-key rules + gate (12), the session-only
  critical record + reset (6), file persistence round-trip,
  uncheck survival, and malformed-line tolerance (11), the default
  path (2), and the controller gate — refusal with `tos_accepted
  == 0`, state `kTosNotAccepted`, no callback, clean reuse after
  (7). The mock-login tests now carry `tos_accepted = 1`, as the
  mirror window would only start a login after the box is ticked;
  the gate itself is pinned separately. `ctest` passes. The console
  entry still prints the honest no-runtime / not-linked lines.
- **UNVERIFIED-ON-WINDOWS:** the Win32 half — the checkbox, terms
  line, grid-change re-read, button enable/disable, and the
  critical-message status flow — has never been compiled with MSVC
  or run against a real DLL. Written carefully against the Win32
  docs, following the existing control patterns exactly. No MSVC,
  no Windows SDK, no OpenXR SDK, no Rift on this VM.
- **UNVERIFIED-AGAINST-REAL-DLL:** the mock base ignores the ToS
  fields; the first run against a real `linkpoint_base.dll` (from
  the base mingwX64 build) is still owed, on Windows. Note the
  base-side dependency: BF-TPV-1 (base buildParams still hardcodes
  `agree_to_tos = true` / `read_critical = true` in the reference
  read) means the base half of the fix does not exist yet — until
  it lands, the shell asserts honestly and the base asserts its own
  way; the shell side is correct regardless.

## M1 status after this run

M1 is done except the hardware-gated items: first Windows build,
first run against a real DLL. The next run continues M2 (stereo
in-world): the Filament seam choice (Windows-gated — needs the
1.81 headers on the Windows machine) and then one coloured scene,
both eyes, driven by the landed frame loop.
