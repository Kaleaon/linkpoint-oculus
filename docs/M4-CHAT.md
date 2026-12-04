# M4 text chat / chat bubbles — logic half (Dec 3, 2026)

The second M4 chunk: the shell-side chat state the core chat feed
will drive. `include/linkpoint_oculus/xr_chat.h` +
`src/xr_chat.cpp`. Harness: 40 new checks (618 → 658), 0 failures.

## What it is

- **History** — `ChatLog` owns nearby-chat messages in arrival
  order (oldest first). `post()` stamps `posted_s` from the
  caller clock, which must never go backwards (a backwards
  `now_s` is refused, log untouched). The cap is 100 messages
  by default: past it the oldest drops. Retention is 300 s by
  default: `prune()` drops messages older than that, with the
  boundary exclusive (exactly-retained stays, matching the
  roster's prune).
- **Local echo** — a message the wearer sends is posted with
  `from_self` set, so it lands in the same history and the same
  mirror-window list as remote chat, in order. The log takes
  finished text only; where the text comes from (mirror window,
  a future VR keyboard) is the caller's business. In-VR text
  entry is explicitly NOT in M1 (SCOPE.md) and is not defined
  here.
- **Unread badge** — `unread_count()` is the number of messages
  posted since `mark_read()`. The read watermark is a count of
  leading (oldest) messages considered read, so when the cap
  or a prune drops the front of the log the watermark slides
  with it and the unread count stays honest.
- **Bubbles** — `bubble_for()` returns the sender's latest
  live message: age (`now_s - posted_s`) within the 8 s
  lifetime, boundary inclusive (exactly-at-lifetime still
  shows). The anchor is the sender's feet position +
  0.35 m on +Z — the same head height as the roster's name
  tags, so a bubble and a tag stack. `visible` is the same
  geometry as `nametag_visible`: within 32 m and inside the
  0.9 rad half-FOV of the head forward. A bubble that exists
  but is out of range / behind the wearer still returns true
  with `visible = false`; a sender with no live message
  returns false with no error (a normal state, not a
  failure). The frame loop calls this once per frame per
  avatar the roster reports, passing the roster's position
  for the sender — `xr_chat` never calls into `xr_social`,
  so the two stay independently testable.

## Validation

- `valid_chat_message`: agent id non-empty (<= 128 chars),
  display name non-empty (<= 128), text non-empty (<=
  `max_text_chars` bytes, 1024 default; SL counts bytes).
- `valid_chat_config`: `max_messages` [1, 1000],
  `max_text_chars` [1, 4096], `bubble_lifetime_s` (0, 120],
  `bubble_max_distance_m` (0, 1000], `bubble_head_height_m`
  (0, 2], `bubble_half_fov_rad` (0, pi/2), `retention_s`
  (0, 86400]. A bad config refuses every mutating call.

## What it is not

- No `lp_*` chat surface exists in linkpoint-base yet — the
  log is the shell-side state those calls will feed
  (follow-up, not a blocker). The shell invents no chat
  protocol and sends nothing to the grid.
- The Filament leg that draws bubbles (and name tags) over
  avatars is the Windows-gated next chunk, same as the
  roster's rendering leg. No bubble has ever been drawn on a
  headset.
- No moderation, no chat channels (nearby only — IM is a
  later M4/M5 question), no text entry.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the real chat
feed, the bubble rendering, and any text entry have never run
against a runtime or a Rift. UNVERIFIED-AGAINST-REAL-DLL: the
log has only ever been fed by the harness.
