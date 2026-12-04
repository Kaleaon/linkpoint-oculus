# M8.1 toast / notification queue (Dec 4, 2026)

The wearer is in a headset and cannot glance at a desktop:
the shell has to tell them what just happened — login
succeeded, teleport done, a friend arrived, the session is
reconnecting — without opening a panel. `ToastQueue`
(`include/linkpoint_oculus/xr_toast.h` +
`src/xr_toast.cpp`) is the logic half: a transient stack of
short messages, four kinds, a 5 s default lifetime, a cap
of four live toasts with the oldest dropping.

## Rules

- Four kinds — info / success / warning / error — named
  by `toast_kind_name()` ("info", "success", "warning",
  "error"; "unknown" for anything else).
- `post(kind, text, now, lifetime = 5.0)`: refuses an empty
  text, a non-finite `now` or lifetime, a lifetime <= 0, or
  a `now` behind the queue's clock — a refused post leaves
  the queue alone and sets `last_error()`. The clock is the
  app's clock (the same one the chat log and the idle
  tracker read); the queue never reads a clock itself.
- A repeated kind + text does not stack: posting a toast
  whose kind and text match a LIVE toast refreshes the
  live one's posted time (and lifetime, when the new call
  passes one). The refreshed toast keeps its slot in
  oldest-first order — only its expiry moves. A refresh
  never drops anything.
- A new toast at the four-toast cap drops the oldest live
  toast. Expired toasts do not count against the cap —
  `post()` prunes before counting.
- `tick(now)` prunes expired toasts. A toast is live while
  `now - posted_at < lifetime`: the expiry boundary is
  EXCLUSIVE, like the M4 chat retention prune — a toast
  whose age is exactly its lifetime is gone. `tick()`
  refuses a backwards clock the same way `post()` does.
- `visible()` returns the live toasts, oldest first,
  filtered against the queue's clock; `count()` is its
  size. `dismiss_all()` clears the queue.

## What the harness proved

- 107 new checks / 0 failures (harness 2794 total): kind
  names, default + custom lifetimes, oldest-first order,
  the four-toast cap with the oldest dropping, refresh
  (same kind + text, same text different kind, same kind
  different text, refresh after expiry is a fresh post,
  refresh keeps its slot, refresh at the cap drops
  nothing), the exclusive expiry boundary (live 1 ms
  before, gone at exactly the lifetime), mixed-lifetime
  pruning, backwards-clock refusals on post and tick,
  every invalid post (empty text, NaN / +inf now, zero /
  negative / NaN lifetime) leaving the queue alone, and
  dismiss_all.
- `visible()` re-checks liveness against the queue's clock
  instead of trusting the stored list, so the view never
  depends on the last prune having run; `post()` / `tick()`
  prune the stored list as well. The two agree: the clock
  only advances through `post()` / `tick()`, both of which
  prune first.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: the
Filament leg that draws the toasts and decides where they
float is not written; where they sit is Joe's call when
work reaches it. No `lp_*` surface is involved — pure shell
presentation, a sink for events the app already has (the
login controller, the resumer, the roster, the chat log).
