# M9.6 chat scope selector (Dec 4, 2026)

The sixth item of the M9 queue (docs/M9-COMMUNICATION.md):
`ChatScopeSelector` — which scope the wearer's next chat
message goes to, as a panel on the M7.1 pattern, so the
wearer can pick the scope and the whisper target without
taking the headset off. Logic half only.

## What it is

- **Scopes follow the SL chat ranges:** Nearby (say) 20 m,
  Whisper 10 m to one avatar, Shout 100 m. The ranges are
  the viewer-side statement of where a message goes — the
  shell sends nothing itself.
- **Rows, top to bottom, read live from the roster every
  time they are needed:** rows 0..2 are the scopes
  ("Nearby (20 m)", "Whisper (10 m)", "Shout (100 m)",
  the current scope marked " [current]"), then — only
  while the scope is Whisper — one row per nearby avatar
  in ground-plane nearest order from the rig's feet (the
  same order as the friends panel, ties by id), "Name —
  12.3 m" with " [target]" on the selected target, and
  the last row is always Close. The panel height follows
  the live row count (0.1 m per row) — `refresh()`
  recomputes it, the frame loop calls `refresh()` once per frame
  (the roster moves every frame), the constructor calls
  it once, and a scope change refreshes the geometry
  itself, so the height never lags a click that adds or
  drops the target rows. An avatar who left after the
  panel opened simply stops being a target row.
- **Clicks:** a scope row sets the scope (kScopeChanged);
  clicking Whisper keeps the previous target when it is
  still listed, otherwise picks the nearest avatar when
  one is nearby; with an empty roster the scope still
  becomes Whisper with no target (`ready_to_send()` is
  false until a target is picked — the send is refused
  there, not here). Clicking Nearby or Shout clears the
  whisper target. Clicking the scope that is already
  current is a no-op success with no event — unless
  applying it would change the target (Whisper with no
  target picks the nearest avatar when one is nearby),
  which the before/after comparison decides. A target
  row sets the whisper target (kTargetChanged) and keeps
  the scope Whisper. Close hides the panel (kClosed). A
  click on a target row whose avatar left since the panel
  was drawn is refused rather than inventing a target.
  `handle_ui_event()` wires the laser pointer in.
- **The whisper target survives the avatar leaving** (the
  id and the name picked are stored, like the mute set's
  rule) — `ready_to_send()` reads false while the target
  is not listed, and the summary line shows the stored
  name + " (left)". Picking a new target, or switching
  scope away from Whisper, drops the stored target.
- **The row boundary rule is the family one:** a click
  exactly on a row boundary belongs to the row below it,
  with the same `+1e-9` epsilon as the settings, logout,
  teleport, friends, region, chat, details, and mute
  panels.
- **The summary line** is the one line the mirror window
  draws: "chat scope: nearby (20 m)", "chat scope:
  whisper to Ada (10 m)", "chat scope: whisper (no
  target)", "chat scope: shout (100 m)" — the stored
  target name + " (left)" when the target left.
- **Direct setters for the app's restore path:**
  `set_scope()` (Whisper keeps a listed stored target,
  otherwise picks the nearest; Nearby / Shout clears)
  and `set_whisper_target()` (sets the scope to Whisper,
  refused for an id not listed) — both silent, no event.

## What it is not

- **Not a grid-side chat send.** There is no `lp_*` chat
  surface in linkpoint-base yet — sending a message with
  a scope waits on it (follow-up, not a blocker), and
  the shell invents no chat protocol.
- **Not rendered yet.** The Filament leg drawing the
  panel and where it floats in the world are
  Windows-gated; where the panel lives is Joe's call
  when work reaches it.

## Verification

Harness 4556 checks / 0 failures (173 new) — direct
g++ -Wall -Wextra clean, CMake build clean, ctest passed,
3 sequential direct reruns clean, console entry still
prints the honest no-runtime / not-linked lines.
Coverage: scope ranges / names / config validation,
row kinds / labels / the `+1e-9` row-boundary epsilon,
scope clicks (including the no-op re-click and the
re-click that picks a newly arrived avatar), whisper
targets in ground-plane nearest order (an avatar 50 m
up but 2 m away horizontally sorts ahead of one 3 m
away on the ground — the same fix as the friends
panel), target clicks, the target surviving a leave
with `ready_to_send()` false and " (left)" in the
summary, hidden / NaN / out-of-range refusals, the
`handle_ui_event()` wiring, and `set_scope()` /
`set_whisper_target()` as the restore path.
The harness caught a real design bug before landing:
a click that switched the scope to Whisper added the
target rows but left the panel height at the old 4-row
value until the next per-frame `refresh()` — a scope
change now refreshes the geometry itself
(`apply_scope()` / `set_whisper_target()`).

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: nothing
here has run against a real headset. Sending chat with
a scope waits on the `lp_*` chat surface in
linkpoint-base (follow-up, not a blocker); the Filament
leg drawing the panel is Windows-gated.

## Files

- `include/linkpoint_oculus/xr_chat_scope.h`
- `src/xr_chat_scope.cpp`
- `docs/M9-CHAT-SCOPE.md` (this file)
- `docs/M9-COMMUNICATION.md` (M9.6 checked)
- `docs/SCOPE.md` (M9.6 checked)
