# M7 session continuity & integration (Dec 4, 2026)

M1–M4 landed the shell, M5 landed viewer-feature parity,
M6 landed comfort, settings, and session polish. M7 is
the integration pass: the pieces M1–M6 built start working
together — the settings the panel changes, the session the
login controller holds, the status the mirror window
shows — and the session survives the things that
interrupt it (a dropped connection, a closed panel, a
headset taken off). Each item follows the same split as
M1–M6 — the harness-provable logic half lands here
first, the Filament / Win32 leg and any `lp_*` core
surface follow when their gates clear. The shell never
reimplements protocol: anything that needs the grid waits
on linkpoint-base.

## Queue (in order)

- [x] **M7.1 in-VR settings panel** (Dec 4, 2026):
  `SettingsPanel` — the M6 comfort settings wired to the
  M3 laser-pointer UI: seven clickable rows on one panel
  (turn mode toggle, snap angle cycle, locomotion toggle,
  posture toggle, walk speed step, vignette cycle, reset
  to defaults), `handle_ui_event()` taking a UiPointer
  click straight off the aim ray, `row_label()` for the
  Filament leg and the mirror window — see
  docs/M7-SETTINGS-PANEL.md. Pure shell preferences, no
  `lp_*` surface involved. The Filament leg drawing the
  panel and where it floats in the world are
  Windows-gated; where the panel lives is Joe's call
  when work reaches it.
- [x] **M7.2 session resume / reconnect** (Dec 4, 2026):
  `SessionResumer` — the login controller extended: a
  dropped session reconnects on an exponential backoff
  (base 1 s, doubling, capped at 60 s, 5 attempts), the
  mirror window shows reconnecting vs failed, and the
  session's settings and roster survive the drop — see
  docs/M7-RESUME.md. The password lives in memory while
  the session is live (zeroed on stop) so a drop can
  reconnect without retyping. Base-gated where it needs
  a real `lp_reconnect` surface; until then the shell
  replays `lp_login`.
- [x] **M7.3 mirror-window status consolidation** (Dec 4,
  2026): `MirrorStatus` — one five-line status block for
  the mirror window (login + frame timing + boundary +
  idle / away + comfort summary), assembled from the
  subsystems that already exist, with a `warning_active()`
  signal (boundary warning / away / failed login / failed
  retries) — see docs/M7-STATUS.md. Pure shell
  presentation, no `lp_*` surface involved. The Win32 leg
  that paints the block is Windows-gated.
- [x] **M7.4 in-VR logout / quit flow** (Dec 4, 2026):
  `LogoutFlow` — a confirm panel (the M7.1 panel
  pattern: two rows, confirm / cancel, `handle_ui_event()`
  taking a UiPointer click straight off the aim ray),
  logout and quit sharing one teardown in order (frame
  loop stops, resumer stops, bridge logs out, bridge
  unloads), the resumer's stored password zeroed before
  the logout — see docs/M7-LOGOUT.md. The Filament leg
  drawing the panel and where it floats are
  Windows-gated; where the panel lives is Joe's call.
- [x] **M7.5 quick teleport panel** (Dec 4, 2026):
  `TeleportPanel` — landmarks + home on one panel (the
  M5.5 `LandmarkStore` + the M3 rig's teleport, wired to
  the M7.1 panel pattern: Home row, one row per landmark
  in name order, Close row; `refresh()` grows the panel
  height with the store; the rig move is local only) —
  see docs/M7-TELEPORT.md. Teleport execution waits on
  the core; the panel + target selection is pure shell
  logic.
- [x] **M7.6 first-run onboarding in VR** (Dec 4, 2026):
  `OnboardingFlow` — the ToS + comfort defaults as a
  walkthrough in the headset (Welcome / Terms / Comfort /
  Done on the M7.1 panel pattern, the M1 `TosAcceptance`
  record + the M6 defaults, the Terms step skipped when
  the grid is already accepted, Back retracing the path
  actually walked, completion persisted as `done=1`) —
  see docs/M7-ONBOARDING.md. **The M7 queue is now
  complete.**

## Not in M7

- Anything SteamVR-specific; Quest standalone (different
  model, different repo if Joe ever wants it — see
  SCOPE.md).
- The M2 Filament seam and the real `xr*` action reads stay
  Windows-gated wherever they sit; the M1 first Windows
  build and first run against a real `linkpoint_base.dll`
  stay Joe/hardware-gated.
- M5.6 voice chat transport stays a base/core question —
  it is not in M7 either; it moves when the core does.

## Labels

Everything in this queue is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it,
and UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data.
