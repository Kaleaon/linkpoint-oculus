# M11.5 panel manager (Dec 4, 2026)

The wiring follow-up: one open panel at a time. The shell
has thirteen plain in-VR panels by now — settings (M7.1),
teleport (M7.5), chat (M9.1), friends (M8.3), help (M10.4),
mute (M9.3), gesture picker (M10.1), canned phrases
(M10.3), region (M8.5), name tags (M10.7), chat scope
(M9.6), avatar details (M9.2), onboarding (M7.6) — and
until now each one tracked its own visibility flag alone.
Nothing stopped two of them being open at once, and
nothing in the app knew which panel (if any) was open.
The `PanelManager` (`xr_panel_manager.h` /
`xr_panel_manager.cpp`) is the single owner of that
state. It adds no new panel and no new rendering: it only
flips visibility flags the panels already own.

## What it does

- The app registers each panel once, by `PanelId`, and
  the manager hides it at registration — nothing is open
  until the app opens it. Registration establishes the
  one-open invariant instead of hoping the app remembered
  to hide everything at startup.
- `open(id)` closes the panel that is already open (if
  any) and opens the requested one. Opening the panel
  that is already open is a no-op success with no events.
  `close()` closes whatever is open; `close_panel(id)`
  closes only that panel. `current()` is the open panel,
  or `kNone`.
- `current()` is always truthful about the panels: a
  panel can still hide itself — its own Close row sets its
  flag directly, the way every panel on the M7.1 pattern
  does — and `current()` notices the next time it is
  asked (the recorded panel reports not visible, so the
  manager drops it to `kNone` instead of claiming a closed
  panel is open). A `close()` after a self-hide is refused
  (nothing is open), and the panel opens again cleanly.
- Events, in order, per call: a displaced panel's `kClosed`
  comes before the new panel's `kOpened`. A refused call
  leaves the panel state alone and sets `last_error`.
  `close()` emits `kClosed` only when the manager actually
  hid a visible panel — a panel that already hid itself
  emits nothing, since the manager did not close it.

## Registration — three forms, because panels differ

Panels do not all expose the same visibility API, so the
manager takes the panel's own API as callbacks and never
assumes one:

- `register_panel()` — the plain `set_visible()` /
  `visible()` panels, the majority (settings, teleport,
  friends, help, mute, gesture picker, canned phrases,
  region, name tags, chat scope, avatar details,
  onboarding). The manager calls `set_visible(true /
  false)` and reads `visible()`.
- `register_panel_with_show_hide()` — panels with richer
  `show()` / `hide()`: ChatPanel. `show()` marks the log
  read and emits `kOpened`; `hide()` emits `kClosed`.
  Registering chat through the plain form would silently
  skip the read-marking the panel promises, so the show /
  hide form exists and the header says so. Opening chat
  through the manager marks the log read, exactly as
  opening it directly does.
- `register_slot()` — raw `show` / `hide` / `is_visible`
  callbacks the app supplies. That is the route for
  panels whose open path takes an argument or a mode, if
  the app ever wants them managed.

Registration refuses `kNone`, an id already registered,
a null panel, and a null callback.

## Deliberately outside the manager

Two panels stay outside, and that is a design decision,
not an oversight:

- **LogoutFlow** (M7.4): opening it picks a mode (logout
  vs quit) at open time, which `open(id)` cannot express.
  The flow keeps its own `request_logout()` /
  `request_quit()` open path and its own confirming state.
- **ObjectContextMenu** (M8.7): it opens for a specific
  object, which `open(id)` cannot express either. The
  M11.1 router opens it from the pick event.

Both keep their own open paths; the manager's `current()`
simply does not claim them. If the app ever needs one
open panel to include them, the slot form is the route —
but the mode / object has to come from somewhere, and
today it comes from the caller, not the manager.

## What it does not do

- No rendering, no OpenXR calls, no grid traffic. The
  Filament leg that draws the panels and where they float
  are Windows-gated, as with every panel.
- No persistence: which panel was open is session state,
  not a setting. Reopening the last panel across runs is
  not designed yet.
- The manager never owns a panel: panels are the app's,
  held non-owning through the registered callbacks, the
  same pattern as every other subsystem's non-owning
  pointers. The app must keep a panel alive while it is
  registered; unregistering is not offered because the
  app's panels live for the whole process.

## Verification

Verified on Linux: probe_harness checks / 0 failures
(110 new in the M11.5 section — names, empty-manager
refusals, registration refusals, registration hiding the
panel, open / displace / close / close_panel on real
panels, self-hide reconciliation, chat open marking the
log read through the show/hide form, a raw slot driving
a panel with no `set_visible` at all); direct g++
`-Wall -Wextra` clean; CMake + ctest clean; console entry
prints the honest no-runtime / not-linked lines.

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset or a real
linkpoint_base.dll.
