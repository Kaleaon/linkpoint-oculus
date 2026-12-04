# M1 worker-thread login wiring — landed Dec 3, 2026

The Log in button in the mirror window now really logs in (or
reports honestly why it cannot), without ever blocking the UI
thread on a grid round-trip.

## What landed

- `include/linkpoint_oculus/login_controller.h` /
  `src/login_controller.cpp` — `LoginController`, platform-independent:
  - `start(request, callback)` copies every credential string into
    owned storage, runs the blocking `BaseBridge::login` on a
    `std::thread`, and invokes the callback on that worker thread
    with a `LoginOutcome` (bridge status + `LpLoginResult` + error /
    error code).
  - A second `start()` while running is refused; `start()` is also
    refused (state `kNotLinked`, no callback) when the base library
    is not loaded — the mirror shows "DLL not linked" instead of a
    fake login.
  - `cancel()` marks the run cancelled and joins the worker
    (`lp_login` itself cannot be interrupted, so this waits for the
    grid to answer or time out). A cancelled run delivers **no**
    callback — the caller that cancelled already knows.
  - The password copy is zeroed as soon as the blocking call
    returns, before the callback runs. `tos_accepted` /
    `critical_read` are copied verbatim, never set by the
    controller — only real in-app user action may set them.
  - The callback must never call back into the controller
    (`start`/`cancel`/`join` from inside it deadlocks on the worker
    join); a Win32 caller must `PostMessage`, never touch HWNDs.
- `src/mirror_window.cpp` / `include/linkpoint_oculus/mirror_window.h`
  — the Log in button reads the username / password / grid controls,
  builds the `LpLoginRequest`, and starts the controller. While a
  login runs the controls are disabled and the status reads
  "Logging in…". The callback heap-allocates the outcome and posts
  `WM_APP+1`; the window proc frees it, re-enables the controls,
  and shows either "Logged in as … — region x,y" or the base's
  error + code. Window close cancels any in-flight login first.
  `run_mirror_window` now takes the `BaseBridge&`; `src/main.cpp`
  (Windows branch) passes the bridge it loaded at startup.
- `tools/mock_base.cpp` — a fake linkpoint-base (`libmock_base.so`,
  harness only, never shipped) answering `lp_login` from the request
  alone: `slow-user` sleeps 300 ms then succeeds, password
  `wrong-password` fails with code `auth`, anything else succeeds
  with a fixed plausible result (local OpenSim 127.0.0.1:9000).
- `tools/probe_harness.cpp` — 28 new checks (74 total): async
  success on the worker thread with the result filled in, auth
  failure with code, slow-login string-lifetime proof (request
  strings die before the worker finishes), double-start refusal,
  cancel suppression of the callback, clean reuse after a finished
  run, and the not-linked refusal.

## Verification (Dec 3, 2026, Linux development VM)

- Direct `g++ -std=c++17 -Wall -Wextra` (no warnings) + CMake
  build: **probe_harness 74 checks, 0 failures** (46 pre-existing
  + 28 new); the same binary without a mock path still reports
  46/0. `ctest` passes. The console entry still prints the honest
  no-runtime / not-linked lines.
- **Flake pin (Dec 3, 2026, 20:50 run):** the "login state is
  running" check failed once on the first ctest run after a
  rebuild, then 5/5 clean reruns. Cause: the mock's fast success
  path returned instantly, so the worker could finish (state
  kSucceeded) before the main thread read kRunning after start().
  Reproduced 3x by running the harness under parallel load (the
  other failures in that run were the parallel runs clobbering
  each other's fixed temp dirs — a harness-isolation gap, not a
  product bug; see below). Fix: the mock's fast success path now
  sleeps 50 ms — a real lp_login is a network round-trip and never
  returns in microseconds, so the delay models reality and makes
  the kRunning observation deterministic; the slow path stays
  300 ms, the failure path stays instant. No controller change —
  the controller was behaving correctly. Harness still 364 checks,
  0 failures; 30 sequential reruns + 30 under CPU load clean.
- **UNVERIFIED-ON-WINDOWS:** the Win32 half — the button handler,
  the `WM_APP+1` hop, control enable/disable — has never been
  compiled with MSVC or run against a real DLL. This VM has no
  MSVC, no Windows SDK, no OpenXR SDK, and no Rift. The controller
  and the harness prove the logic; the message-pump wiring is
  written carefully against the Win32 docs and labelled here.
- **UNVERIFIED-AGAINST-REAL-DLL:** the mock is not the base. The
  first run against a real `linkpoint_base.dll` (from the base
  mingwX64 build) is still owed, on Windows.

## Still M1, not yet done

- First Windows build + first run against a real DLL (Joe /
  hardware-gated — the CMake `LINKPOINT_BASE_DIR` copy step is
  already wired for when the DLL exists).
- ToS / critical-message acceptance UI LANDED Dec 3, 2026 — see
  docs/M1-TOS-ACCEPTANCE.md (per-grid persisted acceptance,
  session-only critical record, controller `kTosNotAccepted`
  refusal, harness 264 checks / 0 failures). The Win32 half
  remains UNVERIFIED-ON-WINDOWS, as with the rest of the mirror
  window.
- Diagnostics wiring landed Dec 3, 2026 — see docs/M1-DIAGNOSTICS.md.
  M1 is done except the hardware-gated items above; the next run
  continues M2 (stereo in-world).
