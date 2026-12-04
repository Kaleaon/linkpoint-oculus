# M1 diagnostics wiring — landed Dec 3, 2026

Automated bug / log reporting per the family spec
(`bug-reporting-spec.md`, Joe's order Dec 1, 2026): every Linkpoint
shell captures crashes, errors and logs and sends them to Tinker.
No more silent crashes — the Nov 28 PC login crash left no
evidence at all.

## What landed

- `include/linkpoint_oculus/diagnostics.h` /
  `src/diagnostics.cpp` — the C++ translation of the shared core
  package (`LogBuffer` / `LpLog` / `BugReport` / `ReportRedactor` /
  `DiagnosticsReporter`), same schema v1, same redaction rules,
  same endpoint, same queue semantics. Translation, never a second
  design.
  - `LogBuffer` — mutex-protected ring, capacity 300 lines, tail 200.
  - `LpLog` — `i/w/e(tag, msg)` facade; every line goes to the
    buffer AND is appended (flushed) to `linkpoint-oculus.log`, so a
    crash still leaves a tail.
  - `ReportRedactor` — strips `password`/`token`/`secret`/`api_key`/
    `session-id`/`secure-session-id` assignments (`=`/`:`/quoted
    forms, case-insensitive), `Authorization:` headers (up to two
    tokens), and secret-named context keys. Verified against the
    same shapes as the Kotlin core, including the quoted-value form
    (`api_key "…"`) the core's verification caught.
  - `BugReport` + hand-rolled JSON (schema 1, `id`, `epochMs`,
    `platform` "windows", `appVersion`, `kind`, redacted `title` /
    `detail` / `logTail`, redacted `context`).
  - `DiagnosticsReporter` — `capture()` is synchronous and never
    touches the network (safe on a crash path): builds the report,
    redacts, queues its JSON, returns the id. `flush()` POSTs
    oldest-first through an `HttpPostFn` seam and drops a report
    only on a 2xx; failures stay queued. `pending_json()` /
    `restore_pending()` (dedupe by id) are the persistence seam.
    `set_enabled()` is the "Send bug reports automatically" toggle
    (default ON, Joe's order); disabled captures queue nothing.
  - `ReportStore` — one `<id>.json` per report in `bug-reports/`
    (`%LOCALAPPDATA%\Linkpoint\bug-reports` on Windows,
    `~/.local/share/linkpoint/bug-reports` on the Linux console
    build, per the spec's per-platform paths).
  - Crash markers — handlers write ONLY a small marker file
    (`crash-marker.txt`): vectored handler + `set_terminate` on
    Windows, `SIGSEGV`/`SIGABRT`/`SIGFPE`/`SIGILL`/`SIGBUS` +
    `set_terminate` elsewhere. No allocation on a dying thread. The
    next launch turns the marker + the on-disk log-file tail into a
    CRASH report (`restore_crash_marker`), persists it, deletes the
    marker.
- `src/http_winhttp.cpp` (Windows only) — the HTTP leg: WinHTTP
  POST, true only on a 2xx, https only (anything else fails
  honestly instead of downgrading).
- `src/main.cpp` — diagnostics init first, before the probe and
  the DLL load: log file + crash handlers + restore of the previous
  run's queue and crash marker, flush at launch (background thread
  on Windows; synchronous no-op on the Linux console build, which
  has no HTTP client — reports stay queued, never pretended-sent).
  Probe/base lines go through `LpLog` too.
- `src/mirror_window.cpp` / `include/linkpoint_oculus/mirror_window.h`
  — `run_mirror_window` takes the reporter: a "Send bug report
  now" button (MANUAL kind, persisted + flushed), an auto-send
  checkbox (in-memory for M1), login start/failure go to `LpLog`
  (username + grid only — the password never reaches any log), a
  successful login sets report context (grid + region, never
  credentials) and flushes the queue on a background thread.
- `tools/probe_harness.cpp` — +68 checks (142 total with the mock
  base, 114 without): buffer wrap/tail, `LpLog` format + file
  mirror + file tail, every redactor shape, JSON escaping + id
  round-trip, capture redaction + context + disable + restore
  dedupe + flush success/failure/null-HTTP, store save/load/remove,
  crash-marker write/restore/no-op, concurrent-add cap.
- `CMakeLists.txt` — `diagnostics.cpp` in the core lib,
  `http_winhttp.cpp` + `winhttp` link on Windows only.

## Verification (Dec 3, 2026, Linux development VM)

- Direct `g++ -std=c++17 -Wall -Wextra`: no warnings. CMake build
  clean, `ctest` passes. `probe_harness`: **142 checks, 0
  failures** (74 pre-existing + 68 new); without a mock path still
  114/0.
- Console entry still prints the honest no-runtime / not-linked
  lines, plus `diagnostics: 0 queued report(s)`; it creates
  `~/.local/share/linkpoint/bug-reports/` and mirrors startup lines
  to `linkpoint-oculus.log`.
- Crash-marker leg run live: a planted `SIGSEGV` marker produced a
  queued CRASH report (`.json`, schema 1, log-file tail from the
  previous run, marker removed); the test report was deleted
  afterwards so no fake crash is ever sent.

## Still UNVERIFIED (labelled in code + docs)

- **UNVERIFIED-ON-WINDOWS:** the Win32 half — WinHTTP POST,
  vectored handler, `%LOCALAPPDATA%` paths, mirror-window button +
  checkbox + login flush — has never been compiled with MSVC or run
  on Windows. Written against the Win32/WinHTTP docs.
- **UNVERIFIED-AGAINST-REAL-DLL:** unchanged — first run against a
  real `linkpoint_base.dll` is still owed, on Windows.
- **Transport not live yet:** the Vercel ingest endpoint
  (`https://linkpoint-reports.vercel.app/report`) is not deployed
  (Vercel reconnect still awaited from Joe) — until it is, flush
  fails honestly and reports stay queued on-device. Capture +
  queue work from day one; delivery starts the day the endpoint
  deploys. Nothing in the shell carries a secret: only the bare URL.

## Follow-ups (not this run)

- Persist the auto-send toggle across runs — LANDED Dec 3, 2026
  (`include/linkpoint_oculus/diagnostics_prefs.h` +
  `src/diagnostics_prefs.cpp`: `DiagnosticsPrefs`, plain-text
  `diagnostics_prefs.txt` beside the ToS file, default ON, exact
  `auto_send=0` only, malformed lines ignored; `main()` applies it
  to the reporter before the crash marker is restored and the
  mirror-window checkbox reflects it and saves on every click;
  harness 379 checks, 0 failures). The Win32 checkbox half is
  still UNVERIFIED-ON-WINDOWS, like the rest of the window.
- A C ABI diagnostics surface in linkpoint-base (the base half of
  the spec) so C++ shells can share the core instead of carrying
  this translation — base route, not a shell reimplementation.
- ToS / critical-message acceptance UI LANDED Dec 3, 2026 — see
  docs/M1-TOS-ACCEPTANCE.md (the wiring no longer passes 0; it
  passes what the user accepted in-app).
- First Windows build + first run against a real DLL
  (Joe / hardware-gated).

## M1 status after this run

M1 is done except the hardware-gated items: first Windows build,
first run against a real DLL. The next run continues M2
(stereo in-world) — see docs/SCOPE.md.
