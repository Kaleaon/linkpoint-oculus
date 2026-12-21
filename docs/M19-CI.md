# M19 the first Windows build runs in CI (Dec 20, 2026)

M18 closed the last app-ownable logic gap. What remained
gated was not all hardware: the first Windows build
itself never needed a Rift, only MSVC — and GitHub
Actions has that. Until this item, nothing had ever
compiled the Win32 half of the shell
(`src/mirror_window.cpp`, `src/http_winhttp.cpp`, the
`wWinMain` entry): development is on a Linux VM with no
MSVC and no Windows SDK, so that half was written
against the docs and labelled UNVERIFIED-ON-WINDOWS on
faith. M19 prepares everything for the first Windows
build and lets CI run it, without faking the parts CI
cannot prove.

## Queue (in order)

- [x] **M19.1 CI: Windows + Linux build and harness**
  (Dec 20, 2026): `.github/workflows/ci.yml` builds on
  `windows-latest` (MSVC, the real viewer executable)
  and `ubuntu-latest` (console entry), runs the probe
  harness through ctest on both, and uploads the
  Windows executable as a workflow artifact. Three
  first-build blockers found by audit and fixed in the
  same commit:
  - CMake built the mock base only on non-Windows and
    ran `probe_harness` with no argument on Windows,
    while four harness blocks read `argv[1]`
    unguarded — a null path handed to `std::string`.
    The mock now builds on every platform, ctest
    passes its path everywhere, and those four blocks
    skip honestly when no path is given, like the
    blocks that already did.
  - The mock's `lp_*` entry points are plain
    `extern "C"`; a Windows DLL exports nothing by
    default, so `BaseBridge::load` could not have
    resolved them. CMake sets
    `WINDOWS_EXPORT_ALL_SYMBOLS` on the mock target.
  - The viewer's entry is `wWinMain` and every Win32
    call is the explicit `W` form, but nothing defined
    `UNICODE`/`_UNICODE`, so the MSVC linker would
    have picked `WinMainCRTStartup` and failed looking
    for a `WinMain` that does not exist. The viewer
    target now defines both.
  Harness on Linux: 9483 checks, 0 failures with the
  mock path (count unchanged — the guards remove no
  checks); the no-argument run passes at 9291 checks,
  0 failures, with all seven mock-backed blocks
  reporting their skips instead of crashing.

The first CI run (Dec 20, 2026) proved the point:
ubuntu-latest green, windows-latest failed compiling
`src/mirror_window.cpp` — the Win32 half had never
compiled anywhere. Three errors, all in the WM_CREATE
control layout, fixed in the follow-up commit:
`ES_AUTOHIDESEL` is not a real edit-control style
(the username field now uses `ES_AUTOHSCROLL`), and
the Password and Grid labels were each missing their
x coordinate, so `add_control` got 8 arguments
instead of 9. Everything else — the whole core
library, `main.cpp`, `http_winhttp.cpp`, the harness
executable — compiled under MSVC on that first run.

## What CI does not prove

- No OpenXR SDK on the runner: the probe builds its
  honest no-runtime stub. The uploaded executable
  opens the mirror window and says no runtime / not
  linked; it does not fake either.
- No Rift, no Touch controllers, no real
  `linkpoint_base.dll`: UNVERIFIED-ON-HEADSET and
  UNVERIFIED-AGAINST-REAL-DLL stand until a hardware
  run, and the Filament seam (M2) stays Windows-gated
  on the 1.81 headers.
- A green Windows job retires UNVERIFIED-ON-WINDOWS
  for compilation and the harness only — not for the
  mirror window's behaviour on a real desktop, which
  still wants eyes on it.

## Labels

Everything in this queue is UNVERIFIED-ON-HEADSET
until a Rift run proves it, and
UNVERIFIED-AGAINST-REAL-DLL until proven against live
grid data. The Windows compile/harness label is
retired by the first green CI run, recorded in the
session note, not assumed here.
