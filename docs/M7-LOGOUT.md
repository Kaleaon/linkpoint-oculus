# M7.4 in-VR logout / quit flow (Dec 4, 2026)

The wearer ends the session without taking the headset
off. `LogoutFlow`
(`include/linkpoint_oculus/xr_logout.h` +
`src/xr_logout.cpp`) is the logic half — the confirm
panel and the teardown order, provable on the Linux dev
VM; the Filament leg that draws the panel and where it
floats in the world are the Windows-gated next chunk.

## The panel

A confirm panel on the M7.1 pattern: one `UiPanel`
(0.9 m wide by 0.4 m high, two rows of 0.2 m, centred
1.5 m out at 1.6 m up — the settings panel's reach and
height, half the height), `handle_ui_event()` taking a
`UiPointer` click straight off the aim ray,
`row_label()` for the Filament leg and the mirror
window. Two rows, top to bottom:

- row 0 — confirm: "Log out — confirm" or "Quit app —
  confirm", depending on the mode;
- row 1 — cancel: "Cancel".

The whole row is the button (u is ignored); v picks
the row, and a click exactly on the v = 0.5 boundary
belongs to the cancel row below it, the same
convention as the settings panel. A hidden panel
refuses clicks, non-finite coordinates are refused,
and a click on any other panel's id is ignored — a
stray click through a closed panel never logs the
wearer out.

## Two endings, one teardown

`request_logout()` ends the session and returns the
wearer to the login screen; `request_quit()` ends the
session and then asks the app to exit
(`quit_requested()` is true after a confirmed quit).
Both open the same confirm panel and run the same
teardown; only the outcome differs. A request is
refused while a flow is already confirming, and a new
request after the last flow finished starts fresh
(steps and events reset) — so the same flow object
can serve the next session after a logout.

Cancel closes the panel with nothing torn down: the
state returns to kHidden, the outcome stays kNone,
no teardown step is recorded.

## Teardown order

Confirm runs the teardown synchronously, in this
order, and records every step it ran in
`teardown_steps()`:

1. `frame_loop_stopped` — the frame loop stops (the
   app's hook: nothing renders or locates after this
   point);
2. `resumer_stopped` — the `SessionResumer` stops: an
   in-flight reconnect attempt is cancelled and its
   worker joined, and the stored password is zeroed;
3. `bridge_logged_out` — `BaseBridge::logout()`
   (`lp_logout` through the loaded DLL; a safe no-op
   when nothing is linked);
4. `bridge_unloaded` — the base DLL is dropped (the
   app's hook).

The order matters: logging out while a reconnect
login is in flight on the worker thread would race
`lp_login` against `lp_logout`, and unloading the DLL
under a live session would strand the grid circuit.
The resumer stops before the bridge logs out for
exactly that reason. The frame-loop stop and the
bridge-unload steps are injected as hooks (either may
be empty — an empty hook skips its step and the step
is simply not recorded), and the bridge / resumer are
non-owning pointers that may be null: a null
component skips its step, and the recorded order
stays honest about what actually ran.

## Verification

Harness: **2388 checks / 0 failures (88 new)** —
direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, 5 sequential + 2 parallel runs clean,
the console entry still prints its honest no-runtime
/ not-linked lines. The harness proves: the row
mapping (including the boundary rule), the labels
(empty while hidden, mode-dependent while
confirming), the request-while-confirming refusal,
cancel tearing nothing down, the full four-step
teardown in order with both hooks called exactly
once, the resumer reaching kStopped with its stored
credentials zeroed, the event history in order,
re-request after done resetting the flow, null
components skipping their steps, and the UiPointer
wiring (only a click on this panel's id applies, and
only while it is open).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the
Filament leg that draws the panel is not written, and
no Windows + Rift run has confirmed the flow.
UNVERIFIED-AGAINST-REAL-DLL: the mock base's
`lp_logout` is a no-op, so the harness proves the
logout call is made in the right order, not what the
real `linkpoint_base.dll` does with it. No `lp_*`
surface beyond the existing `lp_logout` is involved —
pure shell flow around the session the shell already
holds.
