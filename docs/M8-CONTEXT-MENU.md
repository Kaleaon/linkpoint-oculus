# M8.7 object context menu (Dec 4, 2026)

The M5.1 picker's context action as a real menu — the answer
to "what can I do with this thing?" for someone in a headset
who cannot right-click a mouse.

## What it is

`ObjectContextMenu` (`include/linkpoint_oculus/xr_context_menu.h` +
`src/xr_context_menu.cpp`) — four fixed rows on the M7.1 panel
pattern, 0.9 m wide and 0.4 m high, centred 1.5 m in front of
the wearer at 1.6 m up, facing +X:

- **Touch** — the SL touch action on the object.
- **Sit here** — sit on the object.
- **Pay** — pay the object (the amount is the object's, not
  the menu's — the menu only names the action).
- **Close** — hides the menu.

The menu is opened for one object at a time: `open()` takes
the grid object id, and the menu closes itself after an
action is chosen — SL behaviour: choosing closes the menu —
or when Close is clicked. Choosing an action emits kAction
(which action, on which object) followed by kClosed; Close
emits kClosed alone. The app maps kAction to the `lp_*`
object-action surface when it exists; the menu never
executes anything itself.

Availability is per object: the app feeds which actions the
object actually supports through `set_available()` (the grid
data, once the core surface lands). All three actions start
available — the shell does not know the object's
capabilities until the core tells it — and `open()` resets
availability to all-available, so a stale "pay unavailable"
never leaks from one object to the next. An unavailable row
reads "<Action> (unavailable)" and its click is refused
(last_error says so, no event, the menu stays open).
`summary_line()` is one line for the mirror window —
`"menu: <object id> (touch, sit, pay)"` listing only the
available actions, or `"menu: closed"`.

Wiring is two shortcuts, mirroring the other panels:
`handle_pick_event()` takes a picker's `PickEvent` and opens
the menu for a kContext event (anything else is ignored);
`handle_ui_event()` takes a `UiPointer` click on this
panel's id. The frame loop feeds the picker context event
here and the pointer click here — the menu never reads the
aim ray itself. A click exactly on a row boundary belongs
to the row below it, the same convention as the settings,
logout, teleport, friends, and region panels, with the same
`+1e-9` epsilon (with four rows every boundary is exact in
binary floating point, so the epsilon is belt-and-braces —
all panels share one formula, and this one is no exception).

## Verification

Harness 3658 checks / 0 failures (188 new) — direct `g++
-Wall -Wextra` clean, CMake build clean, ctest passed, 5
sequential reruns clean, console entry still prints the honest
no-runtime / not-linked lines. The end-to-end check runs the
whole path the app will wire: picker squeeze-click on an
object emits kContext, the menu opens for it, and a
laser-pointer click on the Touch row (ray aimed at v 0.875)
chooses touch and closes the menu. One test bug caught before
landing: the refused-clicks check first expected the kOpened
event to survive a refused click — but the family pattern
clears the event list at the start of every click, so a
refused click leaves no events; the implementation was right.
A first ctest run also failed four timing-sensitive resume
checks once (they passed on every direct rerun and the next
ctest) — a load flake in the resumer tests, not this change.

## What is NOT here

- Executing touch / sit / pay: no `lp_*` object-action
  surface exists in linkpoint-base yet (follow-up, not a
  blocker). The shell names the choice and invents no
  object protocol — an action the app has not confirmed
  available is labelled "(unavailable)", never executed.
- The Filament leg drawing the menu and where it floats are
  Windows-gated; where the menu lives is Joe's call when
  work reaches it.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing here has
run against a real headset. UNVERIFIED-AGAINST-REAL-DLL: the
object capabilities have never come from live grid data.
