# M6.6 in-VR text entry (Dec 4, 2026)

The M6.6 logic half: the missing leg from M4 chat — a
laser-pointer keyboard panel the wearer types on with the
Touch trigger, feeding the chat log's local echo —
`VrKeyboard` (`include/linkpoint_oculus/xr_keyboard.h` +
`src/xr_keyboard.cpp`).

## What it holds

- **Fixed 5-row key map** — one key per cell, addressable
  by (row, col) so the panel leg can map the aim ray's
  panel uv straight onto a key:
  - row 0: `1 2 3 4 5 6 7 8 9 0`
  - row 1: `q w e r t y u i o p`
  - row 2: `a s d f g h j k l`
  - row 3: `shift z x c v b n m backspace`
  - row 4: `space enter dismiss`
  Digits shift to `! @ # $ % ^ & * ( )`, letters shift to
  upper case. `keyboard_key_at()` / `keyboard_row_count()`
  / `keyboard_row_key_count()` expose the map; a cell
  outside the layout is a lookup miss (false, no error).
- **One-shot shift** — pressing shift arms it, the next
  character key types its shifted label and disarms it.
  Pressing shift while armed disarms it. Space, backspace,
  enter and dismiss do NOT consume shift — only a
  character key does — so shift, space, letter still types
  the capital. (A caps lock is a future leg, not this one.)
- **Edit buffer with a cap** — the draft, capped at
  `max_chars` (default 1024, the `ChatConfig`
  `max_text_chars`, so a submitted draft always fits the
  log; the config accepts 1–4096). A character key past
  the cap is refused: the buffer is untouched, the shift
  stays armed, `last_error` is set, no event. Backspace
  on an empty buffer is a no-op success (nothing to
  delete, no event) — a normal idle press, not an error.
- **Submit / dismiss** — the enter key submits: the draft
  must be non-empty (an empty submit is refused, like the
  log refusing empty text), the submitted text is carried
  on the `kSubmitted` event and the buffer + shift clear.
  The dismiss key clears the draft and the shift and emits
  `kDismissed`; dismissing an empty draft still succeeds.
  `submit()` / `dismiss()` are the same paths the mirror
  window can drive without the panel.
- **Feeding the chat log** — `submit_to_log()` posts the
  draft to a `ChatLog` as a local echo (`from_self`) and
  clears it on success: that is the keyboard's whole job.
  It refuses — leaving the draft untouched — when the draft
  is empty, the agent id / display name is invalid, or the
  log refuses the post (backwards clock, bad config, or a
  draft past the log's own text cap); the log's own error
  is carried into `last_error`.
- **Events** — every `press_key()` / `submit()` /
  `dismiss()` / `submit_to_log()` call clears `events()`
  first and then pushes that call's events, so `events()`
  always reads as "what this call did": `kCharTyped`
  (the appended character), `kBackspace`, `kShiftChanged`
  ("armed" / "cleared"), `kSubmitted` (the draft),
  `kDismissed`. A refused call emits no events and leaves
  the buffer and the shift untouched. `clear()` is silent
  (no event) and always succeeds.
- **Refusals leave the state untouched** — a cell outside
  the layout, a bad config, a character past the cap, or
  an empty submit all refuse with `last_error` set and the
  draft and the shift exactly as they were.

## What it is not

- No OpenXR calls and no rendering: the Filament leg that
  draws the keyboard panel and maps the aim ray's panel uv
  to a (row, col) cell is Windows-gated; what the panel
  looks like is Joe's call when work reaches it.
- No grid traffic: the post goes to the shell-side `ChatLog`
  only. No `lp_*` chat surface exists in linkpoint-base
  yet — the log post is the shell-side state the core
  calls will feed when that surface lands (follow-up, not
  a blocker), and the shell invents no chat protocol.
- No text entry anywhere else yet: the mirror window still
  takes login credentials through its own Win32 controls;
  the keyboard feeds chat, not login.
- UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
  Windows + Rift run proves the real keyboard panel.

## Verification

Direct `g++ -Wall -Wextra` clean; CMake build clean;
`probe_harness` 1834 checks / 0 failures (212 new) direct
and via CMake + ctest (login-controller tests included).
