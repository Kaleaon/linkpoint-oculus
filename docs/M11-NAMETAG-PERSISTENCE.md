# M11.2 name-tag options persistence (Dec 4, 2026)

`NameTagOptionsStore` — the M10.7 follow-up: the name-tag
display options saved across runs, on the M6.2
ComfortSettingsStore pattern. See
`include/linkpoint_oculus/xr_nametag_store.h` /
`src/xr_nametag_store.cpp`.

- **Store** (`NameTagOptionsStore`): owns a `NameTagOptions`
  and persists it to `nametag_options.txt` — three
  `key=value` lines in a fixed order:
  `show_tags=1|0`, `max_distance_m=32`,
  `speaking_highlight=1|0`. The distance is written with
  17 significant digits, so a save / load round-trip is
  exact (16.5 comes back as 16.5, bit for bit). Default
  path is `%LOCALAPPDATA%\Linkpoint\nametag_options.txt`
  on Windows, `~/.local/share/linkpoint/nametag_options.txt`
  on the Linux console build — the same parent as the
  comfort settings file. No secrets ever live in it.
- **Load rules**: a missing file starts on the M10.7
  defaults (not an error). Malformed lines (no `=`,
  empty key) and unknown keys are ignored. Every value
  goes through the `NameTagOptions` setters, so the file
  can never smuggle in a value the setters would refuse —
  an out-of-range distance, a NaN, a "yes" bool. A later
  valid line for the same key wins over an earlier one; a
  later invalid line does not clobber the earlier valid
  one.
- **Write-through**: every successful setter saves
  immediately, so a crash right after hiding the tags
  still leaves the choice on disk. A refused setter
  returns false, leaves the options untouched, and does
  not rewrite the file. `reset()` restores the defaults
  and persists them. An empty path means in-memory only:
  setters still work, `save()` reports nothing written.
- **Wiring**: the name-tag panel (M10.7, bound to the
  store since M16.2) and the mirror window edit through
  the store; that leg is Windows-gated. The store itself
  changes nothing about what the roster reports — it
  only remembers what the wearer chose.

Verified on Linux: probe_harness 5723 checks / 0 failures
(33 new); direct g++ -Wall -Wextra clean; CMake + ctest
clean (100% tests passed); console entry prints the honest
no-runtime / not-linked lines. The harness caught nothing
this run — all 33 new checks passed on the first run.

Pure shell preferences — no `lp_*` surface involved. The
Win32 / Filament leg binding the panel to the store is
Windows-gated — the binding itself landed in M16.2
(the panel takes the store); the leg constructing the
store at startup and painting the rows is still
Windows-gated. Everything here is UNVERIFIED-ON-WINDOWS /
UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
against a real user.
