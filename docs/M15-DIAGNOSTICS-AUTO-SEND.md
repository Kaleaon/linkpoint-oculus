# M15.6 diagnostics auto-send owned by the app (Dec 5, 2026)

`VrApp` owns the M1 diagnostics auto-send toggle
(`include/linkpoint_oculus/xr_app.h` + `src/xr_app.cpp`):
`set_diagnostics_auto_send()` moves both halves of the
toggle in one app call — the persisted choice and the
live reporter flag — so the mirror window's auto-send
checkbox never drives the prefs or the reporter by hand,
and `startup()` applies the persisted value to the
reporter too, so the app is the owner of the application
step main() performs before the crash marker is restored.
The choice survives a relaunch (write-through on every
change) and survives logout (a stop never touches it).

## The app call

- **`set_diagnostics_auto_send(enabled)`** — set the
  toggle as an app call. One call moves both halves:
  the wired `DiagnosticsPrefs` first (write-through, so
  a crash right after the click still leaves the choice
  on disk), then the wired `DiagnosticsReporter`
  (`set_enabled`), so the reporter and the checkbox
  agree in the same call instead of at the next launch.
  With prefs wired but no reporter, the choice still
  persists and the leg applies it at the next launch;
  with a reporter wired but no prefs, the call refuses
  — the prefs is the toggle's home, and a reporter-only
  set would silently stop persisting. Neither half emits
  events, so the set emits none either — a successful
  set clears events() and pushes nothing. Refuses on an
  invalid app or with no prefs wired. Does NOT require
  a session running — the toggle is process state, not
  session state, the way the mic's mute is — and is not
  a clock call: neither half keeps time, so it takes no
  now_s and never moves the app's clock floor.
- **Reads** — `diagnostics_auto_send()` (the persisted
  choice when prefs are wired — the authority, so a
  reporter driven by hand never overrides it — the
  reporter's live flag when only a reporter is wired,
  true when neither is wired, the default ON per Joe's
  order), and the `diagnostics_prefs()` /
  `diagnostics_reporter()` accessors.
- **startup()** — applies the persisted value to the
  reporter when both are wired, on the success path
  (after the gate decision). main()'s
  `init_diagnostics` still performs the application
  before the crash marker is restored — that restore
  precedes any VrApp, so main()'s ordering stands and
  startup()'s application is the same value re-applied,
  not a second decision.

## Wiring

The app takes two optional trailing arguments: a
`DiagnosticsPrefs*` (22nd) and a `DiagnosticsReporter*`
(23rd). The queue text named only the prefs, but the
toggle has two halves — the persisted choice and the
live reporter flag — and the app call must move both
in one call, or the mirror checkbox and the reporter
disagree until the next launch; the reporter is the
second trailing argument. Both are always valid — the
prefs keeps no invalid state (only the exact
"auto_send=0" disables) and the reporter keeps none
either — so neither ever makes an invalid app, the way
a wired mic never does. Neither is in VrAppPanels:
neither is a panel, and there is no fill rule — the
caller hands both as trailing arguments, the way the
meter is handed (M15.5).

## What is NOT here

- The transport: no `lp_*` surface and no ingest
  endpoint change — delivery still waits on the Vercel
  ingest, and a flush on an empty queue still sends
  nothing. The toggle gates capture, not the endpoint.
- The Win32 leg wiring the mirror window's auto-send
  checkbox to `set_diagnostics_auto_send()` — the
  checkbox still drives the reporter + prefs directly
  today, the same two calls the app call now makes, so
  the two paths agree; the leg's switch to the app call
  is the next chunk (Windows-gated).
- Any change to what is captured or redacted — the
  report schema, the redactor, and the queue are
  untouched.

## Verification

Harness section "M15.6 diagnostics auto-send owned by
the app" in `tools/probe_harness.cpp`: the wired case
(the toggle starts ON, one call turns it off in the
prefs, in the reporter, and on disk, and back on again
the same way; a fresh prefs object over the same file
reads the choice back; the set moves no clock — a
session starts at 0.0 after the toggles; in-session
and post-stop sets run; the stop leaves the toggle
alone), the startup case (a prefs file holding off
disables a reporter that starts enabled, a prefs file
holding on re-enables one driven off by hand), the
prefs-only case (the set runs and persists, the read
follows the prefs), the reporter-only case (the set
refuses, the reporter is untouched, the read follows
the reporter), the unwired case (the set refuses, the
read defaults ON), the invalid-app case, and the
capture-gating case (off through the app call means
capture() queues nothing, on means it queues).

Harness 8542 checks, 0 failures (52 new).

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset and
a real checkbox click.
