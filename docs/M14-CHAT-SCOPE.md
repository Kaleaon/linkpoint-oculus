# M14.5 chat scope owned by the app (Dec 5, 2026)

## What it is

`VrApp` takes an optional trailing `ChatScopeSelector*` and owns
the M9.6 chat scope: `set_chat_scope()` /
`set_chat_whisper_target()` are app calls, and
`chat_scope()` / `chat_scope_target_id()` /
`chat_scope_target_name()` / `chat_scope_ready_to_send()`
read it as app calls. It closes the follow-up the M14 queue
left open: main.cpp stops driving the selector by hand, and
the M11.6 voice line reads state the app itself keeps
current (the line is assembled from the same selector, and
the app's per-tick cached block refresh already carries it
to the mirror window).

The selector's own `set_*` paths emit no events — they are
the app's restore path — so the app emits the change
itself: one `kChatScopeChanged` for a scope set, one
`kChatScopeTargetChanged` for a target pick, each carrying
the scope + whisper target id + name after the call. A set
that changes nothing is a no-op success with no event,
the way the selector's click on the already-current scope
is. The change may move the target as well as the scope
(Whisper keeps a listed stored target, otherwise picks the
nearest avatar; Nearby / Shout clear it), so the app
compares the scope + target before and after the call —
not the call's return — to decide whether anything
changed.

## Why the sets require a session (and the reads do not)

Every app call that touches a panel requires a session
running — the keyboard openings, the details open, the
search clear — and the scope sets follow them: the scope
is chosen in-world, on the scope panel the session
registers at start, and a message (the thing a scope is
for) only exists inside a session. The mic is the
documented exception because it is process state the
wearer drives from launch; the scope is not that. But a
stop never resets the scope: the selector keeps no session
concept and has no reset, so the choice survives logout
like the mic's mute, and the next session starts on the
scope the wearer last picked. The reads never require a
session — the mirror window prints the scope before login
and after logout, and `ready_to_send()` is a pure read of
the selector. The sets are not clock calls either: the
selector keeps no time, so they take no `now_s` and never
move the app's clock floor.

## Rules

- A successful set clears `events()` first and then emits
  the one change event, so `events()` always reads as "what
  this call did" — the `start_session` / `tick` pattern, not
  the `clear_chat_search` pattern (which emits no app event
  and leaves `events()` alone). A no-op success (setting
  the current scope with the same target the re-pick would
  keep, picking the target already picked) emits no events.
  A refused call leaves the selector untouched, sets
  `last_error` from the selector, and leaves `events()`
  empty.
- Refusals: an invalid app, no scope selector wired, no
  session running, an out-of-range scope, or an empty /
  unlisted whisper target id. A wired invalid selector
  (a null roster or rig) makes an invalid app at
  construction, the way a wired invalid notifier, dispatch,
  keyboard, or gate does.
- The selector fills the app's scope calls from
  `VrAppPanels` too: when it is wired only through the
  panels struct (the trailing argument left null), it is the
  selector the app drives — the caller names it once, in
  the struct, and gets both the panel registration (M13.3)
  and the scope ownership; a trailing selector, when one
  is given, wins, the way the trailing details panel wins
  over the struct's.
- The whisper target survives the avatar leaving: the id
  and the stored name are kept, `ready_to_send()` reads
  false while the target is not listed, and setting
  Whisper again clears the target it can no longer reach
  (the selector's own re-pick rule, unchanged).
- A stop never touches the scope, and a start never
  touches it either: the scope and the target the wearer
  last picked are still there when the next session starts.
- `scope()` exposes the wired selector for the Win32 leg
  to read `summary_line()` through; the leg that refreshes
  the panel geometry once per frame is still the frame
  loop's — the app does not refresh the panel in `tick()`.

## What it does not do

- It does not send chat: sending with a scope still waits
  on the `lp_*` chat surface in linkpoint-base, which does
  not exist yet. The scope only decides where the next
  message would go.
- It does not change the selector, the mirror status voice
  line, or the session lifecycle: the scope, the target,
  and the re-pick rule are all M9.6's, unchanged, and the
  voice line still reads them through the `MirrorStatus`
  pointer it already holds.
- It does not touch the Win32 leg: the leg binding the
  scope panel's rows to the Touch click and painting the
  panel is still Windows-gated. No `lp_*` surface is
  involved.

## Verification

Harness section `appscope` in
`tools/probe_harness.cpp`: the scope set case (Shout
sets and emits one scope-changed carrying the scope with
an empty target, the same scope again is a no-op success
with no events, Nearby sets back, an out-of-range scope
refuses with the scope untouched, no clock move); the
whisper target case (Whisper picks the nearest avatar and
emits scope-changed with the picked id + name, picking
another target emits one target-changed, the same target
again is a no-op, Nearby clears the target, an unlisted
id and an empty id refuse); the empty-roster whisper case
(the scope sets with no target and `ready_to_send()` reads
false); the target-left case (the stored id + name survive
the leave, ready reads false, setting Whisper again clears
the unreachable target); the no-session case (the sets
refuse before the first start and after logout, the reads
work without a session, neither start nor stop touches the
scope); refusals (no scope wired — the sets refuse and the
reads fall back to Nearby / empty / not ready; an invalid
app — the sets refuse with the selector untouched);
wiring (a selector wired only through `VrAppPanels` drives
the app's scope calls, a trailing selector wins over the
panels one, a wired invalid selector makes an invalid
app). Harness total rises from 7845 to 7954 checks (109
new), 0 failures.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
Windows + Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
