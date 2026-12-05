# M14 the app owns the leftovers (Dec 5, 2026)

M13 finished the wiring job: the app owns the session
lifecycle, the panels, the gate, the toasts, the
keyboard openings. M14 finishes the follow-ups the
earlier queues named and did not land: the pieces the
app still does not drive and main.cpp (or the Win32 leg)
still would have to join by hand, one per item. Each
item follows the same split as M1–M13 — the
harness-provable logic half lands here first, the
Filament / Win32 leg and any `lp_*` core surface follow
when their gates clear. The shell never reimplements
protocol: anything that needs the grid waits on
linkpoint-base.

## Queue (in order)

- [x] **M14.1 chat-toast resync at session start**
  (Dec 5, 2026): `start_session` resyncs the wired
  M12.4 notifier, so the toast stream starts fresh at
  the log's current end — a log that already holds
  history (a fresh app on a live log, or the previous
  session's tail) never toasts old chat as if it just
  arrived, and a missed-messages latch from the last
  session is cleared instead of surviving into the new
  one — see docs/M14-RESYNC.md. Pure shell lifecycle
  on a subsystem that already exists. The mirror
  window printing the cleared latch is Windows-gated.
- [x] **M14.2 onboarding gate update driven by the
  app** (Dec 5, 2026): `tick()` calls the wired M12.5
  gate's `update()` once per tick that passes
  validation — before the session check, so the frame
  loop's ticks during onboarding drive the gate open
  the moment the flow hides, and once per successful
  tick while a session runs — so the gate opens
  without the Win32 leg remembering to ask after
  every flow click; a refused update never fails a
  frame, the way a refused notifier poll never does.
  The Win32 leg calling `tick()` once per frame is
  Windows-gated — see docs/M14-GATE-UPDATE.md.
- [x] **M14.3 chat search clear owned by the app**
  (Dec 5, 2026): `VrApp::clear_chat_search()` clears
  the M10.5 filter on the chat panel and, when the
  keyboard is open for a search, closes the M13.6
  opening too, so the in-VR clear path is one app call
  and the panel rows stop clearing the filter by hand;
  a clear while the keyboard is open for a chat draft
  leaves the keyboard alone. The in-VR clear gesture
  itself is still not designed — this is the
  app-callable path the gesture will call —
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7750 checks, 0 failures
  (74 new) — see docs/M14-SEARCH-CLEAR.md.
- [x] **M14.4 mic state owned by the app** (Dec 5,
  2026): `VrApp` takes an optional trailing `MicState*`
  and owns the M10.2 mic — mute toggle, talk-button
  hold, and mode switch as app calls, the mic's own
  events forwarded as the app's — so main.cpp stops
  driving the mic by hand and the M11.6 voice line
  reads state the app itself keeps current. The calls
  do not require a session running and never move the
  app's clock floor: the mic is process state, not
  session state, and a stop never touches it.
  `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7845 checks, 0 failures
  (95 new) — see docs/M14-MIC-STATE.md. No audio
  capture; the transport stays a base/core question
  (M5.6).
- [x] **M14.5 chat scope owned by the app** (Dec 5,
  2026): `VrApp` takes an optional trailing
  `ChatScopeSelector*` (the panel already registers
  through `VrAppPanels`) and owns the M9.6 scope — set
  / read / `ready_to_send()` as app calls, the change
  emitted as the app's own `kChatScopeChanged` /
  `kChatScopeTargetChanged` event (the selector's `set_*`
  paths emit nothing themselves) — so the app, not
  main.cpp, decides what scope the next message goes to.
  The sets require a session running, the reads never do,
  and a stop never resets the scope. Sending with a scope
  still waits on the `lp_*` chat surface in
  linkpoint-base. `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 7954 checks, 0 failures (109
  new) — see docs/M14-CHAT-SCOPE.md.
- [x] **M14.6 gesture play owned by the app** (Dec 5, 2026):
  `VrApp` takes an optional trailing `GesturePlayer*` and owns
  the M9.4 player — play / stop at the app clock,
  driven from the M10.1 picker panel, and `tick()`
  advances the player so a one-shot gesture finishes
  on a frame and the finish is forwarded as the app's
  own event; `note_gesture()` already forwards the
  play to the M10.6 summary. A stop ends a gesture
  still playing — the avatar leaves the world, so no
  looping wave resumes in the next session. Sending a
  gesture to the grid still waits on the `lp_*`
  animation surface. `include/linkpoint_oculus/xr_app.h` +
  `src/xr_app.cpp`, harness 8063 checks, 0 failures (109
  new) — see docs/M14-GESTURE-PLAY.md.

## Not in M14

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M14 either; it moves when the core does.
- The sit / pay execution behind the M11.1 object-menu
  decision stays base-gated on the `lp_*` object-action
  surface.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
