# M13.3 panel registration owned by the app (Dec 4, 2026)

The app registers the panels it knows with the panel
manager at session start. Until now the thirteen plain
in-VR panels each tracked their own visibility flag and
the manager only knew the panels main.cpp remembered
to register before the first open — nothing stopped
the first frame from opening a panel that was never
registered, and the M13.2 open chain had to refuse
an unregistered details panel rather than open it.
This item closes that gap: `VrApp` takes an optional
trailing `VrAppPanels` struct — the thirteen panels,
each nullable — and `start_session` registers every
wired one with the manager, so the one-open invariant
holds from the first frame.

## What the app does

- **The struct.** `VrAppPanels` lists the panels the
  app knows, in PanelId order: settings, teleport,
  chat, friends, help, mute, gesture picker, canned
  phrases, region, name tags, chat scope, avatar
  details, onboarding. Every pointer is optional —
  a null entry is never registered — and the caller
  keeps the panels alive for the app's lifetime, the
  same as every other subsystem. LogoutFlow and
  ObjectContextMenu stay outside by design: they
  open with a mode / an object, which open(id)
  cannot express (see xr_panel_manager.h).
- **Registration at start.** `start_session` calls
  `register_panels()` before the idle reset and the
  play-time start, so a refusal leaves the session
  untouched. Each wired panel registers through the
  manager — chat through `register_panel_with_show_hide()`,
  so opening it still marks the log read, the rest
  through the plain `register_panel()` form.
  Registration hides the panel, so nothing is open
  until the app opens it, and the manager's
  `current()` is kNone after start.
- **Already registered is skipped.** A panel already
  registered — by hand, or by an earlier session —
  is skipped, so a stop / start registers nothing
  twice and a caller that registered a panel by
  hand before handing the app over is not punished
  for it. A registration refusal is unreachable
  for a real panel (the manager refuses only a
  double registration, which the skip covers, or a
  null callback) — but if it ever fired, the start
  refuses with the manager's error before the
  play-time session starts.
- **No manager, no registration.** With no manager
  wired nothing registers and the session starts
  as before — the panels stay as they were, since
  no manager hides them. The app never pretends
  the invariant holds without a manager.
- **The details panel fills the open chain.** When
  the details panel is wired only through
  `VrAppPanels` (the trailing details argument left
  null), it fills the app's details pointer too —
  the struct is the one place the caller lists the
  panels, and the app does not make the caller name
  the details panel twice to get both halves of
  M13.2 / M13.3. An explicitly passed details panel
  wins over the struct's when both are given.
- **Refusals.** `start_session` refuses on an
  invalid app, a bad / backwards clock, or a
  session already running, as before — and now on
  a registration refusal, before anything starts.
  Registration emits no app event and never moves
  the clock floor.

## What this closes

- The M13.2 open chain no longer needs hand
  registration: the app registers the details panel
  itself at start, so a friends-panel click opens
  the details panel through the manager with no
  caller-side setup — the harness proves it end to
  end (friends opens, Ada is clicked, the details
  panel opens for "a1" / "Ada" with the manager
  recording it).
- The chat panel's read-marking survives the app
  owning registration: because the app registers
  it through the show/hide form, opening chat
  still clears the unread badge — the harness posts
  one unread message before start and checks the
  badge clears on open.

## Harness

91 new checks (`appreg:`), 7293 total / 0 failures
(direct `g++ -Wall -Wextra` clean, CMake build clean,
ctest passed, direct harness binary 7293 / 0, console
entry prints the honest no-runtime / not-linked lines).
The section covers the fully wired app (all thirteen
register at start and hide, chat opens through the
show/hide form and marks the log read, settings
opening closes chat, the friends-to-details chain
runs with no hand registration, stop / start
registers nothing twice), partial wiring (two panels
in, two registered, the rest unregistered and still
visible), no manager wired (the session starts and
the panels stay visible), a panel registered by hand
before start (skipped, still thirteen total), the
explicit details argument winning over the struct,
the invalid app (the start refused, nothing
registered), and the empty struct (the session starts,
nothing registers). Three sequential ctest runs clean,
no resume-fail flake this run.

## What is NOT here

- Panel registration does not change what the panels
  do — it only tells the manager they exist. The
  Win32 leg painting the panels is Windows-gated
  (main.cpp does not construct VrApp yet). The
  one-open invariant still needs the manager: an
  unwired app opens panels the old way, outside it.
- LogoutFlow and ObjectContextMenu stay outside the
  manager by design (see above) — M13.3 does not
  change their open paths.
- The Filament leg drawing the panels is
  Windows-gated. No `lp_*` surface is involved.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it against a real headset,
and UNVERIFIED-AGAINST-REAL-DLL until proven against
live grid data.
