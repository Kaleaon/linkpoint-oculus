# M12.6 diagnostics flush at logout (Dec 4, 2026)

The M7.4 teardown gains the M1 flush: stopping the session
asks for the queued bug reports to go out at logout, instead
of waiting for the next launch. A session's reports — a
manual report from the mirror window, an error captured
mid-session, a crash marker restored at launch — used to sit
in `bug-reports/` until the next launch's flush; now the
logout itself requests the flush.

## Where the request fires

Both owners of the M7.4 teardown request it, as the last
step, through the hook pattern the teardown already uses:

- `LogoutFlow::confirm()` — the in-VR logout / quit path:
  the new `LogoutTeardownHooks::request_diagnostics_flush`
  hook, step name `diagnostics_flushed`, recorded after
  `bridge_unloaded`. An empty hook skips the step, like
  the other hooks; cancel requests nothing.
- `VrApp::stop_session()` — the app-level session stop:
  the new `VrAppHooks::request_diagnostics_flush` hook
  (optional constructor parameter, empty by default),
  called after the panel closes, the play-time session
  stops, and the resumer stops. A successful stop emits
  `kDiagnosticsFlushRequested` after `kSessionStopped`;
  a refused stop requests nothing and emits no flush
  event.

The flush is requested, never awaited: the hook runs the
background thread the shell already uses at launch and
after login (`flush_reports_async()` in
`src/mirror_window.cpp` — a detached thread calling
`DiagnosticsReporter::flush()` and deleting the files of
the reports the endpoint accepted). Nothing on the
teardown path blocks on the network, and the flush needs
neither the DLL nor the frame loop, which is why it runs
last in both teardowns.

## Why both paths may request it

One logout can run both teardowns (the flow's confirm and
the app's stop), so the flush can be requested twice for
one logout. That is benign by construction:
`DiagnosticsReporter::flush()` on an empty queue sends
nothing and returns an empty list, and two overlapping
flushes can at most re-POST one report (each iteration
takes the queue front under a short lock, POSTs outside
it, then erases by value) — the ingest dedupes by report
id. The file-pruning loop deletes only the ids the flush
returned, so a duplicate id deletes a file that is
already gone, harmlessly.

## What this does not do

- It does not change what is captured or queued — only
  when the queue is sent.
- It does not touch the transport: delivery still waits
  on the ingest endpoint being live (see
  docs/M1-DIAGNOSTICS.md). With no HTTP client (the
  Linux console build) or an unreachable endpoint, the
  flush keeps everything queued, honestly.
- It does not wire the hooks to the shell: main.cpp does
  not construct VrApp or LogoutFlow yet, so the Win32 leg
  wires `VrAppHooks::request_diagnostics_flush` and
  `LogoutTeardownHooks::request_diagnostics_flush` to
  `flush_reports_async()` when it builds the app object
  (Windows-gated, like the rest of that leg).
- It does not flush at quit-before-login or at a crash:
  a crash still leaves its marker + queue for the next
  launch's flush, by design.

## Verification

Harness: 69 new checks, 6992 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 6992 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers the step name, the event name, the
full logout confirm (five steps, the flush last, every
hook once, the flush as the last teardown event), the
empty-hook skip, cancel and refused confirms requesting
nothing, the invalid panel requesting nothing, the quit
confirm flushing too, the wired app stop (the hook reads
the teardown state at fire time — resumer stopped,
play-time stopped, panel closed — so the order is proven,
not assumed; start and tick request nothing; the stop
emits stopped then flush-requested), the unwired app
stopping fine with no flush event, refused stops (no
session, backwards clock) requesting nothing, and the
invalid app requesting nothing. One ctest run in this
session failed transiently and passed on rerun with no
diagflush failure in any run — the known pre-existing
app-resume load flake (M12.1), not this section.

## Files

- `include/linkpoint_oculus/xr_logout.h` +
  `src/xr_logout.cpp` — the flush hook, the step name,
  the last confirm step.
- `include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`
  — `VrAppHooks`, the `kDiagnosticsFlushRequested`
  event, the last stop_session step.
- `tools/probe_harness.cpp` — the `diagflush` section.
- Queue docs: `docs/M12-APP.md` (M12.6 checked) +
  `docs/SCOPE.md` (M12.6 line).

All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-
HEADSET until a Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against a real
linkpoint_base.dll — the harness proves the flush is
requested in the right order, not what the endpoint does
with the reports.
