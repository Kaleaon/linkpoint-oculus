# M1 shell skeleton — what landed (Dec 3, 2026)

The first code in this repo. A working skeleton, not a viewer yet.

## Layout

```
CMakeLists.txt                  project, OpenXR-optional, harness target
include/linkpoint_oculus/
  xr_math.h                     per-eye view / projection math (seam-pinned)
  xr_probe.h                    OpenXR runtime probe contract
  xr_session.h                  session state machine (seam graph)
  base_bridge.h                 dynamic linkpoint-base bridge + ABI structs
  mirror_window.h               Win32 mirror window (Windows only)
src/
  xr_probe.cpp                  real OpenXR probe (SDK builds) / honest stub
  xr_session.cpp                IDLE->PROBING->READY|NO_RUNTIME|ERROR, ...
  base_bridge.cpp               LoadLibrary / dlopen bridge to lp_login etc.
  mirror_window.cpp             plain Win32 login window (desktop mirror)
  main.cpp                      probe -> base load -> mirror (Win32) / console
tools/
  probe_harness.cpp             46-check verification harness
```

## Design decisions baked in

- **The XR math and session graph are not new inventions.** They mirror
  the linkpoint-base XR seam (design section 9, `lp_xr_*` in
  `linkpoint_base.h`): z-up SL world, identity looks +X, eye split on
  `right`, IPD 0.064 m as fallback only, asymmetric projection from the
  runtime FOV, and the controller graph
  `IDLE -> PROBING -> READY | NO_RUNTIME | ERROR`. When the base DLL is
  present the shell will drive `lp_xr_controller_*` with
  `probe_openxr_runtime` as its probe function; `XrSession` is the same
  graph for builds without the DLL.
- **Login is a base call.** `BaseBridge` loads `linkpoint_base.dll` at
  runtime and resolves `lp_login` / `lp_logout` / `lp_base_version`.
  The ABI structs are copied verbatim from `linkpoint_base.h`.
  `tos_accepted` / `critical_read` default to 0 — they are only ever
  set from real in-app user action, never hardcoded (TPV rule).
- **Absence is reported, never papered over.** No OpenXR SDK at build
  time -> the probe is the shipped stub (Absent, "No XR runtime found
  on this device", no invented XrResult). No base DLL -> login returns
  `kNotLinked`. No headset -> the mirror window still opens in flat
  mode and says so.

## Verification (Dec 3, 2026, Linux development VM)

- `probe_harness`: **46 checks, 0 failures** — seam test vectors
  T1 (identity eye split), T2 (90° yaw), T3 (IPD 0), bad-input refusal,
  projection centre, the full session graph including illegal calls,
  probe honesty, and bridge `kNotLinked` honesty. Built and run both
  directly (`g++ -std=c++17 -Wall -Wextra`, no warnings) and through
  CMake; the console entry prints the honest no-runtime / not-linked
  status lines.
- A real bug was caught by the harness during this landing: the
  dlopen error path called `dlerror()` twice (the second call returns
  NULL and crashed). Fixed before push; that is what the harness is
  for.
- **UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET:** the Win32 mirror
  window and the OpenXR-SDK probe path have never been compiled with
  MSVC or run against a runtime — this VM has no MSVC, no Windows
  SDK, no OpenXR SDK and no headset, and the disk floor forbids
  downloading them here. First Windows build is the next hardware step.

## Still M1, not yet done

- Worker-thread login wiring LANDED Dec 3, 2026 — see
  docs/M1-LOGIN-WIRING.md (controller + mirror button + `WM_APP+1`
  hop, harness 74 checks / 0 failures against a mock base). The
  Win32 message-pump half and the first run against a real DLL
  remain UNVERIFIED-ON-WINDOWS.
- Copying `linkpoint_base.dll` beside the exe is wired in CMake when
  `LINKPOINT_BASE_DIR` is set; the DLL itself comes from the base
  mingwX64 build.
- Diagnostics wiring per the family spec (log buffer + redacted
  queued reports).
- Filament stereo rendering is M2.
