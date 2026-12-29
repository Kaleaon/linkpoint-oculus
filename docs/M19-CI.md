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

- [x] **M19.2 OpenXR SDK in CI: the real probe path
  compiles** (Dec 20, 2026): the workflow fetches the
  Khronos OpenXR SDK source pinned at 1.1.65
  (sha256-verified against the release digest), builds
  and installs just the loader (no API layers, tests,
  conformance or samples), and configures this shell
  with `CMAKE_PREFIX_PATH` at that install plus the new
  `LINKPOINT_OCULUS_REQUIRE_OPENXR=ON` — configure now
  fails instead of silently falling back to the
  no-runtime stub, so the real `xr_probe.cpp` path
  cannot stop compiling unnoticed. CMake copies runtime
  DLL beside the Windows viewer and harness (named
  directly — `TARGET_RUNTIME_DLLS` came up empty
  through the static core on the first CI run, and the
  Linux loader build needs `libx11-dev` installed
  first): the loader is a DLL, and
  without `openxr_loader.dll` next to it the uploaded
  executable would not even start on a machine with no
  SDK; the artifact now ships both files. Verified
  locally first on Linux against the same pinned SDK:
  loader built and installed, shell configured with
  the require flag, harness 9481 checks / 0 failures
  (two fewer than the stub build — the SDK probe check
  replaces the three stub-honesty checks), console
  entry reports `xrCreateInstance failed` honestly
  with no runtime present. The stub build still
  configures and passes unchanged when no SDK is
  given and the require flag is off.

- [x] **M19.3 stereo capability probe** (Dec 20,
  2026): with the real probe path compiling, the next
  thing a first Rift run should answer is whether the
  runtime can host the M2 stereo session at all. A
  present probe now enumerates the view configurations
  (`xrEnumerateViewConfigurations`; primary-stereo is
  selected, a mono-only runtime is reported as such),
  that configuration's views
  (`xrEnumerateViewConfigurationViews`: per-eye
  recommended/max image rect and swapchain sample
  counts), its environment blend modes
  (`xrEnumerateEnvironmentBlendModes`; opaque
  selected), and whether `XR_KHR_vulkan_enable` is
  offered (`xrEnumerateInstanceExtensionProperties`).
  The mirror status line appends the one-line summary
  (`probe_capability_summary`). Best-effort by design:
  a failed enumeration leaves that field empty and
  names the failed call; the probe stays present
  because the headset was found. Reporting only — the
  probe enables no extension and creates no session,
  so this does not prove a session can start; that
  still needs the Vulkan graphics-requirements call
  and a real runtime. The selection helpers and
  summary are pure and harness-pinned (16 new checks)
  in both the stub and SDK builds; locally the SDK
  build answers honestly absent with no runtime, and
  CI compiles the enumerations under MSVC.
- [x] **M19.4 Vulkan graphics requirements** (Dec 20,
  2026): the call the spec requires before a Vulkan
  session. When `XR_KHR_vulkan_enable` is offered, the
  probe instance now enables it (enabling failure
  retries without it and names itself — the probe still
  answers present/absent honestly) and
  `xrGetVulkanGraphicsRequirementsKHR`, resolved via
  `xrGetInstanceProcAddr`, reports the runtime's
  Vulkan API version range. The requirements struct is
  spelled locally (type/next + two `XrVersion`s,
  verified against the pinned 1.1.65 headers) because
  `openxr_platform.h` gates it behind the Vulkan
  headers this shell does not carry until the Filament
  seam. Pure helpers pin the session gate
  (`probe_ready_for_vulkan_session`: stereo + two
  views + opaque + extension + reported requirements,
  every leg runtime-answered) and version-range checks
  (14 new harness checks; stub 9513/0). Still no
  session and no Vulkan instance — the first Rift run
  now also prints the accepted Vulkan API range.
- [x] **M19.5 Vulkan required-extension lists** (Dec 20,
  2026): with `XR_KHR_vulkan_enable` enabled on the probe
  instance, the probe now also resolves
  `xrGetVulkanInstanceExtensionsKHR` and
  `xrGetVulkanDeviceExtensionsKHR` via
  `xrGetInstanceProcAddr` (signatures verified against the
  pinned 1.1.65 `openxr_platform.h` and registry; the PFN
  typedefs are gated behind `XR_USE_GRAPHICS_API_VULKAN`, so
  the function-pointer type is spelled locally like M19.4's
  requirements struct) and fetches each space-separated list
  with the two-call pattern into a bounded (64 KiB) buffer,
  retrying on `XR_ERROR_SIZE_INSUFFICIENT` growth. Each list
  is independent: a failed call names itself and leaves that
  list *unreported*, never faked as "none required" — the
  reported flags distinguish the two. Pure helpers parse the
  lists (whitespace-tolerant, duplicates collapse), answer
  exact-name membership, and say which extensions M2 must
  enable on its `VkInstance`/`VkDevice`. The session gate
  now also requires both lists reported: creating Vulkan
  objects without the extensions the runtime names is the
  failure the lists exist to prevent, so "not asked" blocks
  while "answered: none" passes. The mirror summary appends
  the counts (names too when short). Still no Vulkan
  instance and no session — the first Rift run now prints
  the full set of facts M2 session creation will consume.
- [x] **M19.6 Vulkan session plan** (Dec 20, 2026): the
  pure module (`vulkan_session_plan.h/.cpp`) that turns a
  gate-passing probe into the exact inputs M2's
  VkInstance/VkDevice/`xrCreateSession` leg will consume,
  or names every blocker. It chooses the requested Vulkan
  API version (shell-preferred 1.3 clamped down to the
  runtime maximum; a range ending below the shell's 1.0
  floor or starting above its 1.3 ceiling blocks by name —
  the shell never requests a version it has not targeted),
  merges the runtime-required instance/device extension
  lists with the shell's additions (required first,
  duplicates collapsed, empty/whitespace names excluded and
  named), picks the graphics queue family from plain
  `VkQueueFamilyProperties`-shaped structs (graphics bit +
  a queue required; a dedicated graphics family without
  compute beats an earlier universal family), and plans
  each eye's swapchain extent (recommended size clamped
  per-dimension to a reported maximum; zero recommended
  blocks). Gate failures name each missing leg individually
  instead of a bare "gate closed", and past the gate all
  input blockers surface in one pass. No Vulkan/OpenXR
  headers, no instance, no device, no session — the plan is
  harness-pinned (35 new checks) so the Windows/headset leg
  only feeds real values in. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand.

- [x] **M19.7 Vulkan loader probe** (Dec 20, 2026): the
  plan's instance-extension list is now checked against the
  machine's real Vulkan loader before M2 ever calls
  `vkCreateInstance`. `vulkan_loader_probe.h/.cpp`
  dynamically loads `vulkan-1.dll` / `libvulkan.so.1` (no
  Vulkan headers, no link-time dependency, the base_bridge
  pattern; `VkExtensionProperties` spelled locally with a
  size assert), enumerates the loader's instance API
  version (a pre-1.1 loader without
  `vkEnumerateInstanceVersion` reads 1.0.0 labelled
  assumed, never as reported) and its instance extensions
  (bounded two-call), and `evaluate_plan_against_loader`
  names every gap: absent loader alone, loader API below
  the plan's requested version by both numbers, each
  missing instance extension by name, unreported list as
  unreported rather than per-extension guesses. Startup
  logs/prints the one-line summary beside the XR and base
  lines. Reporting only — no `VkInstance` created; device
  extensions wait for a physical device. 13 new harness
  checks; the live probe on the dev VM answers loader
  1.3.275 with 4 instance extensions. UNVERIFIED-ON-HEADSET
  / UNVERIFIED-AGAINST-REAL-DLL stand.

- [x] **M19.8 Vulkan instance probe** (Dec 20, 2026):
  the first `VkInstance` this shell creates — and destroys.
  `vulkan_instance.h/.cpp` consumes the M19.6 plan and the
  M19.7 loader evaluation: a ready plan plus a clear loader
  build the exact `VkApplicationInfo` / `VkInstanceCreateInfo`
  inputs (both structs spelled locally, 48/64-byte size
  asserts on 64-bit, no Vulkan headers, no link-time
  dependency; application/engine "Linkpoint", `apiVersion`
  packed from the plan, enabled extensions exactly the
  plan's merged list, no layers). A blocked plan or any
  loader gap blocks by name and creation is not attempted —
  never handed to `vkCreateInstance` to fail opaquely. When
  clear, the loader is dynamically loaded
  (`vulkan-1.dll` / `libvulkan.so.1`), `vkCreateInstance` +
  `vkDestroyInstance` resolved (never create what cannot be
  destroyed), the instance created and destroyed
  immediately under RAII, and any `VkResult` failure reported
  by name and number. Startup builds the plan from the probe
  and logs/prints the outcome beside the XR/base/loader
  lines; with no runtime and no enumerated device the plan
  blocks, so startup honestly reports "not attempted" until
  the device leg makes a plan ready — sequencing note: a
  fully ready plan needs queue families, which need a
  physical device, which needs an instance, so the device
  leg may split instance-readiness from full-plan readiness.
  Still no physical device, `VkDevice`, session, or
  swapchain. 17 new harness checks, including a live
  minimal-plan create/destroy against the machine's real
  loader that accepts an honest absent-loader/no-ICD outcome
  on CI runners. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand.

- [x] **M19.9 Vulkan physical-device selection probe**
  (Dec 21, 2026): the device leg the M19.8 sequencing note
  called for. A plan blocks on "queue families not reported
  (no physical device enumerated yet)" until a device is
  enumerated, but enumeration needs a `VkInstance` and M19.8
  refuses blocked plans — so `vulkan_device_probe.h/.cpp`
  builds its instance inputs tolerating ONLY that blocker
  (matched by prefix; every other plan blocker and every
  loader gap still blocks by name, and M19.8's builder is
  unchanged), dynamically loads the loader
  (`vulkan-1.dll` / `libvulkan.so.1`, no Vulkan headers, no
  link-time dependency), resolves
  `vkCreateInstance`/`vkDestroyInstance`/
  `vkEnumeratePhysicalDevices`/
  `vkGetPhysicalDeviceProperties`/
  `vkGetPhysicalDeviceQueueFamilyProperties`/
  `vkEnumerateDeviceExtensionProperties` before creating
  anything, creates the instance, enumerates physical
  devices (bounded two-call, cap 16, truncation named),
  reads each device's properties (head struct spelled with
  offset asserts, read out of an oversized 1024-byte buffer
  the ~824-byte `VkPhysicalDeviceProperties` is written
  into), queue families (`VkQueueFamilyProperties` spelled
  locally, 24-byte assert), and device extensions
  (reported-or-not kept distinct), selects the best device
  for the plan, and destroys the instance under RAII.
  Selection is pure and harness-pinned: a device needs a
  graphics queue family (`choose_graphics_queue_family`'s
  pick), an API version at least the plan's, and every
  required device extension present — unreported extensions
  reject by name when any are required, each missing
  extension is named, too-old API names both numbers — and
  among usable devices discrete GPU beats integrated beats
  virtual beats CPU beats other/unknown, ties earliest.
  Startup logs/prints the outcome beside the instance line;
  with no runtime the plan's gate blockers still block, so
  startup honestly reports "not attempted" until a headset
  PC's plan reaches the queue blocker alone. Still no
  `VkDevice`, session, or swapchain — the selected device +
  graphics queue family are what the next leg feeds back
  into the plan. 25 new harness checks (selection cases,
  queue-blocker tolerance with M19.8 regression, summary
  shapes, bogus-loader/blocked-plan honesty, a live minimal
  probe accepting an honest absent-loader/no-ICD outcome);
  stub 9624 checks / 0 failures, SDK 9622 / 0. The live
  minimal attempt on the dev VM reaches `vkCreateInstance`
  and honestly answers `VK_ERROR_INCOMPATIBLE_DRIVER` (-9,
  no ICD) — no device result is faked.
  UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand.


- [x] **M19.10 Vulkan logical-device creation probe**
  (Dec 21, 2026): the `VkDevice` leg M19.9's selection feeds.
  The same `vulkan_device_probe.h/.cpp` module gains the pure
  create-inputs builder and the live probe, sharing M19.9's
  enumeration path (extracted into one internal helper;
  M19.9 behaviour and summary strings unchanged and
  regression-pinned by its harness section). The builder
  turns plan + selected device + graphics queue family into
  the exact inputs — one queue, priority 1.0, device
  extensions exactly the plan's merged list, no layers, no
  enabled features (`VkDeviceQueueCreateInfo` /
  `VkDeviceCreateInfo` spelled locally, 40/72-byte asserts on
  64-bit, no Vulkan headers, no link-time dependency) — or
  names every blocker: no selected device, no/out-of-range
  queue family, a chosen family without the graphics bit or
  with zero queues, plan API 0.0, device API below the plan's,
  each missing device extension by name, unreported
  extensions while the plan requires some (the API/extension
  reasons are the same strings selection rejects with, shared
  in code). The live leg tolerates only the queue-families
  blocker for its instance inputs, resolves all nine entry
  points (the M19.9 six plus `vkCreateDevice` /
  `vkDestroyDevice` / `vkGetDeviceQueue`) before creating
  anything, enumerates and selects as M19.9 does, and only
  then calls `vkCreateDevice` on the selected physical
  device, obtains queue 0 of the graphics family
  (`vkGetDeviceQueue`, non-null recorded, null named), and
  destroys device then instance under RAII. Blocked inputs,
  no usable device, a bogus loader, and a failed instance
  creation are named and never attempted; a `VK_SUCCESS`
  with a null device handle is malformed, not success.
  Startup logs/prints the outcome beside the physical-device
  line; with no runtime the plan's gate blockers still block,
  so startup honestly reports "not attempted". Still no
  session or swapchain — next is the `xrCreateSession` leg
  consuming instance + device + queue (with the
  `xrGetVulkanGraphicsDeviceKHR` cross-check), the Filament
  seam, and the `lp_*` surfaces. 23 new harness checks
  (mirror sizes/sTypes, builder happy path, each blocker
  named, summary shapes, blocked-plan/bogus-loader honesty, a
  live minimal probe accepting an honest absent-loader/no-ICD
  outcome); stub 9647 checks / 0 failures, SDK 9645 / 0. The
  live minimal attempt on the dev VM honestly answers
  `vkCreateInstance` `VK_ERROR_INCOMPATIBLE_DRIVER` (-9, no
  ICD), so device creation is not attempted — no device
  result is faked. UNVERIFIED-ON-HEADSET /
  UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.11 — OpenXR Vulkan session probe (Dec 21, 2026)

New `xr_vulkan_session_probe` module plus an observer hook
into the M19.10 device probe (`VulkanDeviceObserver`:
before-create may abort by name, after-create runs with the
VkDevice alive; empty observer = M19.10 behaviour unchanged).
Pure half: `XrGraphicsBindingVulkanKHR` mirror (48 B, type
1000025000) and `XrSessionCreateInfo` mirror (32 B, type 8),
both verified against the pinned 1.1.65 headers; the
graphics-device cross-check (match clears; mismatch names
both devices; unreported and not-among-enumerated block); the
session inputs builder (plan blockers carry over except the
queue-families one enumeration answers, queue index past the
family count blocks, missing handles/unobtained queue named).
Live half (SDK builds only; stub returns named
not-attempted): gate-check first so no XrInstance is created
for a probe that cannot host a session, then XrInstance with
`XR_KHR_vulkan_enable`, HMD system,
`xrGetVulkanGraphicsRequirementsKHR` on that instance, the
device probe with the cross-check
(`xrGetVulkanGraphicsDeviceKHR`) before `vkCreateDevice` and
`xrCreateSession` + `xrDestroySession` while the VkDevice is
alive; teardown session, device, VkInstance, XrInstance.
Startup reports the outcome beside the logical-device line;
with no runtime it honestly reports not attempted. Still no
swapchain or frame loop — next is swapchain
enumeration/creation, the Filament seam, and the `lp_*`
surfaces. 19 new harness checks; stub 9666 checks / 0
failures, SDK 9664 / 0. On the dev VM the SDK build's
fabricated-ready-probe attempt honestly answers
`xrCreateInstance` failed (no runtime) — no session is faked.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.12 — swapchain enumeration/creation probe (Dec 21, 2026)

New `xr_swapchain_probe` module plus a session-observer hook
into the M19.11 session probe (runs with the session alive;
empty observer = M19.11 behaviour unchanged). Pure half:
`XrSwapchainCreateInfo` mirror (64 B, type 9) and
`XrSwapchainImageVulkanKHR` mirror (24 B, type 1000025001),
both verified against the pinned 1.1.65 headers; the inputs
builder (format chosen only via `choose_swapchain_format` over
`kPreferredFormats` — no preferred format enumerated blocks by
name and creation is not attempted; per-eye plan extents via
`valid_extent`, recommended sample counts clamped to the
reported maximum, zero sample count blocks). Live half (SDK
builds only; stub returns named not-attempted): inside the
M19.11 session, bounded two-call
`xrEnumerateSwapchainFormats` (cap 256, truncation named),
`xrCreateSwapchain` once per eye (colour-attachment usage),
image counts via bounded `xrEnumerateSwapchainImages`
(cap 64), swapchains destroyed in reverse order before
session teardown. Startup reports the outcome beside the
session line; with no runtime it honestly reports not
attempted. Still no frame loop or acquire/wait/release —
next is the frame loop / Filament seam and the `lp_*`
surfaces. 17 new harness checks; stub 9683 checks / 0
failures, SDK 9681 / 0. On the dev VM the SDK build's
fabricated-ready-probe attempt honestly answers
`xrCreateInstance` failed (no runtime) — no swapchain is
faked. UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

## M19.13 — bounded frame cycle probe (Dec 21, 2026)

New `xr_frame_probe` module plus a swapchain-observer hook
into the M19.12 swapchain probe (runs with both swapchains
alive; empty observer = M19.12 behaviour unchanged) and the
XrInstance added to the session live handles for
`xrPollEvent`. Pure half: frame-cycle mirrors verified
against the pinned 1.1.65 headers (session-begin 24 B / type
10, frame-wait 16 B / 33, frame-state 40 B / 44, frame-begin
16 B / 46, frame-end 40 B / 12 with zero layers, swapchain
image acquire/wait/release 16/24/16 B / 55/56/57,
session-state-changed event 40 B / 18), the inputs builder
(primary-stereo + opaque selected, live session, exactly two
swapchains, images per eye — anything less blocks by name),
and the state-action decision pinning every transition
(IDLE waits, READY begins, begun runs the cycle, STOPPING
ends, LOSS_PENDING/EXITING/unknown give up). Live half (SDK
builds only; stub returns named not-attempted): bounded
event poll (50 x 10 ms per phase), `xrBeginSession` on READY,
one `xrWaitFrame`/`xrBeginFrame`, per-eye
acquire/wait (finite 1 s timeout)/release only when
`shouldRender`, `xrEndFrame` with zero layers on every path
after begin, then `xrRequestExitSession` and `xrEndSession`
when STOPPING arrives within the bound — otherwise named,
never waited on forever. Startup reports the outcome beside
the swapchain line; with no runtime it honestly reports not
attempted. Still nothing rendered — next is the Filament
seam / projection layer and the `lp_*` surfaces. 14 new
harness checks; stub 9697 checks / 0 failures, SDK 9695 / 0.
On the dev VM the SDK build's fabricated-ready-probe attempt
honestly answers `xrCreateInstance` failed (no runtime) — no
frame is faked. UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.14 — reference space + xrLocateViews probe (Dec 21, 2026)

New `xr_locate_views_probe` module plus a frame-observer hook
into the M19.13 frame probe (runs inside the begun frame after
`xrBeginFrame`, before acquire/`xrEndFrame`; empty observer =
M19.13 behaviour unchanged). Pure half: mirrors verified
against the pinned 1.1.65 headers (reference-space-create-info
48 B / type 37 with identity pose, view-locate-info 40 B / 6,
view-state 24 B / 11, view 64 B / 7, pose 28 B, quaternion
16 B, vector 12 B, FOV 16 B), the inputs builder (LOCAL
preferred, VIEW named fallback, neither blocks with the
offered set listed; no session / non-stereo / zero display
time / unenumerated each block by name), and view validation
(exactly two, orientation-valid flag, finite position, finite
normalized orientation, finite ordered FOV). Live half (SDK
builds only; stub returns named not-attempted): bounded
two-call `xrEnumerateReferenceSpaces` (cap 16),
`xrCreateReferenceSpace`, `xrLocateViews` at the predicted
display time with capacity 4 so a wrong count is detected,
`xrDestroySpace` before returning on every path. Startup
reports the outcome beside the frame line; with no runtime it
honestly reports not attempted. Still zero layers submitted,
nothing rendered — next is the projection layer / Filament
seam and the `lp_*` surfaces. 18 new harness checks; stub
9715 checks / 0 failures, SDK 9713 / 0. On the dev VM the SDK
build's fabricated-ready-probe attempt honestly answers no
runtime — no views are faked. UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.15 — projection layer construction probe (Dec 21, 2026)

New `xr_projection_layer_probe` module plus a located-views
observer hook into the M19.14 probe (runs with the validated
views and the still-live reference space inside the begun
frame, before `xrDestroySpace`; empty observer = M19.14
behaviour unchanged; frame live handles now carry the per-eye
swapchains, extents, and image counts from M19.12). Pure
half: mirrors verified against the pinned 1.1.65 headers
(`XrRect2Di` 16 B, `XrSwapchainSubImage` 32 B,
`XrCompositionLayerProjectionView` 96 B / type 48,
`XrCompositionLayerProjection` 48 B / type 35, layer flags 0
for the opaque blend mode), and the builder (exactly two
validated views — M19.14 validation re-run — non-null space,
non-null distinct per-eye swapchains, positive extents
fitting `XrRect2Di`; each sub-image is the full extent at
offset 0,0, array index 0; the layer mirror is materialised
only at the views array's final address). Live half builds
and validates the layer inside the frame and deliberately
does not submit it: the swapchain images are unwritten, so
the frame still ends with zero layers — the Vulkan clear leg
(image handles + device/queue plumbing) comes before any
submission. Startup reports the outcome beside the locate
line; with no runtime it honestly reports not attempted. 18
new harness checks; stub 9733 checks / 0 failures, SDK 9731 /
0. UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.16 — swapchain clear plumbing probe (Dec 21, 2026)

New `xr_swapchain_clear_probe` module plus plumbing through
every live-handle struct: `VkQueue` joins the device live
handles (M19.10 obtained it but never handed it over),
`VkDevice`/`VkQueue`/graphics queue family thread
session -> swapchain -> frame, and swapchain enumeration
keeps the per-eye `VkImage` handle lists instead of only
their counts. Swapchain creation now requests
colour-attachment + transfer-dst usage
(`XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT` 0x10 against the
pinned 1.1.65 headers) because `vkCmdClearColorImage` is a
transfer write. Inside the M19.14 begun frame the clear
inputs are built and validated from the live handles
(every missing/repeated/null handle, missing usage bit,
unnamed family, unchosen format, zero extent, and
out-of-range clear colour blocks by name) — and nothing is
cleared: the observer runs before
`xrAcquireSwapchainImage`, so the write itself is the next
leg (between acquire/wait and release), after which
`xrEndFrame` carries the M19.15 projection layer. Startup
reports the outcome beside the projection line; with no
runtime it honestly reports not attempted. 19 new harness
checks; stub 9752 checks / 0 failures, SDK 9750 / 0.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.17 — swapchain clear write probe (Dec 21, 2026)

The write M19.16 plumbed for. A new acquired-images observer
hook in the frame leg (forwarded through locate-views;
empty = earlier behaviour unchanged) runs only after both
eyes are acquired and waited and before either is released;
a partial acquire/wait never reaches it. In that window the
clear probe records one command buffer — barrier UNDEFINED
-> TRANSFER_DST_OPTIMAL, `vkCmdClearColorImage` per eye,
barrier TRANSFER_DST_OPTIMAL -> COLOR_ATTACHMENT_OPTIMAL
(the layout the compositor expects at release) — submits it
on the graphics queue with a fence and waits the fence
(bounded 1 s) before returning, so release never races the
clear. `images_cleared` counts only after the fence
signals; a timeout names itself and deliberately leaks the
command pool/fence rather than destroying in-use objects.
The pure write-plan builder selects the acquired image per
eye and blocks by name on blocked inputs, non-two or
out-of-range indices, or both eyes selecting one image;
Vulkan mirrors are size-asserted (image barrier 72 B,
submit 72 B, pool/allocate/begin/fence 24/32/32/24 B) and
all twelve command entry points resolve from the
dynamically loaded loader before anything is created.
Still zero layers submitted: the next leg puts the M19.15
projection layer in `xrEndFrame` over the cleared images.
Startup reports the outcome beside the projection line;
with no runtime it honestly reports not attempted. 8 new
harness checks; stub 9760 checks / 0 failures, SDK 9758 / 0.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.18 — projection layer submission probe (Dec 21, 2026)

The joined leg: one frame builds the M19.15 layer from
located views, keeps the reference space alive past the
locate observer (deferred `xrDestroySpace`, validated path
only), clears both acquired images (M19.17) and waits the
fence, releases both, and the frame leg's new frame-end
layer provider hands the layer to `xrEndFrame`; cleanup
destroys the space after the `xrEndFrame` attempt on every
path. A pure decision builder gates submission (layer
built, space alive, shouldRender, both cleared + fence
signalled, both released) — anything less ends the frame
with zero layers, blockers named; null layer pointers
block likewise. `layers_submitted` counts only a
successful `xrEndFrame` carrying the layer. Startup
reports the outcome beside the clear line; with no runtime
it honestly reports not attempted. 12 new harness checks;
stub 9772 checks / 0 failures, SDK 9770 / 0.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.19 — bounded multi-frame submitted loop (Dec 21, 2026)

The M19.18 joined leg, sustained: the frame leg runs its
cycle up to a pure-validated bound (1..90 frames, default
1), draining session events between frames and stopping
early by name on a non-running state or any frame failure.
Aggregates count frames waited/begun/ended, shouldRender
frames, images acquired/waited/released, and layers
submitted across the loop; the frame-end provider receives
per-frame release counts. Locate, clear, and submit thread
the target through with per-frame resets (validated views,
clear fence/live state, built layer, kept-alive space), so
a later frame never submits on an earlier frame's truth.
Startup sustains the submitted clear for 30 frames. 7 new
harness checks; stub 9779 checks / 0 failures, SDK
9777 / 0. UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.20 — Filament seam plan (Dec 21, 2026)

The Filament seam route, settled by reading the pinned
Filament 1.81 headers: `Texture::Builder::import` takes
only OpenGL texture ids and Metal textures, so an OpenXR
VkImage cannot be imported as a Filament texture. The
supported route is a custom
`filament::backend::VulkanPlatform` subclass whose
`createSwapChain`/`getSwapChainBundle`/`acquire`/
`present` are virtual, with `VulkanSharedContext`
(VkInstance, VkPhysicalDevice, VkDevice, graphics queue
family + index) passed via `Engine::Builder::sharedContext`
— the header calls this specifically necessary for
overriding the swapchain API. One Filament swapchain per
eye over that eye's OpenXR images; acquire returns the
index the shell already acquired from OpenXR; present is
a no-op towards the runtime (`xrEndFrame` presents); the
bundle depth image is platform-owned (OpenXR is
colour-only); Filament gets queue index 1 when the family
has it, else shares queue 0 serialized.

`filament_seam_probe` builds and validates that plan from
the live handles inside the begun frame (VkInstance,
VkPhysicalDevice, and the graphics queue count now thread
through the session/swapchain/frame live handles), with
pure per-eye bundle and acquire-index builders. The
platform subclass shape is pinned in
`filament_platform.h`, compiled only under
`LINKPOINT_OCULUS_HAVE_FILAMENT`; it was syntax-checked
against the 1.81 headers locally. Verified finding: the
1.81 release tarballs do not ship `bluevk/BlueVK.h`, which
`VulkanPlatform.h` includes — subclassing needs a
Filament source build, not just release headers. No
Engine is created yet; Filament not linked is a named
blocker in the plan. Startup reports the seam line
(today not attempted: no runtime). 12 new harness
checks; stub 9791 checks / 0 failures, SDK 9789 / 0.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand. Next: Filament source build in CI + Engine
creation on the shared context.

## M19.21 — Filament swapchain registry (Dec 21, 2026)

The state machine behind the M19.20 platform subclass,
landed before the Engine leg so that leg starts from
proven behaviour instead of stubs:
`FilamentSwapchainRegistry` (always compiled) adopts a
ready seam plan's per-eye bundles — a blocked plan
configures nothing, reconfiguring with live swapchains
blocks — creates exactly one live swapchain per eye with
monotonic never-reused handles and an extent that must
match the OpenXR images, records the shell-acquired index
per eye, hands it to Filament's acquire exactly once,
requires present to name that same index before the next
shell acquire is legal, turns an OpenXR swapchain
recreation into hasResized/recreate (recreate blocked
while an image is pending or acquired; an identical
bundle is a no-op, not a resize), and keeps destroyed
handles stale forever. Every refusal names its blocker
and changes nothing; a mutex guards the shell-frame /
Filament-backend thread hand-off.

`XrFilamentPlatform` is now a thin translation layer
over the registry: the native-window pointer is an
`XrFilamentEyeToken` naming the eye, `getSwapChainBundle`
copies the registry bundle, acquire fills `ImageSyncData`
with the shell-acquired index and a null image-ready
semaphore (the shell already waited
`xrWaitSwapchainImage`) or answers
`VK_ERROR_OUT_OF_DATE_KHR` when resized, present records
the finished-drawing semaphore for the shell to wait
before releasing the image (handed over exactly once;
presentation itself is `xrEndFrame`), and
`getCustomization` disables the present-layout transition
because the runtime, not a window system, consumes the
image. Syntax-checked against the pinned Filament 1.81
headers with a local bluevk type stub (warnings only
inside Filament's own headers). No Engine is created yet
and Filament is still not linked — the source-build
finding stands. 18 new harness checks; stub 9809 checks
/ 0 failures, SDK 9807 / 0.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand. Next: Filament source build in CI + Engine
creation on the shared context.

## M19.22 — Filament Engine plan + lifecycle (Dec 21, 2026)

The Engine-creation leg's shell-owned half, landed
before linking Filament so that leg starts from proven
behaviour: `filament_engine_plan` (always compiled)
builds everything `filament::Engine::Builder` will take
from a seam plan plus the swapchain registry, with
signatures verified against the pinned Filament 1.81
headers — `Builder::backend(Backend::VULKAN)`,
`Builder::platform(Platform*)` with the header's
lifetime rule (the platform must outlive the Engine, so
the shell owns it and destroys it after), and
`Builder::sharedContext(void*)` taking a
`backend::VulkanPlatform::VulkanSharedContext` (instance, physicalDevice,
logicalDevice, graphicsQueueFamilyIndex,
graphicsQueueIndex, and the debug/multiview bools, which
stay false until a leg proves the shell enabled them on
the shared device). Creation order is pinned
(configure registry, create platform, build Engine,
left swapchain, right swapchain) and so is teardown
(swapchains, Engine, platform, shell VkDevice/session).
Every blocker is named: a blocked seam plan carries
through verbatim (Filament not linked first), null
shared-context handles, no queue family or a queue index
outside it, non-two eyes, a registry not configured from
a ready plan, live swapchains from a previous Engine,
and a pending acquired image; hand-built seam plans are
re-validated rather than trusted.
`FilamentEngineLifecycle` is the state machine around
the real calls — double-create, destroy-without-create,
partial (non-two) swapchain creation, and destroy with
live swapchains or a pending image all refuse by name
and change nothing, and a null `build()` rolls back to
idle so a retry is legal.

`XrFilamentEngine` is the Filament-facing wrapper,
compiled only under `LINKPOINT_OCULUS_HAVE_FILAMENT`: it
owns the `XrFilamentPlatform` and eye tokens, calls
`Engine::Builder().backend(VULKAN).platform(...)
.sharedContext(...).build()`, creates the per-eye
swapchains with the eye tokens as native-window
pointers, and destroys swapchains then the Engine
(`Engine::destroy(&engine)`) in teardown order,
rolling back partial state on any failure.
Syntax-checked against the pinned 1.81 headers with a
local bluevk stub. CMake gains
`LINKPOINT_OCULUS_FILAMENT_DIR`: empty (default) keeps
today's not-linked behaviour; set, it defines
`LINKPOINT_OCULUS_HAVE_FILAMENT`, adds the include path,
and links the install's Filament libraries — and fails
configure loudly if the headers or main library are
missing, mirroring `LINKPOINT_OCULUS_REQUIRE_OPENXR`.
Engine creation itself is not exercised: no
Filament-linked build with a runtime has run, and the
1.81 release tarballs still lack `bluevk/BlueVK.h`, so
linking needs the Filament source build in CI — that is
the next leg, then scene content. 17 new harness
checks; stub 9826 checks / 0 failures, SDK 9824 / 0.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

M19.23 closes the linking gap without building Filament
from source: the `filament-windows` job fetches the pinned
1.81.0 Windows release tarball (sha256-verified; only
`include/` and `lib/` extracted from the large archive) and
supplements the prefix with `libs/bluevk/include`
sparse-checked-out from the same `v1.81.0` source tag —
exactly the `bluevk/BlueVK.h` plus vendored `vulkan/`
headers the release tarball omits. Configuring with
`LINKPOINT_OCULUS_FILAMENT_DIR` (alongside the OpenXR SDK
and `LINKPOINT_OCULUS_REQUIRE_OPENXR=ON`) then compiles
`XrFilamentPlatform` and `XrFilamentEngine` against the
real headers and links the real static libraries; the
harness runs in that build and the Filament-linked viewer
is uploaded as its own artifact. CMake requires
`include/bluevk/BlueVK.h` in the prefix, so an
unsupplemented release prefix fails configure naming the
missing header instead of failing mid-compile, searches
release-nested library layouts, and links the Win32 system
libraries bluegl needs. This proves compile + link only:
the runner has no Vulkan device or OpenXR runtime, so
Engine creation itself remains unexercised until a
hardware run. The Linux release libraries are libc++ ABI,
so there is no ubuntu Filament job yet; the Windows job is
the target platform regardless. The harness references
`XrFilamentEngine` under `LINKPOINT_OCULUS_HAVE_FILAMENT`
(2 checks, that build only: starts empty, destroy without
an Engine refused by name) so the linker cannot discard
the wrapper object from the static core and skip resolving
Filament symbols — without that reference the first green
run's artifact was the same size as the unlinked build.
Stub 9826/0, SDK 9824/0 stand.

M19.24 adds the Filament scene skeleton on the M19.22
Engine: `filament_scene_plan` (pure, always compiled)
pins Renderer + shared Scene + constant-colour Skybox,
one View + Camera per eye at the swapchain extent,
post-processing off, opaque blend, spike left/right
clears in both Skybox colour and Renderer ClearOptions,
and the camera frustum from the located OpenXR FOV;
`FilamentSceneLifecycle` enforces left-then-right eye
sequencing, beginFrame-refusal skips, and destroy
refused mid-frame. `XrFilamentScene` (Filament-linked
builds only) creates/configures those objects, renders
an eye beginFrame -> render -> endFrame into its
Filament swapchain, and destroys in plan order; the
harness link check now references it too, so the
filament-windows job compiles and links the scene
wrapper against real Filament. Camera pose is identity
in this leg (head-pose wiring next, named in the plan)
and there is no cube/material yet. 16 new harness
checks; stub 9842/0, SDK 9840/0. Scene creation and
rendering remain unexercised without a runtime.

M19.25 wires the Engine + scene into the submitted
frame leg with head pose: session hooks create/destroy
the Engine around the frame loop, the pure
`filament_frame_plan` coordinator sequences hand-off,
per-eye render with the located pose, flush, semaphore
wait, and present verification, and the clear leg's new
external-write window lets a proven Filament write
suppress the clear while any shortfall falls back to it
in the same frame. The harness link check now also
references the per-frame forwarding (set/withdraw
shell-acquired, flush, abort) so the filament-windows
job links the frame leg's wrapper calls. 19 new harness
checks; stub 9861/0, SDK 9859/0. Creation/rendering
remain unexercised without a runtime.

M19.26 adds the platform-owned depth image leg: cube
content needs depth and the bundle depth was still
null. New `filament_depth_plan` (pure, always compiled)
pins format preference (D32_SFLOAT, then
D24_UNORM_S8_UINT, D32_SFLOAT_S8_UINT, D16_UNORM),
live-support format choice (optimal tiling must carry
depth-stencil attachment, queried via
vkGetPhysicalDeviceFormatProperties — none supported
blocks by name), device-local memory-type choice, the
per-eye plan at swapchain extent (single-sample,
depth-stencil-attachment usage), and the teardown
decision (destroy only after the Engine; pending or
unflushed leaks by name). The live owner
`FilamentDepthImages` resolves Vulkan entry points
from the dynamically loaded loader, creates/allocates/
binds one depth VkImage per eye, and rolls back
partial creation. Engine creation now sequences:
configure registry -> create + attach depth to the
registry bundles (new registry attach/detach, refused
under a live swapchain) -> build Engine -> eye
swapchains, so `getSwapChainBundle` hands Filament
depth + depthFormat, never null; teardown destroys
swapchains -> Engine -> depth -> platform. A depth
failure fails Engine creation by name and the frame
leg takes its existing named clear fallback. A
same-extent OpenXR bundle recreation carries attached
depth over; an extent change blocks until depth is
recreated. 18 new harness checks; stub 9879/0, SDK
9877/0. Depth creation/rendering remain unexercised
without a runtime.

M19.27 adds cube content: the M2 spike cube joins the
scene. New `filament_cube_plan` (pure, always compiled)
expands the cube mesh to 24 vertices with per-face
flat-shaded vertex colours (ambient + diffuse bake),
converts positions SL z-up -> OpenXR/Filament y-up
((x,y,z) -> (-y,z,-x), winding preserved), and builds
the column-major world matrix per frame (centre
(0, 1.7, -1.5), spin from completed-frame count).
`materials/cube.mat` is an unlit material (uColor times
vertex colour); CMake compiles it with the Filament
prefix's matc (desktop + Vulkan, missing matc fails
configure loudly) and embeds the package as a generated
header, so no loose .filamat ships. CI's
filament-windows job now also extracts bin/matc.exe
from the pinned tarball. Scene creation
creates material/instance/buffers/renderable and adds
it to the Scene; teardown removes it first. 10 new
harness checks. Cube creation/rendering remain
unexercised without a runtime.

## M19.28 — sustained VR run option (Dec 21, 2026)

First-hardware-test ergonomics. Plain startup runs ~14
probe legs, each creating/destroying its own OpenXR/Vulkan
session, and the final Filament leg sustains only 30
frames — about a third of a second at 90 Hz, no time to
don the headset and see the M19.27 spike cube. Now:

- `linkpoint-oculus.exe --vr` runs sustained: 5400 frames
  (about a minute at 90 Hz).
- `linkpoint-oculus.exe --vr-frames N` sustains N frames
  (1..54000, ten minutes at 90 Hz; explicit means
  sustained even below the 90-frame probe bound).
- A sustained run skips the intermediate probe legs
  (instance/device/session/swapchain/frame/locate/
  projection/clear/submit/seam, named in one skipped-legs
  line) and runs only probe + base + Vulkan loader + the
  Filament frame leg for the requested frames. Its READY
  wait is bounded at 3000 polls x 10 ms (30 s to don the
  headset) instead of the probe's 50 x 10 ms; the STOPPING
  wait is unchanged.
- No arguments is the probe run exactly as before. An
  unknown argument, a missing/non-numeric/zero/over-cap
  `--vr-frames` value, or a duplicate flag is a named
  argument error and falls back to the 30-frame probe run
  — a typo never silently long-runs. The chosen mode and
  frame count are logged at startup either way.
- `validate_frame_loop_target` now accepts 1..54000
  (still rejecting 0 and over-cap by name); 90 remains the
  probe bound that decides the READY-wait length.

Parser, cap boundaries, and poll bound are pure and
harness-pinned (13 new checks; stub 9902 checks / 0
failures, SDK 9900 / 0). UNVERIFIED-ON-HEADSET
stands: no sustained run has happened on a Rift yet —
that first `--vr` run is the point of the option.

## M19.29 — Touch controller action set (Dec 21, 2026)

The M3 pure input seam (`xr_input.h`) finally meets the
real OpenXR action APIs, in the established probe shape:

- Pure plan (`xr_touch_actions_probe`): one action set
  `linkpoint_touch`, nine actions covering
  `ControllerState` — aim pose, thumbstick vector2,
  trigger + squeeze floats, thumbstick click, A/B
  (right hand only), X/Y (left hand only) — with 14
  suggested bindings for
  `/interaction_profiles/oculus/touch_controller`.
  Binding paths were verified against the Oculus Touch
  profile table (Unity OpenXR plugin docs): `aim/pose`,
  `thumbstick`, `thumbstick/click`, `trigger/value`,
  `squeeze/value`, `a/click`, `b/click`, `x/click`,
  `y/click`. The profile has no `trigger/click`, so
  `kButtonTrigger` is derived in the pure conversion
  from the analog trigger at a named 0.75 threshold —
  not invented as a binding. Hand-built plans are
  re-validated before any xr* call: crossed A/B/X/Y
  hands, duplicate bindings, wrong component shapes
  (e.g. a float on a `/click`), and name-limit
  violations refuse by name. Enum values and mirror
  struct sizes verified against the pinned SDK 1.1.65
  headers (two size asserts initially wrong, caught by
  the local build and corrected against `sizeof` of the
  real structs).
- Live leg rides the M19.13 frame cycle for 30 frames:
  session hooks create the action set, actions, suggest
  bindings and `xrAttachSessionActionSets` before the
  READY wait (attach precedes `xrBeginSession`), create
  per-hand aim action spaces and a LOCAL/VIEW reference
  space (M19.14 policy); the frame observer
  `xrSyncActions` (XR_SESSION_NOT_FOCUSED counted, not
  an error), reads every action per hand, locates the
  aim space at the predicted display time, converts to
  SL z-up `ControllerState` (position (-z,-x,y),
  orientation basis-conjugated — identity and yaw-left
  pinned in the harness), and feeds an `InputSession`.
  Teardown destroys reference space, aim spaces,
  actions in reverse order, then the action set, on
  every path; partial setup failure rolls back by name
  and the frame leg continues empty. Zero layers
  submitted — this leg proves input, not rendering.
- Startup: probe runs print the Touch line after the
  Filament frame line. Sustained `--vr` runs keep
  skipping it (now named in the skipped-legs line):
  joining Touch sync/reads into the sustained Filament
  leg's own session is the next leg, not a second
  session's side effect. M19.28 behaviour otherwise
  unchanged.

18 new harness checks (stub 9920 / 0, SDK 9918 / 0).
No runtime on this VM or the CI runners, so action
creation, binding acceptance, sync and reads remain
unexercised. UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.30 — Touch joined into the Filament frame leg (Dec 21, 2026)

Sustained `--vr` syncs/reads Touch in the session the
wearer sees, instead of skipping input:

- The M19.29 live leg is refactored into a reusable
  `XrTouchSession` component declared in
  `xr_touch_actions_probe.h` (pimpl handles, so the
  header stays SDK-free): `setup(live)` creates/attaches
  pre-READY, `sync_frame(live)` syncs/reads/converts
  inside a begun frame and returns true only when that
  frame finished, `teardown()` destroys in reverse
  order and is idempotent. Stub-build methods are named
  no-ops / not-attempted. The standalone Touch probe leg
  wires the same component into its frame cycle and
  keeps identical behaviour and summary.
- `probe_filament_frame` owns an `XrTouchSession`: the
  session-setup hook attaches it first and
  unconditionally (Touch syncs even when the seam
  blocks or Filament is not linked and frames
  clear-fallback; a Touch setup failure rolls back by
  name and never blocks the Engine), the located-views
  observer syncs it inside each begun frame, and the
  teardown hook tears Touch down FIRST — its
  spaces/actions must die before the session ends, and
  running before the Filament leak-by-name early returns
  means no path skips it.
- `FilamentFrameProbe` carries the joined Touch state
  plus a locomotion-intent frame count (move, snap
  turn, or teleport fired; merely armed does not
  count). Every `filament_frame_summary` shape names
  the Touch outcome (synced/converted/locomotion
  counts, failure with result, or not-attempted with
  its blocker). Intent is recorded, not yet applied to
  camera or cube — that is the next leg.
- Startup: the sustained skipped-legs line no longer
  lists touch (it is joined, named in the Filament
  line); probe startup keeps the separate Touch leg.

8 new harness checks stub / 7 SDK (stub 9928 / 0, SDK
9925 / 0). No runtime on this VM or the CI runners, so
attach/sync/reads in the joined session remain
unexercised. UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.31 — Touch locomotion applied to the Filament camera (Dec 21, 2026)

Converted Touch intent moves the camera in the joined
leg, instead of only being counted:

- Pure `FilamentLocomotionState` in
  `filament_frame_plan`: an OpenXR-reference-space
  offset (ground-plane position, y = 0 — the located
  head pose carries eye height — plus snap-turn yaw
  about +y, positive = turned right, normalised to
  [0, 360)). The frame plan composes offset * located
  pose per eye, so both eyes keep their relative
  stereo offset and head tracking rides on top; zero
  intent / identity offset composes bit-for-bit.
- AvatarRig is deliberately not reused: its SL seam
  calls +y "right" (`xr_math.h` / `xr_rig.h`), but the
  cube leg's SL->XR conversion ((x,y,z) -> (-y,z,-x))
  and the Touch conversion both read SL +y as left,
  so rig + conversion would invert strafe and snap
  turn visually. The offset state is XR-space with
  harness-pinned signs (forward stick -z at identity
  yaw, strafe right +x, snap +45 turns the gaze
  right, move after snap follows the new yaw).
  Reconciling the seam handedness belongs to the
  core/agent-update leg; this moves the local view
  only, no grid traffic.
- Wiring: the located-views observer applies each
  converted frame's intent exactly once
  (`sync_frame` true only on conversion), timed by
  predicted display times between converted frames —
  first frame / non-advancing / backwards time
  defaults dt by name (1/90 s), absurd dt clamps to
  the 0.25 s max, non-finite intent / out-of-range
  axes / bad snap step refuse by name with the state
  untouched. The acquired observer passes the state
  into `build_filament_frame_plan`, whose eye cameras
  carry the offset that same frame.
- Teleport: no aim target is wired yet, so a fired
  teleport is stripped and counted by name
  (`teleport not yet applied N frame(s)` in the
  summary) and never refuses the whole intent — move
  and snap still apply. Every summary shape names
  applied frames / final offset + yaw / teleport
  count, or `locomotion not applied` when nothing
  ran. The spike cube stays at its placement; the
  camera moves around it.

14 new harness checks (stub 9942 / 0, SDK 9939 / 0).
No runtime on this VM or the CI runners, so
stick-to-camera motion remains unexercised.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

## M19.32 — Teleport aim target lands (Dec 21, 2026)

A fired teleport (squeeze armed + trigger press) now
moves the camera instead of being stripped:

- `LocomotionIntent.teleport_hand` names the firing
  hand (both firing resolves to the left, one teleport
  per frame); FrameInput's router-masked intent names
  its hand the same way.
- `filament_teleport_aim_from_input` builds the aim in
  the located observer: the firing hand's SL aim ray
  converted to XR space ((x,y,z) -> (-y,z,-x)), head
  ground projection from the located views' midpoint.
  A non-fired intent, unnamed hand, invalid controller
  pose, or non-two views refuse by name.
- `FilamentLocomotionState` resolves the ray against
  the pre-frame offset, intersects the ground plane
  y = 0, and sets the offset so the head's ground
  projection lands on the target under the post-snap
  yaw (move superseded that frame, snap kept — the
  rig's order). Targets past the configured max
  distance (10 m default, from the head's current
  ground projection), rays not pointing at the ground,
  ground met behind the controller, non-finite or
  non-unit aims, and absent aims strip and count by
  name; move and snap still apply, never a refusal of
  the whole intent.
- Summary names `teleport applied N frame(s), not
  applied M frame(s)` with the last strip's blocker.
  Local view only, no grid traffic.

13 new harness checks (stub 9955 / 0, SDK 9952 / 0).
No runtime on this VM or the CI runners, so the
squeeze-trigger-to-landing path remains unexercised.
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

## M19.33 — Optional lp_* pure surfaces (Dec 21, 2026)

BaseBridge resolves three optional pure surfaces when
the loaded library exports them:
`lp_login_describe_failure`, `lp_grid_terms_url`, and
`lp_login_effective_version`. None gates `load()` — an
older DLL still logs in; absent symbols report
`kNotLinked` per call, and `grid_terms_url` keeps
absent-symbol distinct from a grid with no terms URL
(kOk, empty). `optional_surfaces_summary()` names what
is present/absent. The mock base implements the three
per the `linkpoint_base.h` contract verbatim (known
failure table, critical-message label + grid text,
unknown reason = grid message verbatim, Agni/Aditi
terms URL, effective-version trim/truncate/fallback),
so CI exercises the bridge path on both runners; the
shell's local ToS table remains the fallback.

18 new harness checks (stub 9973 / 0, SDK 9970 / 0).
No real `linkpoint_base.dll` here or on CI, so the
surfaces remain UNVERIFIED-AGAINST-REAL-DLL;
UNVERIFIED-ON-HEADSET stands.

## M19.34 — Optional surfaces consumed (Dec 21, 2026)

The M19.33 surfaces now drive the real login path.
LoginController sends the base's effective viewer
version (lp_login_effective_version trim/truncate/
fallback) when exported, verbatim otherwise, and the
outcome names what was sent plus mfa_required derived
from lp_login's already-described error_code (never
re-described as a raw reason). terms_url_for is
bridge-first: lp_grid_terms_url's answer wins verbatim
including empty, the local ToS table only answers for
an older DLL; the mirror window uses it. Startup's
base line appends optional_surfaces_summary. The mock
login failure now matches the header contract
(bad_credentials + curated message, was "auth").

12 new harness checks (stub 9985 / 0, SDK 9982 / 0).
Proven against the mock only;
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

## M19.35 — Controller aim rays (Dec 21, 2026)

The Touch aim now renders in the Filament scene: a
stretched-box ray per hand (filament_ray_plan, pure
and harness-pinned — SL->XR conversion, locomotion-
offset carry shared with the camera/teleport, named
refusals), created out of scene sharing the cube
material with per-hand instance colours, fed per
converted frame before the eyes render, hidden on
absent aim or a non-converted frame. Shown/hidden
counts cover present-verified rendered frames only,
and every frame-summary shape names the ray outcome.
CI's filament-windows job is the compile/link proof
for the scene wiring; no runtime on the runner draws
a ray.

18 new harness checks (stub 10003 / 0, SDK 10000 / 0).
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

## M19.36 — Laser-pointer panel (Dec 21, 2026)

One world-fixed quad panel joins the Filament scene
(filament_panel_plan, pure and harness-pinned —
XR->SL conversion with known-ray u/v pins, the M3
UiPointer per hand fed post-offset rays + trigger
bits, hidden/non-converted frames through
update_no_ray), created in scene sharing the cube
material with its own instance; update_panel sets
the idle/hover/pressed uColor before the eyes
render. Hover/press/click counts cover
present-verified rendered frames only, and every
frame-summary shape names the panel outcome. CI's
filament-windows job is the compile/link proof for
the scene wiring (MaterialInstance::setParameter
uColor, same call the cube/rays already make); no
runtime on the runner draws or hovers the panel.

21 new harness checks (stub 10024 / 0, SDK 10021 / 0).
UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
stand.

## M19.37 panel buttons

Three toggle buttons on the panel front (spin /
rays / cube, all default on): shared quad buffers,
own instance/entity per button in the scene,
teardown before the panel and cube material. The
frame leg applies toggles per frame — spin frame
advances only while on, scene rays hide while off
(pointer unaffected), cube entity leaves/joins.
CI's filament-windows job is the compile/link
proof; no runtime draws or clicks them.

11 new harness checks (stub 10035 / 0, SDK
10032 / 0). UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.38 panel text labels

SPIN / RAYS / CUBE labels on the buttons plus a
LINKPOINT title above them, as glyph-quad geometry
from a built-in 5x7 bitmap font (no font asset or
download): one merged buffer/entity sharing the
cube material, dark labels on the bright hues,
white title, created last and torn down first.
CI's filament-windows job is the compile/link
proof; no runtime draws them, so legibility at
headset distance is unexercised.

6 new harness checks (stub 10041 / 0, SDK
10038 / 0). UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.39 teleport target marker

While squeeze-armed, a flat green ground ring marks
the teleport landing spot: the preview resolves
through the fired path's own shared target
computation (preview == fired landing, harness-
pinned exact, no state mutated), built against the
pre-frame offset snapshot and world-fixed (no second
carry). Invalid aim hides it under the fired path's
blocker names; not-armed/fired/non-converted frames
hide it too. Created last out of scene sharing the
cube material, torn down first; shown/hidden counted
only on present-verified rendered frames. CI's
filament-windows job is the compile/link proof; no
runtime draws the ring, so legibility at headset
distance is unexercised.

11 new harness checks (stub 10052 / 0, SDK
10049 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.40 ground grid

A world-fixed ground grid (1 m spacing over
+/-8 m, thin flat quads 5 mm over y = 0, below the
teleport marker ring, slate lines with red x /
blue z axes) joins the scene at creation, static,
so locomotion/teleport/snap turns have a floor
reference on the first hardware run. Created
before the marker (marker stays last-created /
first-torn-down), shared cube material, summary
names it in every shape. CI's filament-windows
job is the compile/link proof; no runtime draws
the grid, so legibility at headset distance is
unexercised.

6 new harness checks (stub 10058 / 0, SDK
10055 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.41 controller grip proxies

A visible grip box per hand (0.05 x 0.05 x 0.16 m,
darker shades of the ray colours, shared cube
material, own buffers/instance/entity, out of
scene until shown) joins the scene so the aim rays
do not emanate from nowhere on the first hardware
run. The frame plan builds from the finished ray
plan (post-offset origin/direction, ray basis
reused, centre 0.04 m behind the origin, tip
0.04 m ahead); a grip is visible exactly when its
ray is and hidden copies the ray blocker. Grips
build from the original ray plan, so the rays
toggle hides the lasers, not the hands. Created
after the ground grid, before the teleport marker
(marker stays last-created / first-torn-down),
torn down right after the marker, before the
grid. Shown/hidden counted only on
present-verified rendered frames; summary names
the grips in every shape. CI's filament-windows
job is the compile/link proof; no runtime draws
the grips, so legibility at headset distance is
unexercised.

11 new harness checks (stub 10069 / 0, SDK
10066 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.42 — thumbstick-click recenter

Either hand's thumbstick-click press edge sets
`recenter_requested` on the locomotion intent
(held click never re-fires). The frame leg resets
offset/yaw to identity before rays/panel/camera
compose, superseding that frame's move/snap/
teleport intent; the marker hides as "recentered
this frame" and the summary names recenter frames
in every shape. No runtime draws or reads it here,
so gesture feel is unexercised.

8 new harness checks (stub 10077 / 0, SDK
10074 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.43 origin / north marker

A flat ground arrow at the world origin pointing
north (-z; shaft z +0.5 to -0.7, head tip
(0, -1.2), 1 cm over y = 0 — above the grid,
below the teleport marker ring, yellow shaft /
orange head) joins the scene at creation, static,
so snap turns/teleports/recenter have a heading
reference on the first hardware run. Created
after the ground grid, before the controller
grips (teleport marker stays last-created /
first-torn-down), torn down after the grips,
before the grid; shared cube material, summary
names it in every shape. CI's filament-windows
job is the compile/link proof; no runtime draws
the arrow, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10085 / 0, SDK
10082 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.44 distance rings

Flat annulus rings on the ground centred at the
world origin (radii 2/4/6/8 m, 0.04 m strips,
96 segments each, 7 mm over y = 0 — above the
grid, below the origin marker, muted blue-grey
brightening outwards) join the scene at creation,
static, so teleport aim and locomotion have a
distance scale on the first hardware run. Created
after the origin marker, before the controller
grips (teleport marker stays last-created /
first-torn-down), torn down after the grips,
before the origin marker; shared cube material,
summary names them in every shape. CI's
filament-windows job is the compile/link proof;
no runtime draws the rings, so legibility at
headset distance is unexercised.

8 new harness checks (stub 10093 / 0, SDK
10090 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.45 cardinal pillars

Four vertical box pillars at the grid-edge
cardinal points (north (0, -8), east (8, 0),
south (0, 8), west (-8, 0); 0.18 x 0.18 m
footprint, 1.6 m tall from y = 0, north orange /
east teal / south muted purple / west amber)
join the scene at creation, static, so heading
stays readable above the ground plane after a
snap turn or teleport on the first hardware run.
Created after the distance rings, before the
controller grips (teleport marker stays
last-created / first-torn-down), torn down after
the grips, before the distance rings; shared
cube material, summary names them in every
shape. CI's filament-windows job is the
compile/link proof; no runtime draws the
pillars, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10101 / 0, SDK
10098 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.46 compass letters

One 5x7 bitmap letter (N / E / S / W) floats
above each cardinal pillar (centred over the
pillar, centre height 1.95 m, glyph pixels
0.06 m, letter 0.30 x 0.42 m; W added to the
panel glyph table), facing the world origin so
it reads unmirrored from inside the grid, in
its pillar's colour. They join the scene at
creation, static, so heading has a name as well
as a colour on the first hardware run. Created
after the cardinal pillars, before the
controller grips (teleport marker stays
last-created / first-torn-down), torn down after
the grips, before the cardinal pillars; shared
cube material, summary names them in every
shape. CI's filament-windows job is the
compile/link proof; no runtime draws the
letters, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10109 / 0, SDK
10106 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.47 boundary corner posts

Four short vertical box posts stand at the grid
corners (+/-8, +/-8) in XZ (NE / SE / SW / NW),
0.14 x 0.14 m footprint, 1.1 m tall from y = 0,
all faces outward-wound, one uniform pale slate
colour — shorter than the 1.6 m cardinal pillars
so the hierarchy reads, and not a heading colour,
because a corner is not a heading. They join the
scene at creation, static, so the boundary extent
and the teleport/locomotion limit read diagonally
on the first hardware run, not only at the
cardinal points. Created after the compass
letters, before the controller grips (teleport
marker stays last-created / first-torn-down),
torn down after the grips, before the compass
letters; shared cube material, summary names
them in every shape. CI's filament-windows job
is the compile/link proof; no runtime draws the
posts, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10117 / 0, SDK
10114 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.48 boundary edge rails

Four horizontal box rails connect the corner
posts along the grid perimeter edges (north
z = -8, east x = +8, south z = +8, west
x = -8), each spanning corner to corner
(16.14 m, ends meeting / overlapping the
posts), 0.10 x 0.10 m cross-section, top at
the corner-post top 1.1 m (y in [1.0, 1.1]),
all faces outward-wound, one uniform pale
slate colour matching the posts. They join the
scene at creation, static, so the boundary /
teleport limit reads as a continuous perimeter
on the first hardware run, not only at corner
and cardinal points. Created after the corner
posts, before the controller grips (teleport
marker stays last-created / first-torn-down),
torn down after the grips, before the corner
posts; shared cube material, summary names
them in every shape. CI's filament-windows job
is the compile/link proof; no runtime draws the
rails, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10125 / 0, SDK
10122 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.49 boundary floor strips

Four flat amber strips lie on the ground along
the grid perimeter edges (north z = -8, east
x = +8, south z = +8, west x = -8), under the
edge rails, each spanning corner to corner
(16.18 m, ends meeting / overlapping at the
corners and covering the corner-post footprint
area), 0.18 m wide, flat at y = 0.008 m (above
the grid's 0.005 and the distance rings'
0.007, below the origin marker's 0.01), CCW
wound seen from above, one uniform amber
warning colour. They join the scene at
creation, static, so the boundary / teleport
limit also reads looking down at your feet on
the first hardware run, not only at the top
rails. Created after the edge rails, before
the controller grips (teleport marker stays
last-created / first-torn-down), torn down
after the grips, before the edge rails; shared
cube material, summary names them in every
shape. CI's filament-windows job is the
compile/link proof; no runtime draws the
strips, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10133 / 0, SDK
10130 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.50 boundary corner caps

Four flat amber box caps sit centred atop the
corner posts at the grid corners (NE/SE/SW/NW,
matching the posts), each 0.22 x 0.22 m
(overhanging the 0.14 m post), 0.06 m tall on
the post top (y in [1.1, 1.16]), outward-wound,
one uniform amber warning colour matching the
floor strips. They join the scene at creation,
static, so each corner where the edge rails
and floor strips meet carries a visible cap at
post-top height on the first hardware run.
Created after the floor strips, before the
controller grips (teleport marker stays
last-created / first-torn-down), torn down
after the grips, before the floor strips;
shared cube material, summary names them in
every shape. CI's filament-windows job is the
compile/link proof; no runtime draws the caps,
so legibility at headset distance is
unexercised.

8 new harness checks (stub 10141 / 0, SDK
10138 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.51 teleport max-range ring

A flat dashed muted-red ring sits at radius
10 m centred at the origin — the teleport
maximum itself, past the outermost 8 m distance
ring, so the reach limit is drawn rather than
implied. The strip is 0.08 m wide centred on
the radius, dashed (128 segments, alternate
ones present, 64 dashes), at height 0.0085 m
(above the distance rings and floor strips,
below the origin marker). It joins the scene
at creation, static, so a max-range aim reads
against the limit on the first hardware run.
Created after the corner caps, before the
controller grips (teleport marker stays
last-created / first-torn-down), torn down
after the grips, before the corner caps;
shared cube material, summary names it in
every shape. CI's filament-windows job is the
compile/link proof; no runtime draws the ring,
so legibility at headset distance is
unexercised.

8 new harness checks (stub 10149 / 0, SDK
10146 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.52 distance numerals

Flat ground labels "2" / "4" / "6" / "8" sit
just inside the distance rings and "10" just
inside the teleport range ring, all on the
north side, so each ring's radius is named
rather than counted from spawn. Digits join
the built-in 5x7 glyph table (one quad per lit
pixel, 89 quads, pixel 0.05 m), readable from
the origin looking north (glyph top toward
-z, left-to-right toward +x), centres offset
east of the north axis, at height 0.009 m
(above the range ring, below the origin
marker). They join the scene at creation,
static. Created after the teleport range
ring, before the controller grips (teleport
marker stays last-created / first-torn-down),
torn down after the grips, before the range
ring; shared cube material, summary names
them in every shape. CI's filament-windows
job is the compile/link proof; no runtime
draws the labels, so legibility at headset
distance is unexercised.

8 new harness checks (stub 10157 / 0, SDK
10154 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.53 eye-height ruler pole

A vertical banded pole stands east of the cube
at x = +1.2, z = -2.0, mirroring the panel, so
eye height and world scale read at a glance on
the first hardware run: 0.08 x 0.08 m square
cross-section, 2.0 m total in stacked 0.25 m
box bands (8) alternating pale warm white and
muted slate-blue, the 1.5–1.75 m band in the
north pillar's orange. It joins the scene at
creation, static. Created after the distance
labels, before the controller grips (teleport
marker stays last-created / first-torn-down),
torn down after the grips, before the distance
labels; shared cube material, summary names it
in every shape. CI's filament-windows job is
the compile/link proof; no runtime draws the
pole, so rendering/legibility at headset
distance is unexercised.

8 new harness checks (stub 10165 / 0, SDK
10162 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.54 height numerals

Flat vertical numerals "1" / "2" stand just
east of the M19.53 ruler pole, facing the
origin, so the metre marks are named rather
than counted band by band: built-in 5x7
glyphs, one quad per lit pixel (24 quads),
pixel 0.03 m (digit 0.15 x 0.21 m), left edge
0.04 m east of the pole face on the plane of
its south face. "1" centres on the 1.0 m band
boundary; "2" top-aligns with the 2.0 m pole
top instead of centring on it, so it does not
overhang. They join the scene at creation,
static. Created after the height ruler, before
the controller grips (teleport marker stays
last-created / first-torn-down), torn down
after the grips, before the height ruler;
shared cube material, summary names them in
every shape. CI's filament-windows job is the
compile/link proof; no runtime draws the
labels, so legibility at headset distance is
unexercised.

8 new harness checks (stub 10173/0, SDK
10170/0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## M19.55 --help / -h usage

`--help` / `-h` now prints usage and exits
before diagnostics, OpenXR probing, or DLL
loading, so the first Windows run can check
invocation without starting a session. Help
wins over `--vr` / `--vr-frames`; duplicate
help or any other parse error clears help and
keeps the named probe fallback. The console
entry prints the pure `vr_run_usage_text()`
(every argument, 5400-frame default,
1..54000 bounds, error fallback); the Windows
GUI entry shows the same text in a message
box. CI's windows job is the compile/link
proof for the message-box path; no runtime
shows it here.

8 new harness checks (stub 10181 / 0, SDK
10178 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.56 `--version` / `-V`

The parser recognises `--version` / `-V`:
version wins over `--vr` / `--vr-frames`,
help wins over version, duplicate version or
any parse error clears version and keeps the
named probe fallback. `vr_run_version_text()`
is one line from the single
`kLinkpointOculusVersion` constant (matching
the CMake project VERSION), which diagnostics
reporting now also reads. Console prints it
and exits 0 before diagnostics/probe/DLL;
the Windows GUI entry shows the same text in
a message box via the shared text-box helper
with `--help`. CI's windows job is the
compile/link proof for the message-box path;
no runtime shows it here.

8 new harness checks (stub 10189 / 0, SDK
10186 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.57 `--vr-frames=N` equals form

The parser now accepts `--vr-frames=N` as the
same flag as `--vr-frames N`: sustained at N,
explicit count wins over `--vr`, help/version
win over it, and duplicates are counted across
both forms. Empty, zero, non-numeric, and
over-cap equals values keep the named probe
fallback; the unknown-argument error and the
usage text name both forms. Before this, the
common equals invocation was an unknown
argument and silently fell back to the
30-frame probe run.

8 new harness checks (stub 10197 / 0, SDK
10194 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.58 `--probe` explicit probe run

The parser recognises `--probe`: the same
30-frame probe run as no arguments, named as
chosen ("VR run: probe, 30 frames (--probe)")
instead of defaulted ("(no --vr)"), so a
hardware-run script states which run it wants.
Combining `--probe` with `--vr` /
`--vr-frames` (spaced or equals form, either
order) is a named conflict with probe fallback
— ambiguous invocation never guesses long.
Duplicate `--probe` or any other parse error
clears it; help/version win over it. Usage
text and the unknown-argument error name it.
Console `--probe` exercised locally (summary
in the startup log; no runtime here).

8 new harness checks (stub 10205 / 0, SDK
10202 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.59 `--vr-seconds N` duration form

The parser recognises `--vr-seconds N` and
`--vr-seconds=N` as the same flag: a
sustained run at N x 90 frames (1..600 s,
cap equal to the frame cap), summary naming
the conversion ("--vr-seconds 60 at 90 Hz")
so the bounded frame count stays explicit.
It may combine with `--vr` (explicit count
wins); combining with `--vr-frames` or
`--probe` is a named conflict with probe
fallback, duplicates are counted across
both forms, help/version win over it, and
bad values keep the named probe fallback.
Usage text and the unknown-argument error
name it. Console `--vr-seconds=2`
exercised locally (sustained, 180 frames;
no runtime here).

8 new harness checks (stub 10213 / 0, SDK
10210 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.60 `--vr-minutes N` duration form

The parser recognises `--vr-minutes N` and
`--vr-minutes=N` as the same flag: a
sustained run at N x 60 x 90 frames
(1..10 min, cap equal to the frame cap),
summary naming the conversion
("--vr-minutes 1 at 90 Hz"). It may combine
with `--vr` (explicit count wins); combining
with `--vr-frames`, `--vr-seconds`, or
`--probe` is a named conflict with probe
fallback, duplicates are counted across
both forms, help/version win over it, and
bad values keep the named probe fallback.
Usage text and the unknown-argument error
name it. Console `--vr-minutes=1`
exercised locally (sustained, 5400 frames;
no runtime here).

8 new harness checks (stub 10221 / 0, SDK
10218 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.61 `--` end-of-options terminator

A bare `--` ends option parsing: every
argument after it is ignored, never parsed
as an option and never an unknown-argument
error, so `-- --vr` is a probe run,
`-- --help` shows no help, a second `--`
is just a trailing argument, and `--`
alone is the same 30-frame probe as no
arguments. Options before `--` keep their
effect, an error before it keeps the named
probe fallback, and help/version before it
still win. Usage text and the
unknown-argument error name it. Console
`--`, `-- --vr` (probe summary in the
startup log), `--vr --` (sustained, 5400
frames), and `--help` exercised locally
(no runtime here).

8 new harness checks (stub 10229 / 0, SDK
10226 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.62 sustained-run summary names its source flag

`--vr` and `--vr-frames N` summaries now end
"(--vr)" / "(--vr-frames N)", like the
duration forms, so a hardware-run startup
log names which invocation chose the count
(5400 by frames reads differently from 5400
by `--vr`; a combined `--vr` names the
winning explicit count). Errors and
help/version clear the recorded source;
probe summaries unchanged. Console
`--vr-frames=60` exercised locally
(sustained, 60 frames (--vr-frames 60);
no runtime here).

8 new harness checks (stub 10237 / 0, SDK
10234 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.63 unknown-argument suggestion

An unknown argument close to a known long
flag names it in the error ("did you mean
'--vr'?"): edit distance 1 for short names,
2 for longer ones, equals values stripped
first (`--vr-frame=60` suggests
`--vr-frames`). Far unknowns suggest
nothing. The suggestion never runs the flag
it names — probe fallback still applies, a
typo after `--` stays ignored, and the usage
text names the behaviour. Console `--vrr`
exercised locally (probe fallback naming the
suggestion; no runtime here).

8 new harness checks (stub 10245 / 0, SDK
10242 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.64 combined short flags

`-hV` is `-h -V`: help wins over version
either order and over `--vr`, a repeated
letter or a cluster duplicating a long form
is the named duplicate error, any other
letter makes the whole argument unknown
(never partially honoured), a cluster after
`--` stays ignored. Usage text names the
form. Console `-hV` and `-hx` exercised
locally (no runtime here).

8 new harness checks (stub 10253 / 0, SDK
10250 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.65 equals value on a no-value flag

`--vr=true` / `--help=x` / `--version=1` /
`--probe=yes` / `--vr=` is a named
takes-no-value error with probe fallback,
never honoured and never answered with a
"did you mean" suggestion of the flag
already spelled right. Value flags keep
their equals form; after `--` it stays
ignored. Usage text names it. Console
`--vr=true` exercised locally (no runtime
here).

8 new harness checks (stub 10261 / 0, SDK
10258 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.66 case-mangled flag suggestion

Flags are case-sensitive: `--VR` / `--Help` /
`--PROBE` / `--Vr-Frames=60` / `-H` / `-v`
stays an unknown argument with probe
fallback, never honoured, and the suggestion
names the exact known spelling instead of
counting case flips as edits. After `--` it
stays ignored; a far unknown still suggests
nothing. Usage text names case sensitivity.
Console `--VR` exercised locally (no runtime
here).

8 new harness checks (stub 10269 / 0, SDK
10266 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.67 unambiguous long-flag abbreviation

A long flag may be typed as an unambiguous
prefix: `--vr-f=60` is `--vr-frames=60`,
`--vr-s 2`, `--vr-m=1`, `--hel`, `--vers`,
`--prob`. An exact flag always wins (`--vr`
is itself); an ambiguous prefix (`--vr-`,
`--v`) is a named error listing the
candidates, with probe fallback, never a
guess. Expansion precedes dispatch, so
duplicates across abbreviated/full forms and
`--hel=x` (takes no value, naming `--help`)
behave as the full spelling; `--VR-F=60`
stays unknown and an abbreviation after
`--` stays ignored. `--vr-frame=60` /
`--vr-second` / `--vr-minute` are now
honoured prefixes, superseding their M19.63
suggestion checks. Usage text names it.
Console `--vr-f=60` (sustained, 60 frames)
and `--vr-` (named ambiguous fallback)
exercised locally (no runtime here).

8 new harness checks (stub 10277 / 0, SDK
10274 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.68 missing value before an option

A value flag followed by another option
(`--vr-frames --help`, `--vr-seconds --vr`,
`--vr-minutes --`, abbreviated `--vr-f --hel`,
`-h`/`-V`, unknown `--bogus`) is a named
missing value with probe fallback, naming the
option found instead; that option is not
honoured either. A negative number (`-5`)
keeps its not-a-count error. Usage text names
it. Console `--vr-frames --help` exercised
locally (named probe fallback; no runtime
here).

8 new harness checks (stub 10285 / 0, SDK
10282 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.69 positional argument named as such

A bare word, number, filename, `-`, or empty
argument is named an unexpected positional (none
are accepted) with probe fallback; a bare flag
name (`vr`, `help`, `version`, `probe`,
`vr-frames`, `h`/`V`) suggests the flag and never
runs it. After `--` a positional stays ignored.
Usage text names it. Console `vr` exercised
locally (named probe fallback; no runtime here).

8 new harness checks (stub 10293 / 0, SDK
10290 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.70 Windows command-line splitter pinned

The wWinMain splitter is now the pure
`split_vr_run_command_line`, harness-pinned on every
platform: space/tab separate, double quotes group
(empty pair = named empty argument, adjacent quotes
join, unterminated quote groups to the end),
backslash ordinary, non-ASCII becomes '?' and is
named as unknown. Semantics unchanged from the
Windows-only original. Usage text names the
quoting. Console `--help` exercised locally.

8 new harness checks (stub 10301 / 0, SDK
10298 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.71 Windows backslash-quote rules

The splitter's backslash handling now follows the
Windows CommandLineToArgvW rules: 2n backslashes
before a quote are n literal backslashes and the
quote still groups, 2n+1 are n literal backslashes
and a literal quote, backslashes before anything
else stay literal. Supersedes M19.70's
backslash-ordinary pin. Usage text names it.
Console `--help` exercised locally.

8 new harness checks (stub 10309 / 0, SDK
10306 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.72 Windows slash-form flags

The Windows slash form of a known flag is the same
flag: `/vr`, `/vr-frames=60`, `/?` for help, `/h`,
`/V`, `/hV`. Conversion precedes abbreviation and
dispatch, so duplicates, conflicts, precedence, and
the takes-no-value error see the full spelling;
`/VR` stays unknown with its suggestion, and a slash
word that is no flag (`/tmp`) keeps its positional
error. Usage text names it. Console `/?` exercised
locally.

8 new harness checks (stub 10317 / 0, SDK
10314 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.73 Windows colon-form values

The colon form of a value flag is the same flag as
the equals form: `--vr-frames:60` and
`/vr-frames:60` are `--vr-frames=60` (likewise
seconds/minutes). Conversion precedes abbreviation
and dispatch, so duplicates, the ambiguous prefix
error, and the takes-no-value error (`--vr:true`,
`/h:x`) see the full spelling; `--VR:60` stays
unknown with its suggestion, and a colon word that
is no flag (`12:30`, `/tmp:60`) keeps its
positional error. Usage text names it. Console
`--vr-frames:60` exercised locally.

8 new harness checks (stub 10325 / 0, SDK
10322 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.74 Single-dash long flags

The single-dash form of a long flag is the same
flag: `-vr`, `-help`, `-vr-frames=60`,
`-vr-frames:60`. Conversion precedes abbreviation
and dispatch, so duplicates, the ambiguous prefix
error, and the takes-no-value error (`-vr:true`,
`-h:x`) see the full spelling; `-VR` stays
unknown with its suggestion, a single-dash word
that is no flag (`-bogus`) keeps its unknown
error, and `-hV` still combines the short flags.
Usage text names it. Console `-vr-frames=60`
exercised locally.

8 new harness checks (stub 10333 / 0, SDK
10330 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.75 Underscore-form long flags

The underscore spelling of a long flag is the same
flag: `--vr_frames=60`, `--vr_seconds 2`,
`--vr_minutes:1`, likewise `-vr_frames` and
`/vr_frames`. Conversion precedes the colon
conversion, abbreviation, and dispatch, so
duplicates, the ambiguous prefix error, and a
missing value before an underscore option see the
full spelling; `--VR_FRAMES` stays unknown with
its suggestion, `--bogus_name` keeps its unknown
error, and a bare `vr_frames` suggests the flag.
Usage text names it. Console `--vr_frames=60`
exercised locally.

8 new harness checks (stub 10341 / 0, SDK
10338 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.76 Thousands-grouped counts

A count may group thousands with commas or
underscores: `--vr-frames=54,000` and
`--vr-frames=54_000` are the cap. Grouping is
strict (one separator kind, first group 1-3 digits,
later groups exactly 3); misgrouped, mixed, and
doubled separators stay not-a-count, grouped
over-cap keeps the cap error, grouped zero keeps
the zero error naming the value as typed. Usage
text names it. Console `--vr-frames=5,400`
exercised locally.

8 new harness checks (stub 10349 / 0, SDK
10346 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.77 Plus-signed counts

A count may carry one leading plus sign:
`--vr-frames=+60` and grouped `+54,000` are the
same counts, likewise seconds/minutes and the
space/colon/slash/single-dash forms. Only one
plus, only before a digit — `+` alone, `++60`,
`+,5400`, trailing `60+`, and any minus stay
not-a-count; plus-signed over-cap and zero keep
their named errors naming the value as typed.
Usage text names it. Console `--vr-frames=+60`
exercised locally.

8 new harness checks (stub 10357 / 0, SDK
10354 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.78 Whitespace-padded counts

Spaces/tabs padding a count are trimmed:
`--vr-frames= 60 `, a quoted `" 60"`, and padded
plus/grouped ` +54,000 ` are the same counts,
likewise seconds/minutes and the colon/slash/
single-dash forms. Interior whitespace (`6 0`,
`+ 60`, `54 ,000`) and a padding-only value stay
not-a-count; padded over-cap and zero keep their
named errors naming the value as typed, padding
included. Usage text names it. Console
`--vr-frames= 60 ` exercised locally.

8 new harness checks (stub 10365 / 0, SDK
10362 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.79 Unit-suffixed counts

A count may carry its own unit: `--vr-frames=60f`,
`--vr-seconds=60s`, `--vr-minutes=1m`, and the long
forms `frames`/`seconds`/`minutes` (any case),
likewise the space/colon/slash/single-dash forms.
Only the flag's own unit converts — a mismatched
unit (`--vr-frames=60s`) stays not-a-count, never
converted, as do a suffix alone and a doubled
suffix; spaces/tabs between count and suffix are
trimmed, so ` +54,000 frames ` works. Suffixed
over-cap and zero keep their named errors naming
the value as typed. Usage text names it. Console
`--vr-seconds=60s` exercised locally.

8 new harness checks (stub 10373 / 0, SDK
10370 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.80 Fractional counts

A count may carry a decimal fraction:
`--vr-minutes=0.5`, `--vr-seconds=1.5`, and
`--vr-frames=60.0`, likewise the other flag forms
and with plus/grouping/padding/unit suffix. Only a
fraction landing on a whole frame converts — a
fraction of a frame (`60.5` frames, `0.01` seconds)
stays not-a-count, never rounded, as do malformed
fractions. Fractional over-cap and zero keep their
named errors naming the value as typed; the summary
names the fraction as typed. Usage text names it.
Console `--vr-minutes=0.5` exercised locally.

8 new harness checks (stub 10381 / 0, SDK
10378 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.81 Exponent counts

A count may carry a decimal exponent:
`--vr-frames=5.4e4` is the cap,
`--vr-seconds=1.5e1`, and `--vr-minutes=15e-1`,
likewise the other flag forms and with
plus/grouping/padding/unit suffix. The exponent
only shifts the exact thousandths — a result
below one thousandth or off a whole frame stays
not-a-count, never rounded, as do malformed
exponents. A huge exponent is the named over-cap
error, never an overflow; exponent over-cap and
zero keep their named errors naming the value as
typed. Usage text names it. Console
`--vr-frames=5.4e4` exercised locally.

8 new harness checks (stub 10389 / 0, SDK
10386 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.82 Hexadecimal counts

A count may be hexadecimal:
`--vr-frames=0xD2F0` is the cap,
`--vr-seconds=0x3c`, and `--vr-minutes=0x1`,
likewise the other flag forms and with
plus/padding/unit suffix. Hex digits consume a
trailing `f` (a digit, not the frames unit;
`0x3c f` or the long unit still works),
underscores may separate hex digits, and no
fraction/exponent follows a hex count. Malformed
hex stays not-a-count. A huge hex count is the
named over-cap error, never an overflow; hex
over-cap and zero keep their named errors naming
the value as typed. Usage text names it. Console
`--vr-frames=0x3c` exercised locally.

8 new harness checks (stub 10397 / 0, SDK
10394 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.83 Binary counts

A count may be binary:
`--vr-frames=0b1101001011110000` is the cap,
`--vr-seconds=0b111100`, and `--vr-minutes=0b1`,
likewise the other flag forms and with
plus/padding/unit suffix. Underscores may
separate binary digits, and no fraction/exponent
follows a binary count. Malformed binary stays
not-a-count. A huge binary count is the named
over-cap error, never an overflow; binary
over-cap and zero keep their named errors naming
the value as typed. Usage text names it. Console
`--vr-frames=0b111100` exercised locally.

8 new harness checks (stub 10405 / 0, SDK
10402 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.84 Octal counts

A count may be octal:
`--vr-frames=0o151360` is the cap,
`--vr-seconds=0o74`, and `--vr-minutes=0o1`,
likewise the other flag forms and with
plus/padding/unit suffix. A leading zero alone
stays decimal (`074` is 74). Underscores may
separate octal digits, and no fraction/exponent
follows an octal count. Malformed octal stays
not-a-count. A huge octal count is the named
over-cap error, never an overflow; octal
over-cap and zero keep their named errors naming
the value as typed. Usage text names it. Console
`--vr-frames=0o74` exercised locally.

8 new harness checks (stub 10413 / 0, SDK
10410 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.85 Explicit decimal counts

A count may name decimal explicitly:
`--vr-frames=0d54000` is the cap,
`--vr-seconds=0d60`, and `--vr-minutes=0d1`,
likewise the other flag forms and with
plus/padding/unit suffix. Underscores may
separate decimal digits, and no fraction,
exponent, or comma grouping follows the prefix.
Malformed decimal stays not-a-count. A huge
decimal count is the named over-cap error, never
an overflow; decimal over-cap and zero keep
their named errors naming the value as typed.
Usage text names it. Console `--vr-frames=0d60`
exercised locally.

8 new harness checks (stub 10421 / 0, SDK
10418 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.86 Ratio counts

A count may be a ratio of two plain decimal
integers: `--vr-minutes=1/2` is half a minute,
`--vr-seconds=3/2` is 1.5 seconds, and
`--vr-frames=120/2` is 60 frames, likewise the
other flag forms and with plus/padding/unit
suffix. Only a ratio exact to a thousandth of
the unit converts; `1/3`, a zero denominator,
and malformed ratios stay not-a-count, never
rounded. A huge ratio is the named over-cap
error, never an overflow; ratio over-cap and
zero keep their named errors naming the value
as typed. Usage text names it. Console
`--vr-minutes=1/2` exercised locally.

8 new harness checks (stub 10429 / 0, SDK
10426 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.87 Percent-of-cap counts

A count may be a percentage of its flag's cap:
`--vr-frames=50%` is half the sustained cap,
`--vr-seconds=10%` is 60 seconds, and
`--vr-minutes=10%` is 1 minute, likewise the
other flag forms and with plus/padding/unit
suffix. The percentage is a plain decimal, and
only one exact to a thousandth of the unit
converts; `0.001%` of a minute and malformed
percentages stay not-a-count, never rounded.
Past `100%` is the named over-cap error, never
an overflow; `0%` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=10%` exercised
locally.

8 new harness checks (stub 10437 / 0, SDK
10434 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.88 Clock-duration counts

A duration count may be clock form:
`--vr-seconds=1:30` is 90 seconds,
`--vr-minutes=1:30` is 1.5 minutes, and `10:00`
is either cap, likewise the other flag forms
and with plus/padding/unit suffix. Minutes and
exactly two second digits (00–59), with an
optional fraction after the seconds; only the
duration flags convert — a colon count on
`--vr-frames` stays not-a-count. Only a clock
exact to a thousandth of the unit converts;
`0:01` of a minute and malformed clocks stay
not-a-count, never rounded. Past the cap is
the named over-cap error, never an overflow;
`0:00` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=1:30` exercised locally.

8 new harness checks (stub 10445 / 0, SDK
10442 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.89 ISO 8601 duration counts

A duration count may be an ISO 8601 duration:
`--vr-seconds=PT1M30S` is 90 seconds,
`--vr-minutes=PT1M30S` is 1.5 minutes, and
`PT10M` is either cap, likewise the other flag
forms and with plus/padding. Time part only,
hours then minutes then seconds, each at most
once and in that order, case-insensitive, with
an optional fraction (point or comma) on the
last component only; only the duration flags
convert — an ISO duration on `--vr-frames`
stays not-a-count. Only a duration exact to a
thousandth of the unit converts; `PT1S` of a
minute and malformed durations stay
not-a-count, never rounded. Past the cap is
the named over-cap error, never an overflow;
`PT0S` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=PT1M30S` exercised locally.

8 new harness checks (stub 10453 / 0, SDK
10450 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.90 compound duration counts

A duration count may be compound units:
`--vr-seconds=1m30s` is 90 seconds,
`--vr-minutes=1m30s` is 1.5 minutes, `10m`
is either cap, and `--vr-seconds=2m` is 120
seconds, likewise the other flag forms and
with plus/padding. Hours then minutes then
seconds, each at most once and in that
order, case-insensitive, long unit words
too (h/hr/hrs/hour/hours,
m/min/mins/minute/minutes,
s/sec/secs/second/seconds), with an
optional fraction (point) on the last
component only; only the duration flags
convert — a compound duration on
`--vr-frames` stays not-a-count. A lone
own-unit suffix keeps the M19.79 parse and
a lone seconds suffix on `--vr-minutes`
stays its mismatched suffix. Only a
duration exact to a thousandth of the unit
converts; `0m1s` of a minute and malformed
compound durations stay not-a-count, never
rounded. Past the cap is the named
over-cap error, never an overflow; `0m0s`
keeps its named zero error naming the
value as typed. Usage text names it.
Console `--vr-seconds=1m30s` exercised
locally.

8 new harness checks (stub 10461 / 0, SDK
10458 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.91 millisecond compound durations

A compound duration may end in
milliseconds: `--vr-seconds=500ms` is half
a second, `--vr-seconds=1m30s500ms` is
90.5 seconds, `--vr-minutes=30000ms` is
half a minute, and `600000ms` is either
cap, likewise the other flag forms and
with plus/padding. Milliseconds come after
seconds, at most once, case-insensitive,
long unit words too
(ms/msec/msecs/millisecond/milliseconds);
only the duration flags convert —
milliseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a millisecond (`1.5ms`),
`500ms` of a minute, a millisecond count
landing off a whole frame (`10ms`), and
malformed compound durations stay
not-a-count, never rounded. Past the cap
is the named over-cap error, never an
overflow; `0ms` keeps its named zero error
naming the value as typed. Usage text
names it. Console
`--vr-seconds=1m30s500ms` exercised
locally.

8 new harness checks (stub 10469 / 0, SDK
10466 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.92 microsecond compound durations

A compound duration may end in
microseconds: `--vr-seconds=500000us` is
half a second, `--vr-seconds=1s500000us`
is 1.5 seconds, `--vr-minutes=30000000us`
is half a minute, and `600000000us` is
either cap, likewise the other flag forms
and with plus/padding. Microseconds come
after milliseconds, at most once,
case-insensitive, long unit words too
(us/usec/usecs/microsecond/microseconds);
only the duration flags convert —
microseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a microsecond (`1.5us`), a
microsecond count not a whole millisecond
(`1500us`), `500000us` of a minute, a count
landing off a whole frame (`10000us`), and
malformed compound durations stay
not-a-count, never rounded. Past the cap
is the named over-cap error, never an
overflow; `0us` keeps its named zero error
naming the value as typed. Usage text
names it. Console
`--vr-seconds=1s500000us` exercised
locally.

8 new harness checks (stub 10477 / 0, SDK
10474 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.93 nanosecond compound durations

A compound duration may end in
nanoseconds: `--vr-seconds=500000000ns` is
half a second, `--vr-seconds=1s500000000ns`
is 1.5 seconds, `--vr-minutes=30000000000ns`
is half a minute, and `600000000000ns` is
either cap, likewise the other flag forms
and with plus/padding. Nanoseconds come
after microseconds, at most once,
case-insensitive, long unit words too
(ns/nsec/nsecs/nanosecond/nanoseconds);
only the duration flags convert —
nanoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a nanosecond (`1.5ns`), a
nanosecond count not a whole millisecond
(`1500000ns`), `500000000ns` of a minute, a
count landing off a whole frame
(`10000000ns`), and malformed compound
durations stay not-a-count, never rounded.
Past the cap is the named over-cap error,
never an overflow; `0ns` keeps its named
zero error naming the value as typed.
Usage text names it. Console
`--vr-seconds=1s500000000ns` exercised
locally.

8 new harness checks (stub 10485 / 0, SDK
10482 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.94 picosecond compound durations

A compound duration may end in
picoseconds: `--vr-seconds=500000000000ps`
is half a second,
`--vr-seconds=1s500000000000ps` is 1.5
seconds, `--vr-minutes=30000000000000ps` is
half a minute, and `600000000000000ps` is
either cap, likewise the other flag forms
and with plus/padding. Picoseconds come
after nanoseconds, at most once,
case-insensitive, long unit words too
(ps/psec/psecs/picosecond/picoseconds);
only the duration flags convert —
picoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a picosecond (`1.5ps`), a
picosecond count not a whole millisecond
(`1500000000ps`), `500000000000ps` of a
minute, a count landing off a whole frame
(`10000000000ps`), and malformed compound
durations stay not-a-count, never rounded.
Past the cap is the named over-cap error,
never an overflow; `0ps` keeps its named
zero error naming the value as typed.
Usage text names it. Console
`--vr-seconds=1s500000000000ps` exercised
locally.

8 new harness checks (stub 10493 / 0, SDK
10490 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.95 femtosecond compound durations

A compound duration may end in
femtoseconds: `--vr-seconds=500000000000000fs`
is half a second,
`--vr-seconds=1s500000000000000fs` is 1.5
seconds, `--vr-minutes=30000000000000000fs`
is half a minute, and
`600000000000000000fs` is either cap,
likewise the other flag forms and with
plus/padding. Femtoseconds come after
picoseconds, at most once,
case-insensitive, long unit words too
(fs/fsec/fsecs/femtosecond/femtoseconds);
only the duration flags convert —
femtoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a femtosecond (`1.5fs`), a
femtosecond count not a whole millisecond
(`1500000000000fs`), `500000000000000fs` of
a minute, a count landing off a whole frame
(`10000000000000fs`), and malformed compound
durations stay not-a-count, never rounded.
Past the cap is the named over-cap error,
never an overflow (the saturation bound
raised past the femtosecond cap stays
inside uint64_t and the millisecond total
saturates); `0fs` keeps its named zero
error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1s500000000000000fs`
exercised locally.

8 new harness checks (stub 10501 / 0, SDK
10498 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.96 attosecond compound durations

A compound duration may end in
attoseconds: `--vr-seconds=500000000000000000as`
is half a second,
`--vr-seconds=1s500000000000000000as` is 1.5
seconds, `--vr-minutes=30000000000000000000as`
is half a minute, and
`600000000000000000000as` is either cap,
likewise the other flag forms and with
plus/padding. Attoseconds come after
femtoseconds, at most once,
case-insensitive, long unit words too
(as/asec/asecs/attosecond/attoseconds);
only the duration flags convert —
attoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of an attosecond (`1.5as`), an
attosecond count not a whole millisecond
(`1500000000000as`), `500000000000000000as` of
a minute, a count landing off a whole frame
(`10000000000000000as`), and malformed compound
durations stay not-a-count, never rounded.
The cap count overflows uint64_t, so the
component converts from its digit string
(last fifteen digits all zero for exactness,
millisecond quotient saturated past the
cap); past the cap is the named over-cap
error, never an overflow; `0as` keeps its
named zero error naming the value as typed.
Usage text names it. Console
`--vr-seconds=1s500000000000000000as`
exercised locally.

8 new harness checks (stub 10509 / 0, SDK
10506 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.97 zeptosecond compound durations

A compound duration may end in
zeptoseconds: `--vr-seconds=500000000000000000000zs`
is half a second,
`--vr-seconds=1s500000000000000000000zs` is
1.5 seconds,
`--vr-minutes=30000000000000000000000zs` is
half a minute, and
`600000000000000000000000zs` is either cap,
likewise the other flag forms and with
plus/padding. Zeptoseconds come after
attoseconds, at most once,
case-insensitive, long unit words too
(zs/zsec/zsecs/zeptosecond/zeptoseconds);
only the duration flags convert —
zeptoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a zeptosecond (`1.5zs`), a
zeptosecond count not a whole millisecond
(`1500000000000000000zs`),
`500000000000000000000zs` of a minute, a
count landing off a whole frame
(`10000000000000000000zs`), and malformed
compound durations stay not-a-count, never
rounded. The cap count overflows
uint64_t, so the component converts from
its digit string (last eighteen digits all
zero for exactness, millisecond quotient
saturated past the cap); past the cap is
the named over-cap error, never an
overflow; `0zs` keeps its named zero error
naming the value as typed. Usage text
names it. Console
`--vr-seconds=1s500000000000000000000zs`
exercised locally.

8 new harness checks (stub 10517 / 0, SDK
10514 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.98 yoctosecond compound durations

A compound duration may end in
yoctoseconds: `--vr-seconds=500000000000000000000000ys`
is half a second,
`--vr-seconds=1s500000000000000000000000ys` is
1.5 seconds,
`--vr-minutes=30000000000000000000000000ys` is
half a minute, and
`600000000000000000000000000ys` is either cap,
likewise the other flag forms and with
plus/padding. Yoctoseconds come after
zeptoseconds, at most once,
case-insensitive, long unit words too
(ys/ysec/ysecs/yoctosecond/yoctoseconds);
only the duration flags convert —
yoctoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a yoctosecond (`1.5ys`), a
yoctosecond count not a whole millisecond
(`1500000000000000000000ys`),
`500000000000000000000000ys` of a minute, a
count landing off a whole frame
(`10000000000000000000000ys`), and malformed
compound durations stay not-a-count, never
rounded. The cap count overflows
uint64_t, so the component converts from
its digit string (last twenty-one digits all
zero for exactness, millisecond quotient
saturated past the cap); past the cap is
the named over-cap error, never an
overflow; `0ys` keeps its named zero error
naming the value as typed. Usage text
names it. Console
`--vr-seconds=1s500000000000000000000000ys`
exercised locally.

8 new harness checks (stub 10525 / 0, SDK
10522 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.99 rontosecond compound durations

A compound duration may end in
rontoseconds: `--vr-seconds=500000000000000000000000000rs`
is half a second,
`--vr-seconds=1s500000000000000000000000000rs` is
1.5 seconds,
`--vr-minutes=30000000000000000000000000000rs` is
half a minute, and
`600000000000000000000000000000rs` is either cap,
likewise the other flag forms and with
plus/padding. Rontoseconds come after
yoctoseconds, at most once,
case-insensitive, long unit words too
(rs/rsec/rsecs/rontosecond/rontoseconds);
only the duration flags convert —
rontoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a rontosecond (`1.5rs`), a
rontosecond count not a whole millisecond
(`1500000000000000000000000rs`),
`500000000000000000000000000rs` of a minute, a
count landing off a whole frame
(`10000000000000000000000000rs`), and malformed
compound durations stay not-a-count, never
rounded. The cap count overflows
uint64_t, so the component converts from
its digit string (last twenty-four digits all
zero for exactness, millisecond quotient
saturated past the cap); past the cap is
the named over-cap error, never an
overflow; `0rs` keeps its named zero error
naming the value as typed. Usage text
names it. Console
`--vr-seconds=1s500000000000000000000000000rs`
exercised locally.

8 new harness checks (stub 10533 / 0, SDK
10530 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.100 quectosecond compound durations

A compound duration may end in
quectoseconds: `--vr-seconds=500000000000000000000000000000qs`
is half a second,
`--vr-seconds=1s500000000000000000000000000000qs` is
1.5 seconds,
`--vr-minutes=30000000000000000000000000000000qs` is
half a minute, and
`600000000000000000000000000000000qs` is either cap,
likewise the other flag forms and with
plus/padding. Quectoseconds come after
rontoseconds, at most once,
case-insensitive, long unit words too
(qs/qsec/qsecs/quectosecond/quectoseconds);
only the duration flags convert —
quectoseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a
fraction of a quectosecond (`1.5qs`), a
quectosecond count not a whole millisecond
(`1500000000000000000000000000qs`),
`500000000000000000000000000000qs` of a minute, a
count landing off a whole frame
(`10000000000000000000000000000qs`), and malformed
compound durations stay not-a-count, never
rounded. The cap count overflows
uint64_t, so the component converts from
its digit string (last twenty-seven digits all
zero for exactness, millisecond quotient
saturated past the cap); past the cap is
the named over-cap error, never an
overflow; `0qs` keeps its named zero error
naming the value as typed. Usage text
names it. Console
`--vr-seconds=1s500000000000000000000000000000qs`
exercised locally.

8 new harness checks (stub 10541 / 0, SDK
10538 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.101 decisecond compound durations

A compound duration may carry deciseconds:
`--vr-seconds=5ds` is half a second,
`--vr-seconds=1s5ds` is 1.5 seconds,
`--vr-minutes=300ds` is half a minute, and
`6000ds` is either cap, likewise the other
flag forms and with plus/padding. Deciseconds
come after seconds and before milliseconds,
at most once, case-insensitive, long unit
words too (ds/dsec/dsecs/decisecond/
deciseconds); only the duration flags convert
— deciseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a decisecond
fraction below a whole millisecond
(`1.001ds`), `5ds` of a minute, a count
landing off a whole frame (`0.1ds`), and
malformed compound durations stay
not-a-count, never rounded. Past the cap is
the named over-cap error, never an overflow;
`0ds` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=1s5ds` exercised locally.

8 new harness checks (stub 10549 / 0, SDK
10546 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.102 centisecond compound durations

A compound duration may carry centiseconds:
`--vr-seconds=50cs` is half a second,
`--vr-seconds=1s50cs` is 1.5 seconds,
`--vr-minutes=3000cs` is half a minute, and
`60000cs` is either cap, likewise the other
flag forms and with plus/padding. Centiseconds
come after deciseconds and before
milliseconds, at most once, case-insensitive,
long unit words too (cs/csec/csecs/centisecond/
centiseconds); only the duration flags convert
— centiseconds on `--vr-frames` stay
not-a-count. Only a duration exact to a
thousandth of the unit converts; a centisecond
fraction below a whole millisecond
(`1.001cs`), `50cs` of a minute, a count
landing off a whole frame (`0.1cs`), and
malformed compound durations stay
not-a-count, never rounded. Past the cap is
the named over-cap error, never an overflow;
`0cs` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=1s50cs` exercised locally.

8 new harness checks (stub 10557 / 0, SDK
10554 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.103 day compound durations

A compound duration may carry days:
`--vr-seconds=0.001d` is 86.4 seconds,
`--vr-seconds=0d1m30s` is 90 seconds, and
`--vr-minutes=0.005d` is 7.2 minutes, likewise
the other flag forms and with plus/padding.
Days come before hours, at most once,
case-insensitive, long unit words too
(d/day/days); only the duration flags convert
— days on `--vr-frames` stay not-a-count. A
day fraction exact to a thousandth converts; a
fraction before a finer component
(`0.001d30s`) and malformed compound durations
stay not-a-count, never rounded. The
explicit-decimal prefix keeps its parse
(`0d60` is still decimal 60), while `0d` alone
is now the named zero error. Past the cap is
the named over-cap error, never an overflow;
`0d` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=0d1m30s` exercised locally.

8 new harness checks (stub 10565 / 0, SDK
10562 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.104 week compound durations

A compound duration may carry weeks:
`--vr-seconds=0w1m30s` is 90 seconds and
`--vr-minutes=0w0d1m30s` is 1.5 minutes,
likewise the other flag forms and with
plus/padding. Weeks come before days, at most
once, case-insensitive, long unit words too
(w/week/weeks); only the duration flags convert
— weeks on `--vr-frames` stay not-a-count. The
smallest nonzero week fraction exact to a
thousandth (`0.001w`, 604.8 s) is already past
either cap, so it is the named over-cap error,
never rounded down; a fraction before a finer
component and malformed compound durations stay
not-a-count, never rounded. Past the cap is
the named over-cap error, never an overflow;
`0w` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=0w1m30s` exercised locally.

8 new harness checks (stub 10573 / 0, SDK
10570 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.105 fortnight compound durations

A compound duration may carry fortnights:
`--vr-seconds=0fn1m30s` is 90 seconds and
`--vr-minutes=0fn0w0d1m30s` is 1.5 minutes,
likewise the other flag forms and with
plus/padding. Fortnights (exactly 14 days; a
month/year has no fixed length, so neither is
guessed) come before weeks, at most once,
case-insensitive, long unit words too
(fn/fortnight/fortnights); only the duration
flags convert — fortnights on `--vr-frames`
stay not-a-count. The smallest nonzero
fortnight fraction exact to a thousandth
(`0.001fn`, 1209.6 s) is already past either
cap, so it is the named over-cap error, never
rounded down; a fraction before a finer
component and malformed compound durations
stay not-a-count, never rounded. Past the cap
is the named over-cap error, never an overflow;
`0fn` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=0fn1m30s` exercised locally.

8 new harness checks (stub 10581 / 0, SDK
10578 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.106 ISO 8601 date-part durations

An ISO 8601 duration may carry a date part:
`--vr-seconds=P0DT1M30S` is 90 seconds and
`--vr-minutes=P0W0DT1M30S` is 1.5 minutes,
likewise the other flag forms and with
plus/padding. Weeks then days before the `T`,
fixed lengths only (week 7 days, day 24 h);
years and months have no fixed length, so
neither is guessed (`P1Y`, date-part `P1M`
stay not-a-count; `M` after `T` is minutes as
before). Each component at most once, in
order, case-insensitive, fraction (point/comma,
at most three digits) on the last component
only; only the duration flags convert — a date
part on `--vr-frames` stays not-a-count.
`P0.001D` is 86.4 seconds and converts; the
smallest nonzero week fraction (`P0.001W`,
604.8 s) is already past either cap, so it is
the named over-cap error, never rounded down;
a fraction before a finer component and
malformed ISO durations stay not-a-count,
never rounded. Past the cap is the named
over-cap error, never an overflow; `P0W` keeps
its named zero error naming the value as
typed. Usage text names it. Console
`--vr-seconds=P0DT1M30S` exercised locally.

8 new harness checks (stub 10589 / 0, SDK
10586 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.107 Clock hours durations

A clock duration may carry hours:
`--vr-seconds=0:01:30` is 90 seconds and
`--vr-minutes=0:01:30` is 1.5 minutes,
`0:10:00` is either cap, likewise the other
flag forms and with plus/padding/unit. Hours
any digits, then exactly two minute digits and
two second digits, each 00-59, optional
fraction (at most three digits) after the
seconds; only the duration flags convert — an
hours clock on `--vr-frames` stays not-a-count.
Only a clock exact to a thousandth of the unit
converts (`0:00:01` of a minute stays
not-a-count, never rounded); a third colon,
malformed minute/second fields, and minutes or
seconds past 59 stay not-a-count. Past the cap
is the named over-cap error, never an overflow;
`0:00:00` keeps its named zero error naming the
value as typed. Usage text names it. Console
`--vr-seconds=0:01:30` exercised locally.

8 new harness checks (stub 10597 / 0, SDK
10594 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.108 Clock days durations

A clock duration may carry days:
`--vr-seconds=0:00:01:30` is 90 seconds and
`--vr-minutes=0:00:01:30` is 1.5 minutes,
`0:00:10:00` is either cap, likewise the other
flag forms and with plus/padding/unit. Days
any digits, then exactly two hour digits
00-23, two minute digits and two second
digits each 00-59, optional fraction (at most
three digits) after the seconds; only the
duration flags convert — a days clock on
`--vr-frames` stays not-a-count. Only a clock
exact to a thousandth of the unit converts
(`0:00:00:01` of a minute stays not-a-count,
never rounded); a fourth colon, malformed
hour/minute/second fields, hours past 23, and
minutes or seconds past 59 stay not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0:00:00:00` keeps its
named zero error naming the value as typed.
Usage text names it. Console
`--vr-seconds=0:00:01:30` exercised locally.

8 new harness checks (stub 10605 / 0, SDK
10602 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.109 Clock weeks durations

A clock duration may carry weeks:
`--vr-seconds=0:00:00:01:30` is 90 seconds and
`--vr-minutes=0:00:00:01:30` is 1.5 minutes,
`0:00:00:10:00` is either cap, likewise the
other flag forms and with plus/padding/unit.
Weeks any digits, then exactly two day digits
00-06, two hour digits 00-23, two minute
digits and two second digits each 00-59,
optional fraction (at most three digits) after
the seconds; only the duration flags convert —
a weeks clock on `--vr-frames` stays
not-a-count. Only a clock exact to a thousandth
of the unit converts (`0:00:00:00:01` of a
minute stays not-a-count, never rounded); a
fifth colon, malformed day/hour/minute/second
fields, days past 6, hours past 23, and minutes
or seconds past 59 stay not-a-count. Past the
cap is the named over-cap error, never an
overflow; `0:00:00:00:00` keeps its named zero
error naming the value as typed. Usage text
names it. Console `--vr-seconds=0:00:00:01:30`
exercised locally.

8 new harness checks (stub 10613 / 0, SDK
10610 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.110 Clock fortnights durations

A clock duration may carry fortnights:
`--vr-seconds=0:00:00:00:01:30` is 90 seconds
and `--vr-minutes=0:00:00:00:01:30` is 1.5
minutes, `0:00:00:00:10:00` is either cap,
likewise the other flag forms and with
plus/padding/unit. Fortnights any digits
(exactly 14 days; month/year not guessed),
then exactly two week digits 00-01, two day
digits 00-06, two hour digits 00-23, two
minute digits and two second digits each
00-59, optional fraction (at most three
digits) after the seconds; only the duration
flags convert — a fortnights clock on
`--vr-frames` stays not-a-count. Only a clock
exact to a thousandth of the unit converts
(`0:00:00:00:00:01` of a minute stays
not-a-count, never rounded); a sixth colon,
malformed week/day/hour/minute/second fields,
weeks past 1, days past 6, hours past 23, and
minutes or seconds past 59 stay not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0:00:00:00:00:00` keeps
its named zero error naming the value as
typed. Usage text names it. Console
`--vr-seconds=0:00:00:00:01:30` exercised
locally. The first CI run on this step failed
both Windows jobs with fatal error C1128
(probe_harness.cpp crossed the COFF section
limit); CMake now compiles the harness with
/bigobj under MSVC.

8 new harness checks (stub 10621 / 0, SDK
10618 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.111 Space-separated compound durations

A compound duration may separate its
components with spaces/tabs:
`--vr-seconds=1m 30s` is 90 seconds and
`--vr-minutes=1m 30s` is 1.5 minutes,
`10m 0s` is either cap, likewise the other
flag forms and with plus/padding/unit. One
or more spaces/tabs between components only:
after a unit, before the next component's
digits; never between a number and its unit
(`1 m30s`, `1m 30 s` stay not-a-count), and a
separator with no following component is not
an empty component. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth); only
the duration flags convert — a spaced
compound on `--vr-frames` stays not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0m 0s` keeps its named
zero error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1m 30s` exercised locally.

8 new harness checks (stub 10629 / 0, SDK
10626 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.112 Fully spaced compound durations

Spaces/tabs may also sit between a compound
component's number and its unit:
`--vr-seconds=1 minute 30 seconds` is 90
seconds and `--vr-minutes=1 m 30 s` is 1.5
minutes, `10 m 0 s` is either cap, likewise
the other flag forms and with
plus/padding/unit; a lone own-unit suffix
already allowed the space. One or more
spaces/tabs after the number (fraction
included) and before the unit word only:
never inside the digits or before the
fraction point (`1 0m30s`, `1 .5m` stay
not-a-count), and a separator with no unit
after it is not an empty unit. All compound
rules stand (order, at most once, fraction on
the last component only, exact to a
thousandth); only the duration flags convert
— a fully spaced compound on `--vr-frames`
stays not-a-count. Past the cap is the named
over-cap error, never an overflow; `0 m 0 s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute 30 seconds` exercised
locally.

8 new harness checks (stub 10637 / 0, SDK
10634 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.113 Conjoined compound durations

Compound components may be joined by the
conjunction "and":
`--vr-seconds=1 minute and 30 seconds` is 90
seconds and `--vr-minutes=1m and 30s` is 1.5
minutes, `10m and 0s` is either cap, likewise
the other flag forms and with
plus/padding/unit. The conjunction sits
between components only, case-insensitive,
with one or more spaces/tabs on each side and
a component after it: a leading, trailing, or
doubled "and", "and" glued to a number or
unit, and "and" with no following component
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth); only
the duration flags convert — a conjoined
compound on `--vr-frames` stays not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0m and 0s` keeps its
named zero error naming the value as typed.
Usage text names it. Console
`--vr-seconds=1 minute and 30 seconds`
exercised locally.

8 new harness checks (stub 10645 / 0, SDK
10642 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.114 Comma-separated compound durations

Compound components may be separated by a
comma, optionally followed by "and" (Oxford
style): `--vr-seconds=1 minute, 30 seconds`
is 90 seconds and `--vr-minutes=1m, and 30s`
is 1.5 minutes, `10m, 0s` is either cap,
likewise the other flag forms and with
plus/padding/unit. The comma sits between
components only: after a unit, before the
next component, spaces/tabs allowed around
the comma and around the optional "and", but
"and" still needs spaces/tabs on each side.
A leading, trailing, or doubled comma, a
comma glued inside a component, a comma with
no following component, and comma+"and" with
no following component stay not-a-count; a
comma inside the digits stays thousands
grouping (`54,000`), never a separator. All
compound rules stand (order, at most once,
fraction on the last component only, exact
to a thousandth); only the duration flags
convert — a comma compound on `--vr-frames`
stays not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m, 0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute, 30 seconds`
exercised locally.

8 new harness checks (stub 10653 / 0, SDK
10650 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.115 Plus-separated compound durations

Compound components may be separated by a
plus sign: `--vr-seconds=1 minute + 30 seconds`
is 90 seconds and `--vr-minutes=1m+30s` is 1.5
minutes, `10m+0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The plus sits between components only: after
a unit, before the next component's digits,
spaces/tabs allowed around it. A leading plus
stays the value's sign; a trailing or doubled
plus, a plus glued inside a component, a plus
with no following component, and plus mixed
with comma or "and" stay not-a-count. All
compound rules stand (order, at most once,
fraction on the last component only, exact to
a thousandth); only the duration flags
convert — a plus compound on `--vr-frames`
stays not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m+0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute + 30 seconds` exercised
locally.

8 new harness checks (stub 10661 / 0, SDK
10658 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.116 Semicolon-separated compound durations

Compound components may be separated by a
semicolon: `--vr-seconds=1 minute; 30 seconds`
is 90 seconds and `--vr-minutes=1m;30s` is 1.5
minutes, `10m;0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The semicolon sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled semicolon, a
semicolon glued inside a component, a
semicolon with no following component, and
semicolon mixed with comma, plus, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth); only
the duration flags convert — a semicolon
compound on `--vr-frames` stays not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0m;0s` keeps its named
zero error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1 minute; 30 seconds` exercised
locally.

8 new harness checks (stub 10669 / 0, SDK
10666 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.117 Ampersand-separated compound durations

Compound components may be separated by an
ampersand: `--vr-seconds=1 minute & 30 seconds`
is 90 seconds and `--vr-minutes=1m&30s` is 1.5
minutes, `10m&0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The ampersand sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled ampersand, an
ampersand glued inside a component, an
ampersand with no following component, and
ampersand mixed with comma, plus, semicolon,
or "and" stay not-a-count. All compound rules
stand (order, at most once, fraction on the
last component only, exact to a thousandth);
only the duration flags convert — an
ampersand compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m&0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute & 30 seconds` exercised
locally.

8 new harness checks (stub 10677 / 0, SDK
10674 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.118 Pipe-separated compound durations

Compound components may be separated by a
pipe: `--vr-seconds=1 minute | 30 seconds`
is 90 seconds and `--vr-minutes=1m|30s` is 1.5
minutes, `10m|0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The pipe sits between components only: after
a unit, before the next component's digits,
spaces/tabs allowed around it. A leading,
trailing, or doubled pipe, a pipe glued
inside a component, a pipe with no following
component, and pipe mixed with comma, plus,
semicolon, ampersand, or "and" stay
not-a-count. All compound rules stand (order,
at most once, fraction on the last component
only, exact to a thousandth); only the
duration flags convert — a pipe compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m|0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute | 30 seconds`
exercised locally.

8 new harness checks (stub 10685 / 0, SDK
10682 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.119 Hyphen-separated compound durations

Compound components may be separated by a
hyphen: `--vr-seconds=1 minute - 30 seconds`
is 90 seconds and `--vr-minutes=1m-30s` is 1.5
minutes, `10m-0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The hyphen sits between components only: after
a unit, before the next component's digits,
spaces/tabs allowed around it. A leading
hyphen stays the value's sign, never a
separator; a trailing or doubled hyphen, a
hyphen glued inside a component, a hyphen with
no following component, and hyphen mixed with
comma, plus, semicolon, ampersand, pipe, or
"and" stay not-a-count. All compound rules
stand (order, at most once, fraction on the
last component only, exact to a thousandth);
only the duration flags convert — a hyphen
compound on `--vr-frames` stays not-a-count.
Past the cap is the named over-cap error, never
an overflow; `0m-0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute - 30 seconds`
exercised locally.

8 new harness checks (stub 10693 / 0, SDK
10690 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.120 Slash-separated compound durations

Compound components may be separated by a
slash: `--vr-seconds=1 minute / 30 seconds`
is 90 seconds and `--vr-minutes=1m/30s` is 1.5
minutes, `10m/0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The slash sits between components only: after
a unit, before the next component's digits,
spaces/tabs allowed around it. A leading,
trailing, or doubled slash, a slash glued
inside a component, a slash with no following
component, and slash mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth); only
the duration flags convert — a slash compound
on `--vr-frames` stays not-a-count. A plain
ratio (`3/2`, M19.86) has no unit before its
slash and keeps its ratio meaning unchanged.
Past the cap is the named over-cap error, never
an overflow; `0m/0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute / 30 seconds`
exercised locally.

8 new harness checks (stub 10696 / 0, SDK
10698 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.121 Backslash-separated compound durations

Compound components may be separated by a
backslash: `--vr-seconds=1 minute \ 30 seconds`
is 90 seconds and `--vr-minutes=1m\30s` is 1.5
minutes, `10m\0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The backslash sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it; before
a digit it is literal under the Windows
quoting rules (M19.71), so it reaches the
value as typed. A leading, trailing, or
doubled backslash, a backslash glued inside a
component, a backslash with no following
component, and backslash mixed with comma,
plus, semicolon, ampersand, pipe, hyphen,
slash, or "and" stay not-a-count. All compound
rules stand (order, at most once, fraction on
the last component only, exact to a
thousandth); only the duration flags convert
— a backslash compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m\0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute \ 30 seconds`
exercised locally.

8 new harness checks (stub 10704 / 0, SDK
10706 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.122 Colon-separated compound durations

Compound components may be separated by a
colon: `--vr-seconds=1 minute : 30 seconds`
is 90 seconds and `--vr-minutes=1m:30s` is 1.5
minutes, `10m:0s` is either cap, likewise the
other flag forms and with plus/padding/unit.
The colon sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled colon, a colon
glued inside a component, a colon with no
following component, and colon mixed with
comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, or "and" stay
not-a-count. All compound rules stand (order,
at most once, fraction on the last component
only, exact to a thousandth); only the
duration flags convert — a colon compound on
`--vr-frames` stays not-a-count. A plain
clock duration (`1:30`, M19.88) has no unit
before its colon, so it keeps its clock
meaning unchanged. Past the cap is the named
over-cap error, never an overflow; `0m:0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute : 30 seconds`
exercised locally.

8 new harness checks (stub 10712 / 0, SDK
10714 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.123 Underscore-separated compound durations

Compound components may be separated by an
underscore: `--vr-seconds=1 minute _ 30
seconds` is 90 seconds and
`--vr-minutes=1m_30s` is 1.5 minutes,
`10m_0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
underscore sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled underscore,
an underscore glued inside a component, an
underscore with no following component, and
underscore mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, or "and" stay
not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth); only
the duration flags convert — an underscore
compound on `--vr-frames` stays
not-a-count. Underscore digit grouping in a
plain count (`54_000`, M19.76) has no unit
before its underscore, so it keeps its
grouping meaning unchanged, and a
misgrouped plain count (`6_0`) stays
not-a-count; a plain clock duration
(`1:30`, M19.88) is likewise unchanged. Past
the cap is the named over-cap error, never
an overflow; `0m_0s` keeps its named zero
error naming the value as typed. Usage text
names it. Console
`--vr-seconds=1 minute _ 30 seconds`
exercised locally.

8 new harness checks (stub 10720 / 0, SDK
10722 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.124 Tilde-separated compound durations

Compound components may be separated by a
tilde: `--vr-seconds=1 minute ~ 30
seconds` is 90 seconds and
`--vr-minutes=1m~30s` is 1.5 minutes,
`10m~0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
tilde sits between components only: after a
unit, before the next component's digits,
spaces/tabs allowed around it. A leading,
trailing, or doubled tilde, a tilde glued
inside a component, a tilde with no
following component, and tilde mixed with
comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon,
underscore, or "and" stay not-a-count. All
compound rules stand (order, at most once,
fraction on the last component only, exact
to a thousandth); only the duration flags
convert — a tilde compound on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow; `0m~0s` keeps its named zero
error naming the value as typed. Usage text
names it. Console
`--vr-seconds=1 minute ~ 30 seconds`
exercised locally.

8 new harness checks (stub 10728 / 0, SDK
10730 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.125 Caret-separated compound durations

Compound components may be separated by a
caret: `--vr-seconds=1 minute ^ 30
seconds` is 90 seconds and
`--vr-minutes=1m^30s` is 1.5 minutes,
`10m^0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
caret sits between components only: after a
unit, before the next component's digits,
spaces/tabs allowed around it. A leading,
trailing, or doubled caret, a caret glued
inside a component, a caret with no
following component, and caret mixed with
comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon,
underscore, tilde, or "and" stay
not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — a caret
compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m^0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute ^ 30 seconds`
exercised locally.

8 new harness checks (stub 10736 / 0, SDK
10738 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.126 Asterisk-separated compound durations

Compound components may be separated by an
asterisk: `--vr-seconds=1 minute * 30
seconds` is 90 seconds and
`--vr-minutes=1m*30s` is 1.5 minutes,
`10m*0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
asterisk sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled asterisk, an
asterisk glued inside a component, an
asterisk with no following component, and
asterisk mixed with comma, plus, semicolon,
ampersand, pipe, hyphen, slash, backslash,
colon, underscore, tilde, caret, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — an
asterisk compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m*0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute * 30 seconds`
exercised locally.

8 new harness checks (stub 10744 / 0, SDK
10746 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.127 Percent-separated compound durations

Compound components may be separated by a
percent sign: `--vr-seconds=1 minute % 30
seconds` is 90 seconds and
`--vr-minutes=1m%30s` is 1.5 minutes,
`10m%0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
percent sign sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled percent sign, a
percent sign glued inside a component, a
percent sign with no following component, and
percent sign mixed with comma, plus, semicolon,
ampersand, pipe, hyphen, slash, backslash,
colon, underscore, tilde, caret,
asterisk, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — a
percent compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m%0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute % 30 seconds`
exercised locally.

8 new harness checks (stub 10752 / 0, SDK
10754 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.128 Hash-separated compound durations

Compound components may be separated by a
hash sign: `--vr-seconds=1 minute # 30
seconds` is 90 seconds and
`--vr-minutes=1m#30s` is 1.5 minutes,
`10m#0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
hash sign sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled hash sign, a
hash sign glued inside a component, a
hash sign with no following component, and
hash sign mixed with comma, plus, semicolon,
ampersand, pipe, hyphen, slash, backslash,
colon, underscore, tilde, caret,
asterisk, percent, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — a
hash compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m#0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute # 30 seconds`
exercised locally.

8 new harness checks (stub 10760 / 0, SDK
10762 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.129 At-sign-separated compound durations

Compound components may be separated by an
at sign: `--vr-seconds=1 minute @ 30
seconds` is 90 seconds and
`--vr-minutes=1m@30s` is 1.5 minutes,
`10m@0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
at sign sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled at sign, an
at sign glued inside a component, an
at sign with no following component, and
at sign mixed with comma, plus, semicolon,
ampersand, pipe, hyphen, slash, backslash,
colon, underscore, tilde, caret,
asterisk, percent, hash, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — an
at-sign compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m@0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute @ 30 seconds`
exercised locally.

8 new harness checks (stub 10768 / 0, SDK
10770 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.130 Exclamation-separated compound durations

Compound components may be separated by an
exclamation mark: `--vr-seconds=1 minute !
30 seconds` is 90 seconds and
`--vr-minutes=1m!30s` is 1.5 minutes,
`10m!0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
exclamation mark sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
exclamation mark, one glued inside a
component, one with no following component,
and exclamation mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — an
exclamation compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m!0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute ! 30 seconds`
exercised locally.

8 new harness checks (stub 10776 / 0, SDK
10778 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.131 Question-separated compound durations

Compound components may be separated by a
question mark: `--vr-seconds=1 minute ?
30 seconds` is 90 seconds and
`--vr-minutes=1m?30s` is 1.5 minutes,
`10m?0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
question mark sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
question mark, one glued inside a
component, one with no following component,
and question mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign,
exclamation mark, or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — a
question compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m?0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute ? 30 seconds`
exercised locally.

8 new harness checks (stub 10784 / 0, SDK
10786 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.132 Dollar-sign-separated compound durations

Compound components may be separated by a
dollar sign: `--vr-seconds=1 minute $
30 seconds` is 90 seconds and
`--vr-minutes=1m$30s` is 1.5 minutes,
`10m$0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
dollar sign sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
dollar sign, one glued inside a
component, one with no following component,
and dollar-sign mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign,
exclamation mark, question mark,
or "and"
stay not-a-count. All compound rules stand
(order, at most once, fraction on the last
component only, exact to a thousandth);
only the duration flags convert — a
dollar-sign compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m$0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute $ 30 seconds`
exercised locally.

8 new harness checks (stub 10792 / 0, SDK
10794 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.133 Equals-sign-separated compound durations

Compound components may be separated by an
equals sign: `--vr-seconds=1 minute =
30 seconds` is 90 seconds and
`--vr-minutes=1m=30s` is 1.5 minutes,
`10m=0s` is either cap, likewise the other
flag forms and with plus/padding/unit. Only
an equals sign inside the value counts: the
flag's own "=" is split off at the first
"=" before this parse. The equals sign sits
between components only: after a unit,
before the next component's digits,
spaces/tabs allowed around it. A leading,
trailing, or doubled equals sign, one glued
inside a component, one with no following
component, and equals-sign mixed with comma,
plus, semicolon, ampersand, pipe, hyphen,
slash, backslash, colon, underscore, tilde,
caret, asterisk, percent, hash, at sign,
exclamation mark, question mark, dollar
sign, or "and" stay not-a-count. All
compound rules stand (order, at most once,
fraction on the last component only, exact
to a thousandth); only the duration flags
convert — an equals-sign compound on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow; `0m=0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console
`--vr-seconds=1 minute = 30 seconds`
exercised locally.

8 new harness checks (stub 10800 / 0, SDK
10802 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.134 Less-than-sign-separated compound durations

Compound components may be separated by a
less-than sign: `--vr-seconds=1 minute <
30 seconds` is 90 seconds and
`--vr-minutes=1m<30s` is 1.5 minutes,
`10m<0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
less-than sign sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
less-than sign, one glued inside a
component, one with no following
component, and less-than-sign mixed with
comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon,
underscore, tilde, caret, asterisk,
percent, hash, at sign, exclamation mark,
question mark, dollar sign, equals sign,
or "and" stay not-a-count. All compound
rules stand (order, at most once, fraction
on the last component only, exact to a
thousandth); only the duration flags
convert — a less-than-sign compound on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow; `0m<0s` keeps its named zero
error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1 minute < 30 seconds`
exercised locally.

8 new harness checks (stub 10808 / 0, SDK
10810 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.135 Greater-than-sign-separated compound durations

Compound components may be separated by a
greater-than sign: `--vr-seconds=1 minute >
30 seconds` is 90 seconds and
`--vr-minutes=1m>30s` is 1.5 minutes,
`10m>0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
greater-than sign sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
greater-than sign, one glued inside a
component, one with no following
component, and greater-than-sign mixed with
comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon,
underscore, tilde, caret, asterisk,
percent, hash, at sign, exclamation mark,
question mark, dollar sign, equals sign,
less-than sign, or "and" stay
not-a-count. All compound rules stand (order, at most once, fraction
on the last component only, exact to a
thousandth); only the duration flags
convert — a greater-than-sign compound on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow; `0m>0s` keeps its named zero
error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1 minute > 30 seconds`
exercised locally.

8 new harness checks (stub 10816 / 0, SDK
10818 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.136 Backtick-separated compound durations

Compound components may be separated by a
backtick: `` `--vr-seconds=1 minute ` 30
seconds` `` is 90 seconds and
`` `--vr-minutes=1m`30s` `` is 1.5 minutes,
`` `10m`0s` `` is either cap, likewise the
other flag forms and with plus/padding/unit.
The backtick sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled backtick, one
glued inside a component, one with no
following component, and backtick mixed with
comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon, underscore,
tilde, caret, asterisk, percent, hash, at
sign, exclamation mark, question mark,
dollar sign, equals sign, less-than sign,
greater-than sign, or "and" stay
not-a-count. All compound rules stand (order, at most once, fraction
on the last component only, exact to a
thousandth); only the duration flags
convert — a backtick compound on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow; `` `0m`0s` `` keeps its named zero
error naming the value as typed. Usage text
names it. Console
`` `--vr-seconds=1 minute ` 30 seconds` ``
exercised locally.

8 new harness checks (stub 10824 / 0, SDK
10826 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.137 Single-quote-separated compound durations

Compound components may be separated by a
single quote: `--vr-seconds=1 minute ' 30
seconds` is 90 seconds and
`--vr-minutes=1m'30s` is 1.5 minutes,
`10m'0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
single quote sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled single quote,
one glued inside a component, one with no
following component, and single quote mixed
with comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon, underscore,
tilde, caret, asterisk, percent, hash, at
sign, exclamation mark, question mark, dollar
sign, equals sign, less-than sign,
greater-than sign, backtick, single
quote, or "and" stay
not-a-count. All compound rules stand (order,
at most once, fraction on the last component
only, exact to a thousandth); only the
duration flags convert — a single-quote
compound on `--vr-frames` stays not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0m'0s` keeps its named
zero error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1 minute ' 30 seconds`
exercised locally.

8 new harness checks (stub 10832 / 0, SDK
10834 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.138 Double-quote-separated compound durations

Compound components may be separated by a
double quote: `--vr-seconds=1 minute " 30
seconds` is 90 seconds and
`--vr-minutes=1m"30s` is 1.5 minutes,
`10m"0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
double quote sits between components only:
after a unit, before the next component's
digits, spaces/tabs allowed around it. A
leading, trailing, or doubled double quote,
one glued inside a component, one with no
following component, and double quote mixed
with comma, plus, semicolon, ampersand, pipe,
hyphen, slash, backslash, colon, underscore,
tilde, caret, asterisk, percent, hash, at
sign, exclamation mark, question mark, dollar
sign, equals sign, less-than sign,
greater-than sign, backtick, or "and" stay
not-a-count. All compound rules stand (order,
at most once, fraction on the last component
only, exact to a thousandth); only the
duration flags convert — a double-quote
compound on `--vr-frames` stays not-a-count.
Past the cap is the named over-cap error,
never an overflow; `0m"0s` keeps its named
zero error naming the value as typed. Usage
text names it. Console
`--vr-seconds=1 minute " 30 seconds`
exercised locally.

8 new harness checks (stub 10840 / 0, SDK
10842 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.139 Open-parenthesis-separated compound durations

Compound components may be separated by an
open parenthesis: `--vr-seconds=1 minute ( 30
seconds` is 90 seconds and
`--vr-minutes=1m(30s` is 1.5 minutes,
`10m(0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
open parenthesis sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
open parenthesis, one glued inside a
component, one with no following component,
and open parenthesis mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, or
"and" stay not-a-count. All compound rules
stand (order, at most once, fraction on the
last component only, exact to a thousandth);
only the duration flags convert — an
open-paren compound on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow; `0m(0s`
keeps its named zero error naming the value
as typed. Usage text names it. Console
`--vr-seconds=1 minute ( 30 seconds`
exercised locally.

8 new harness checks (stub 10848 / 0, SDK
10850 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.140 Close-parenthesis-separated compound durations

Compound components may be separated by a
close parenthesis: `--vr-seconds=1 minute ) 30
seconds` is 90 seconds and
`--vr-minutes=1m)30s` is 1.5 minutes,
`10m)0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
close parenthesis sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
close parenthesis, one glued inside a
component, one with no following component,
and close parenthesis mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, open
parenthesis, or "and" stay not-a-count.
All compound rules stand (order, at most
once, fraction on the last component only,
exact to a thousandth); only the duration
flags convert — a close-paren compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m)0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute ) 30 seconds`
exercised locally.

8 new harness checks (stub 10856 / 0, SDK
10858 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.141 Open-bracket-separated compound durations

Compound components may be separated by an
open bracket: `--vr-seconds=1 minute [ 30
seconds` is 90 seconds and
`--vr-minutes=1m[30s` is 1.5 minutes,
`10m[0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
open bracket sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
open bracket, one glued inside a
component, one with no following component,
and open bracket mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, open
parenthesis, close parenthesis, or "and"
stay not-a-count.
All compound rules stand (order, at most
once, fraction on the last component only,
exact to a thousandth); only the duration
flags convert — an open-bracket compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m[0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute [ 30 seconds`
exercised locally.

8 new harness checks (stub 10864 / 0, SDK
10866 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.142 Close-bracket-separated compound durations

Compound components may be separated by a
close bracket: `--vr-seconds=1 minute ] 30
seconds` is 90 seconds and
`--vr-minutes=1m]30s` is 1.5 minutes,
`10m]0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
close bracket sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
close bracket, one glued inside a
component, one with no following component,
and close bracket mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, open
parenthesis, close parenthesis, open
bracket, or "and"
stay not-a-count.
All compound rules stand (order, at most
once, fraction on the last component only,
exact to a thousandth); only the duration
flags convert — a close-bracket compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m]0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute ] 30 seconds`
exercised locally.

8 new harness checks (stub 10872 / 0, SDK
10874 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.143 Open-brace-separated compound durations

Compound components may be separated by an
open brace: `--vr-seconds=1 minute { 30
seconds` is 90 seconds and
`--vr-minutes=1m{30s` is 1.5 minutes,
`10m{0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
open brace sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
open brace, one glued inside a
component, one with no following component,
and open brace mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, open
parenthesis, close parenthesis, open
bracket, close
bracket, or "and"
stay not-a-count.
All compound rules stand (order, at most
once, fraction on the last component only,
exact to a thousandth); only the duration
flags convert — an open-brace compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m{0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute { 30 seconds`
exercised locally.

8 new harness checks (stub 10880 / 0, SDK
10882 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.144 Close-brace-separated compound durations

Compound components may be separated by a
close brace: `--vr-seconds=1 minute } 30
seconds` is 90 seconds and
`--vr-minutes=1m}30s` is 1.5 minutes,
`10m}0s` is either cap, likewise the other
flag forms and with plus/padding/unit. The
close brace sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it. A leading, trailing, or doubled
close brace, one glued inside a
component, one with no following component,
and close brace mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, open
parenthesis, close parenthesis, open
bracket, close bracket, open brace, or
"and" stay not-a-count.
All compound rules stand (order, at most
once, fraction on the last component only,
exact to a thousandth); only the duration
flags convert — a close-brace compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m}0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute } 30 seconds`
exercised locally.

8 new harness checks (stub 10888 / 0, SDK
10890 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.145 Period-separated compound durations

Compound components may be separated by a
period: `--vr-seconds=1 minute . 30
seconds` is 90 seconds and
`--vr-minutes=1m.30s` is 1.5 minutes,
`10m.0s` is either cap, likewise the other
flag forms and with plus/padding/unit,
completing the ASCII punctuation
separators. The
period sits between components
only: after a unit, before the next
component's digits, spaces/tabs allowed
around it — never a decimal point, which
stays inside a component's number. A
leading, trailing, or doubled
period, one glued inside a
component, one with no following component,
and period mixed with comma, plus,
semicolon, ampersand, pipe, hyphen, slash,
backslash, colon, underscore, tilde, caret,
asterisk, percent, hash, at sign, exclamation
mark, question mark, dollar sign, equals
sign, less-than sign, greater-than sign,
backtick, single quote, double quote, open
parenthesis, close parenthesis, open
bracket, close bracket, open brace, close
brace, or
"and" stay not-a-count.
All compound rules stand (order, at most
once, fraction on the last component only,
exact to a thousandth); only the duration
flags convert — a period compound on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow; `0m.0s` keeps its named zero error
naming the value as typed. Usage text names
it. Console `--vr-seconds=1 minute . 30 seconds`
exercised locally.

8 new harness checks (stub 10896 / 0, SDK
10898 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.146 Article-as-one durations

A duration component may use the article
"a" or "an" (case-insensitive, either
article before any unit) as the number
one: `--vr-minutes=a minute` is 1 minute,
`--vr-seconds=a minute` is 60 seconds,
`a minute and 30 seconds` and
`a minute 30 seconds` are 90 seconds,
`1 minute and a second` is 61, likewise
the other flag forms and with
padding/unit. The article stands where a
component's digits would, spaces/tabs
between it and its unit. An article with
no unit (`a`, `an`), one glued to its
unit (`aminute`), a doubled article
(`a a minute`), one after a number
(`1 a minute`), a fraction with it
(`a.5 minute`), one before digits
(`a 30 seconds`), a leading plus before
it (`+a minute`), and `half a minute`
stay not-a-count. All compound rules
stand (order, at most once, exact to a
thousandth); only the duration flags
convert — an article form on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow (`an hour` on either duration
flag). Usage text names it. Console
`--vr-seconds=a minute and 30 seconds`
exercised locally.

8 new harness checks (stub 10904 / 0, SDK
10906 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.147 Spelled-out number durations

A duration component may spell its number
as a word, "one" through "twelve"
(case-insensitive), beside the M19.146
article form: `--vr-seconds=one minute
and ten seconds` is 70 seconds,
`--vr-minutes=two minutes` is 2 minutes,
`ten minutes` is either cap, likewise the
other flag forms and with padding/unit.
The word stands where a component's
digits would, spaces/tabs between it and
its unit. A word with no unit (`one`),
one glued to its unit (`oneminute`), a
doubled word (`one one minute`), one
after a number (`1 one minute`), a
fraction with it (`one.5 minute`), one
before digits (`one 30 seconds`), a
leading plus before it (`+one minute`),
words past twelve or for zero (`thirteen
minutes`, `twenty seconds`, `zero
minutes`), and `half a minute` stay
not-a-count. All compound rules stand
(order, at most once, exact to a
thousandth); only the duration flags
convert — a word form on `--vr-frames`
stays not-a-count. Past the cap is the
named over-cap error, never an overflow
(`eleven minutes`, `one hour`). Usage
text names it. Console
`--vr-seconds=one minute and ten seconds`
exercised locally.

8 new harness checks (stub 10912 / 0, SDK
10914 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.148 Teen word number durations

A duration component may spell its number
as a teen word, "thirteen" through
"nineteen" (case-insensitive), extending
M19.147: `--vr-seconds=one minute and
thirteen seconds` is 73 seconds,
`nineteen seconds` is 19 seconds,
`ten minutes` is either cap, likewise the
other flag forms and with padding/unit.
The word stands where a component's
digits would, spaces/tabs between it and
its unit. A word with no unit
(`thirteen`), one glued to its unit
(`thirteenminutes`), a doubled word
(`thirteen thirteen seconds`), one after
a number (`1 thirteen seconds`), a
fraction with it (`thirteen.5 seconds`),
one before digits (`thirteen 30
seconds`), a leading plus before it
(`+thirteen seconds`), words past
nineteen or for zero (`twenty seconds`,
`zero minutes`), and `half a minute` stay
not-a-count. All compound rules stand
(order, at most once, exact to a
thousandth); only the duration flags
convert — a teen form on `--vr-frames`
stays not-a-count. Past the cap is the
named over-cap error, never an overflow
(`thirteen minutes`). Usage text names
it. Console
`--vr-seconds=one minute and thirteen seconds`
exercised locally.

8 new harness checks (stub 10920 / 0, SDK
10922 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.149 Tens word number durations

A duration component may spell its number
as a tens word, "twenty" through "ninety"
in tens (case-insensitive), extending
M19.148: `--vr-seconds=one minute and
thirty seconds` is 90 seconds,
`ninety seconds` is 90 seconds,
`ten minutes` is either cap, likewise the
other flag forms and with padding/unit.
The word stands where a component's
digits would, spaces/tabs between it and
its unit. A word with no unit (`thirty`),
one glued to its unit (`thirtyminutes`),
a doubled word (`thirty thirty seconds`),
one after a number (`1 thirty seconds`),
a fraction with it (`thirty.5 seconds`),
one before digits (`thirty 30 seconds`),
a leading plus before it (`+thirty
seconds`), a tens word joined to a ones
word (`twenty-one seconds`, `twenty one
seconds`), words past ninety or for zero
(`hundred seconds`, `zero minutes`), and
`half a minute` stay not-a-count. All
compound rules stand (order, at most
once, exact to a thousandth); only the
duration flags convert — a tens form on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow (`twenty minutes`). Usage text
names it. Console
`--vr-seconds=one minute and thirty seconds`
exercised locally.

8 new harness checks (stub 10928 / 0, SDK
10930 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.150 Tens-ones word number durations

A duration component may spell its number
as a tens word joined to a ones word,
"twenty-one" through "ninety-nine" (one
hyphen or spaces/tabs between them,
case-insensitive), extending M19.149:
`--vr-seconds=one minute and thirty-one
seconds` is 91 seconds, `ninety-nine
seconds` is 99 seconds, `ten minutes` is
either cap, likewise the other flag forms
and with padding/unit. The word stands
where a component's digits would,
spaces/tabs between it and its unit. A
word with no unit (`twenty-one`), one
glued to its unit or itself (`twentyone
seconds`), a doubled word, one after a
number, a fraction with it (`twenty-one.5
seconds`), one before digits, a leading
plus before it, a tens word joined to
zero/ten/a teen word (`twenty-zero
seconds`, `twenty-ten seconds`,
`twenty-thirteen seconds`), a doubled or
spaced hyphen (`twenty--one seconds`,
`twenty- one seconds`, `twenty -one
seconds`), a second ones word
(`twenty-one-two seconds`), words past
ninety-nine or for zero (`hundred
seconds`, `zero minutes`), and `half a
minute` stay not-a-count. All compound
rules stand (order, at most once, exact
to a thousandth); only the duration
flags convert — a tens-ones form on
`--vr-frames` stays not-a-count. Past the
cap is the named over-cap error, never an
overflow (`twenty-one minutes`). Usage
text names it. Console
`--vr-seconds=one minute and thirty-one
seconds` exercised locally.

8 new harness checks (stub 10936 / 0, SDK
10938 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.151 Hundred word number durations

A duration component may spell its number
with a hundred word, "one hundred" through
"nine hundred ninety-nine" (a ones word or
the article joined to "hundred" by one
hyphen or spaces/tabs, then an optional
remainder "one" through "ninety-nine"
after spaces/tabs, with or without "and";
case-insensitive), extending M19.150:
`--vr-seconds=one hundred and five
seconds` is 105 seconds, `a hundred
seconds` is 100 seconds, `six hundred
seconds` is either cap, likewise the other
flag forms and with padding/unit. The word
stands where a component's digits would,
spaces/tabs between it and its unit. A
word with no unit (`one hundred`), one
glued to its unit or itself (`onehundred
seconds`), a doubled word, one after a
number, a fraction with it (`one
hundred.5 seconds`), one before digits, a
leading plus before it, a bare or
mis-multiplied hundred (`hundred
seconds`, `zero hundred seconds`, `ten
hundred seconds`), a hundred with a zero
or missing remainder (`one hundred zero
seconds`, `one hundred and seconds`), a
doubled or spaced hyphen (`one--hundred
seconds`, `one- hundred seconds`), a
hyphen before the remainder (`one
hundred-five seconds`), and words past
nine hundred ninety-nine or for zero (`one
thousand seconds`, `zero minutes`) stay
not-a-count. All compound rules stand
(order, at most once, exact to a
thousandth); only the duration flags
convert — a hundred form on `--vr-frames`
stays not-a-count. Past the cap is the
named over-cap error, never an overflow
(`six hundred one seconds`). Usage text
names it. Console `--vr-seconds=one
hundred and five seconds` exercised
locally.

8 new harness checks (stub 10944 / 0, SDK
10946 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.152 Thousand word number durations

A duration component may spell its number
with a thousand word, "one thousand" through
"nine hundred ninety-nine thousand nine
hundred ninety-nine" (a multiplier "one"
through "nine hundred ninety-nine" or the
article joined to "thousand" by one hyphen
or spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine"
after spaces/tabs, with or without "and";
case-insensitive), extending M19.151:
`--vr-seconds=ninety thousand milliseconds`
is 90 seconds, `a thousand milliseconds` is
1 second, `six hundred thousand
milliseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one thousand`), one
glued to its unit or itself (`onethousand
milliseconds`), a doubled word, one after a
number, a fraction with it (`one thousand.5
milliseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
thousand (`thousand milliseconds`, `zero
thousand milliseconds`, `ten hundred
thousand milliseconds`), a thousand with a
zero, bare-hundred, article, or missing
remainder (`one thousand zero milliseconds`,
`one thousand hundred milliseconds`, `one
thousand a hundred milliseconds`, `one
thousand and milliseconds`), a doubled or
spaced hyphen (`one--thousand milliseconds`,
`one- thousand milliseconds`), a hyphen
before the remainder (`one thousand-five
hundred milliseconds`), and words past nine
hundred ninety-nine thousand nine hundred
ninety-nine or for zero (`one million
milliseconds`, `zero minutes`) stay
not-a-count. All compound rules stand
(order, at most once, exact to a
thousandth); only the duration flags convert
— a thousand form on `--vr-frames` stays
not-a-count. Past the cap is the named
over-cap error, never an overflow (`six
hundred one thousand milliseconds`, `one
thousand seconds`). Usage text names it.
Console `--vr-seconds=ninety thousand
milliseconds` exercised locally.

8 new harness checks (stub 10952 / 0, SDK
10954 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.153 Million word number durations

A duration component may spell its number
with a million word, "one million" through
"nine hundred ninety-nine million nine
hundred ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "million" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.152:
`--vr-seconds=ninety million microseconds`
is 90 seconds, `a million microseconds` is
1 second, `six hundred million
microseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one million`), one
glued to its unit or itself (`onemillion
microseconds`), a doubled word, one after a
number, a fraction with it (`one million.5
microseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
million (`million microseconds`, `ten
hundred million microseconds`), a million
with a zero, bare-hundred, article, or
missing remainder (`one million zero
microseconds`, `one million hundred
microseconds`, `one million a thousand
microseconds`, `one million and
microseconds`), a doubled or spaced hyphen
(`one--million microseconds`, `one- million
microseconds`), a hyphen before the
remainder (`one million-five hundred
thousand microseconds`), and words past nine
hundred ninety-nine million nine hundred
ninety-nine thousand nine hundred ninety-nine
or for zero (`one billion microseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a million form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one million
microseconds`, `one million milliseconds`).
Usage text names it. Console
`--vr-seconds=ninety million microseconds`
exercised locally.

8 new harness checks (stub 10960 / 0, SDK
10962 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.154 Billion word number durations

A duration component may spell its number
with a billion word, "one billion" through
"nine hundred ninety-nine billion nine
hundred ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "billion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.153:
`--vr-seconds=ninety billion nanoseconds`
is 90 seconds, `a billion nanoseconds` is
1 second, `six hundred billion
nanoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one billion`), one
glued to its unit or itself (`onebillion
nanoseconds`), a doubled word, one after a
number, a fraction with it (`one billion.5
nanoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
billion (`billion nanoseconds`, `ten
hundred billion nanoseconds`), a billion
with a zero, bare-hundred, article, or
missing remainder (`one billion zero
nanoseconds`, `one billion hundred
nanoseconds`, `one billion a million
nanoseconds`, `one billion and
nanoseconds`), a doubled or spaced hyphen
(`one--billion nanoseconds`, `one- billion
nanoseconds`), a hyphen before the
remainder (`one billion-five hundred
million nanoseconds`), and words past nine
hundred ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one trillion nanoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a billion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one billion
nanoseconds`, `one billion microseconds`).
Usage text names it. Console
`--vr-seconds=ninety billion nanoseconds`
exercised locally.

8 new harness checks (stub 10968 / 0, SDK
10970 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.


### M19.155 Trillion word number durations

A duration component may spell its number
with a trillion word, "one trillion" through
"nine hundred ninety-nine trillion nine
hundred ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "trillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.154:
`--vr-seconds=ninety trillion picoseconds`
is 90 seconds, `a trillion picoseconds` is
1 second, `six hundred trillion
picoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one trillion`), one
glued to its unit or itself (`onetrillion
picoseconds`), a doubled word, one after a
number, a fraction with it (`one trillion.5
picoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
trillion (`trillion picoseconds`, `ten
hundred trillion picoseconds`), a trillion
with a zero, bare-hundred, article, or
missing remainder (`one trillion zero
picoseconds`, `one trillion hundred
picoseconds`, `one trillion a billion
picoseconds`, `one trillion and
picoseconds`), a doubled or spaced hyphen
(`one--trillion picoseconds`, `one- trillion
picoseconds`), a hyphen before the
remainder (`one trillion-five hundred
billion picoseconds`), and words past nine
hundred ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one quadrillion picoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a trillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one trillion
picoseconds`, `one trillion nanoseconds`).
Usage text names it. Console
`--vr-seconds=ninety trillion picoseconds`
exercised locally.

8 new harness checks (stub 10976 / 0, SDK
10978 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.156 Quadrillion word number durations

A duration component may spell its number
with a quadrillion word, "one quadrillion" through
"nine hundred ninety-nine quadrillion nine
hundred ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "quadrillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.155:
`--vr-seconds=ninety quadrillion femtoseconds`
is 90 seconds, `a quadrillion femtoseconds` is
1 second, `six hundred quadrillion
femtoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one quadrillion`), one
glued to its unit or itself (`onequadrillion
femtoseconds`), a doubled word, one after a
number, a fraction with it (`one quadrillion.5
femtoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
quadrillion (`quadrillion femtoseconds`, `ten
hundred quadrillion femtoseconds`), a quadrillion
with a zero, bare-hundred, article, or
missing remainder (`one quadrillion zero
femtoseconds`, `one quadrillion hundred
femtoseconds`, `one quadrillion a trillion
femtoseconds`, `one quadrillion and
femtoseconds`), a doubled or spaced hyphen
(`one--quadrillion femtoseconds`, `one- quadrillion
femtoseconds`), a hyphen before the
remainder (`one quadrillion-five hundred
trillion femtoseconds`), and words past nine
hundred ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one quintillion femtoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a quadrillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one quadrillion
femtoseconds`, `one quadrillion picoseconds`).
Usage text names it. Console
`--vr-seconds=ninety quadrillion femtoseconds`
exercised locally.

8 new harness checks (stub 10984 / 0, SDK
10986 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.157 Quintillion word number durations

A duration component may spell its number
with a quintillion word, "one quintillion" through
"nine hundred ninety-nine quintillion nine
hundred ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "quintillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.156:
`--vr-seconds=ninety quintillion attoseconds`
is 90 seconds, `a quintillion attoseconds` is
1 second, `six hundred quintillion
attoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one quintillion`), one
glued to its unit or itself (`onequintillion
attoseconds`), a doubled word, one after a
number, a fraction with it (`one quintillion.5
attoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
quintillion (`quintillion attoseconds`, `ten
hundred quintillion attoseconds`), a quintillion
with a zero, bare-hundred, article, or
missing remainder (`one quintillion zero
attoseconds`, `one quintillion hundred
attoseconds`, `one quintillion a quadrillion
attoseconds`, `one quintillion and
attoseconds`), a doubled or spaced hyphen
(`one--quintillion attoseconds`, `one- quintillion
attoseconds`), a hyphen before the
remainder (`one quintillion-five hundred
quadrillion attoseconds`), and words past nine
hundred ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one sextillion attoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a quintillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one quintillion
attoseconds`, `one quintillion femtoseconds`).
A quintillion value overflows uint64_t,
so it is carried as an exact digit
string; a remainder breaking
whole-millisecond exactness (`one
quintillion one attoseconds`, `one
quintillion one femtoseconds`) stays
not-a-count, never saturating into
over-cap. Usage text names it. Console
`--vr-seconds=ninety quintillion attoseconds`
exercised locally.

8 new harness checks (stub 10992 / 0, SDK
10994 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.158 Sextillion word number durations

A duration component may spell its number
with a sextillion word, "one sextillion" through
"nine hundred ninety-nine sextillion nine
hundred ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "sextillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.157:
`--vr-seconds=ninety sextillion zeptoseconds`
is 90 seconds, `a sextillion zeptoseconds` is
1 second, `six hundred sextillion
zeptoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one sextillion`), one
glued to its unit or itself (`onesextillion
zeptoseconds`), a doubled word, one after a
number, a fraction with it (`one sextillion.5
zeptoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
sextillion (`sextillion zeptoseconds`, `ten
hundred sextillion zeptoseconds`), a sextillion
with a zero, bare-hundred, article, or
missing remainder (`one sextillion zero
zeptoseconds`, `one sextillion hundred
zeptoseconds`, `one sextillion a quintillion
zeptoseconds`, `one sextillion and
zeptoseconds`), a doubled or spaced hyphen
(`one--sextillion zeptoseconds`, `one- sextillion
zeptoseconds`), a hyphen before the
remainder (`one sextillion-five hundred
quintillion zeptoseconds`), and words past nine
hundred ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one septillion zeptoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a sextillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one sextillion
zeptoseconds`, `one sextillion attoseconds`).
A sextillion value overflows uint64_t,
so it is carried as an exact digit
string; a remainder breaking
whole-millisecond exactness (`one
sextillion one zeptoseconds`, `one
sextillion one attoseconds`) stays
not-a-count, never saturating into
over-cap. Usage text names it. Console
`--vr-seconds=ninety sextillion zeptoseconds`
exercised locally.

8 new harness checks (stub 11000 / 0, SDK
11002 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.159 Septillion word number durations

A duration component may spell its number
with a septillion word, "one septillion" through
"nine hundred ninety-nine septillion nine
hundred ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "septillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.158:
`--vr-seconds=ninety septillion yoctoseconds`
is 90 seconds, `a septillion yoctoseconds` is
1 second, `six hundred septillion
yoctoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one septillion`), one
glued to its unit or itself (`oneseptillion
yoctoseconds`), a doubled word, one after a
number, a fraction with it (`one septillion.5
yoctoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
septillion (`septillion yoctoseconds`, `ten
hundred septillion yoctoseconds`), a septillion
with a zero, bare-hundred, article, or
missing remainder (`one septillion zero
yoctoseconds`, `one septillion hundred
yoctoseconds`, `one septillion a sextillion
yoctoseconds`, `one septillion and
yoctoseconds`), a doubled or spaced hyphen
(`one--septillion yoctoseconds`, `one- septillion
yoctoseconds`), a hyphen before the
remainder (`one septillion-five hundred
sextillion yoctoseconds`), and words past nine
hundred ninety-nine septillion nine hundred
ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one octillion yoctoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a septillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one septillion
yoctoseconds`, `one septillion zeptoseconds`).
A septillion value overflows uint64_t,
so it is carried as an exact digit
string; a remainder breaking
whole-millisecond exactness (`one
septillion one yoctoseconds`, `one
septillion one zeptoseconds`) stays
not-a-count, never saturating into
over-cap. Usage text names it. Console
`--vr-seconds=ninety septillion yoctoseconds`
exercised locally.

8 new harness checks (stub 11008 / 0, SDK
11010 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.160 Octillion word number durations

A duration component may spell its number
with an octillion word, "one octillion" through
"nine hundred ninety-nine octillion nine
hundred ninety-nine septillion nine hundred
ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "octillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.159:
`--vr-seconds=ninety octillion rontoseconds`
is 90 seconds, `a octillion rontoseconds` is
1 second, `six hundred octillion
rontoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one octillion`), one
glued to its unit or itself (`oneoctillion
rontoseconds`), a doubled word, one after a
number, a fraction with it (`one octillion.5
rontoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
octillion (`octillion rontoseconds`, `ten
hundred octillion rontoseconds`), an octillion
with a zero, bare-hundred, article, or
missing remainder (`one octillion zero
rontoseconds`, `one octillion hundred
rontoseconds`, `one octillion a septillion
rontoseconds`, `one octillion and
rontoseconds`), a doubled or spaced hyphen
(`one--octillion rontoseconds`, `one- octillion
rontoseconds`), a hyphen before the
remainder (`one octillion-five hundred
septillion rontoseconds`), and words past nine
hundred ninety-nine octillion nine hundred
ninety-nine septillion nine hundred
ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one nonillion rontoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — an octillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one octillion
rontoseconds`, `one octillion yoctoseconds`).
An octillion value overflows uint64_t,
so it is carried as an exact digit
string; a remainder breaking
whole-millisecond exactness (`one
octillion one rontoseconds`, `one
octillion one yoctoseconds`) stays
not-a-count, never saturating into
over-cap. Usage text names it. Console
`--vr-seconds=ninety octillion rontoseconds`
exercised locally.

8 new harness checks (stub 11016 / 0, SDK
11018 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.161 Nonillion word number durations

A duration component may spell its number
with a nonillion word, "one nonillion" through
"nine hundred ninety-nine nonillion nine
hundred ninety-nine octillion nine hundred
ninety-nine septillion nine hundred
ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine" (a multiplier "one" through
"nine hundred ninety-nine" or the article
joined to "nonillion" by one hyphen or
spaces/tabs, then an optional remainder
"one" through "nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine" after
spaces/tabs, with or without "and";
case-insensitive), extending M19.160:
`--vr-seconds=ninety nonillion quectoseconds`
is 90 seconds, `a nonillion quectoseconds` is
1 second, `six hundred nonillion
quectoseconds` is either cap, likewise the
other flag forms and with padding/unit. The
word stands where a component's digits
would, spaces/tabs between it and its unit.
A word with no unit (`one nonillion`), one
glued to its unit or itself (`onenonillion
quectoseconds`), a doubled word, one after a
number, a fraction with it (`one nonillion.5
quectoseconds`), one before digits, a leading
plus before it, a bare or mis-multiplied
nonillion (`nonillion quectoseconds`, `ten
hundred nonillion quectoseconds`), a nonillion
with a zero, bare-hundred, article, or
missing remainder (`one nonillion zero
quectoseconds`, `one nonillion hundred
quectoseconds`, `one nonillion an octillion
quectoseconds`, `one nonillion and
quectoseconds`), a doubled or spaced hyphen
(`one--nonillion quectoseconds`, `one- nonillion
quectoseconds`), a hyphen before the
remainder (`one nonillion-five hundred
octillion quectoseconds`), and words past nine
hundred ninety-nine nonillion nine hundred
ninety-nine octillion nine hundred
ninety-nine septillion nine hundred
ninety-nine sextillion nine hundred
ninety-nine quintillion nine hundred
ninety-nine quadrillion nine hundred
ninety-nine trillion nine hundred
ninety-nine billion nine hundred
ninety-nine million nine hundred
ninety-nine thousand nine hundred
ninety-nine or for zero (`one decillion quectoseconds`,
`zero minutes`) stay not-a-count. All
compound rules stand (order, at most once,
exact to a thousandth); only the duration
flags convert — a nonillion form on
`--vr-frames` stays not-a-count. Past the cap
is the named over-cap error, never an
overflow (`six hundred one nonillion
quectoseconds`, `one nonillion rontoseconds`).
A nonillion value overflows uint64_t,
so it is carried as an exact digit
string; a remainder breaking
whole-millisecond exactness (`one
nonillion one quectoseconds`, `one
nonillion one rontoseconds`) stays
not-a-count, never saturating into
over-cap. Usage text names it. Console
`--vr-seconds=ninety nonillion quectoseconds`
exercised locally.

8 new harness checks (stub 11024 / 0, SDK
11026 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.162 Decillion word number durations

A duration component may spell its number
with a decillion word, "one decillion"
through "nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.161. Even a decillion
quectoseconds is 1000 seconds, past
either cap, so every exact decillion
duration is named over-cap (`one
decillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied decillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one undecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a decillion form
on `--vr-frames`. A decillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one decillion one quectoseconds`,
`one decillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one decillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11032 / 0, SDK
11034 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.163 Undecillion word number durations

A duration component may spell its number
with an undecillion word, "one undecillion"
through "nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.162. Even an undecillion
quectoseconds is 1000000 seconds, past
either cap, so every exact undecillion
duration is named over-cap (`one
undecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied undecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duodecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an undecillion form
on `--vr-frames`. An undecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one undecillion one quectoseconds`,
`one undecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one undecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11040 / 0, SDK
11042 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.164 Duodecillion word number durations

A duration component may spell its number
with a duodecillion word, "one duodecillion"
through "nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.163. Even a duodecillion
quectoseconds is 1000000000 seconds, past
either cap, so every exact duodecillion
duration is named over-cap (`one
duodecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duodecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one tredecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duodecillion form
on `--vr-frames`. A duodecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duodecillion one quectoseconds`,
`one duodecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duodecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11048 / 0, SDK
11050 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.165 Tredecillion word number durations

A duration component may spell its number
with a tredecillion word, "one tredecillion"
through "nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.164. Even a tredecillion
quectoseconds is 1000000000000 seconds, past
either cap, so every exact tredecillion
duration is named over-cap (`one
tredecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied tredecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuordecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a tredecillion form
on `--vr-frames`. A tredecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one tredecillion one quectoseconds`,
`one tredecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one tredecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11056 / 0, SDK
11058 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.166 Quattuordecillion word number durations

A duration component may spell its number
with a quattuordecillion word, "one quattuordecillion"
through "nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.165. Even a quattuordecillion
quectoseconds is 1000000000000000 seconds, past
either cap, so every exact quattuordecillion
duration is named over-cap (`one
quattuordecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuordecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quindecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuordecillion form
on `--vr-frames`. A quattuordecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuordecillion one quectoseconds`,
`one quattuordecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuordecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11064 / 0, SDK
11066 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.167 Quindecillion word number durations

A duration component may spell its number
with a quindecillion word, "one quindecillion"
through "nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.166. Even a quindecillion
quectoseconds is 1000000000000000000 seconds, past
either cap, so every exact quindecillion
duration is named over-cap (`one
quindecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quindecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexdecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quindecillion form
on `--vr-frames`. A quindecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quindecillion one quectoseconds`,
`one quindecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quindecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11072 / 0, SDK
11074 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.168 Sexdecillion word number durations

A duration component may spell its number
with a sexdecillion word, "one sexdecillion"
through "nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.167. Even a sexdecillion
quectoseconds is 1000000000000000000000 seconds, past
either cap, so every exact sexdecillion
duration is named over-cap (`one
sexdecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexdecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septendecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexdecillion form
on `--vr-frames`. A sexdecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexdecillion one quectoseconds`,
`one sexdecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexdecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11080 / 0, SDK
11082 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.169 Septendecillion word number durations

A duration component may spell its number
with a septendecillion word, "one septendecillion"
through "nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.168. Even a septendecillion
quectoseconds is 1000000000000000000000000 seconds, past
either cap, so every exact septendecillion
duration is named over-cap (`one
septendecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septendecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octodecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septendecillion form
on `--vr-frames`. A septendecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septendecillion one quectoseconds`,
`one septendecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septendecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11088 / 0, SDK
11090 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.170 Octodecillion word number durations

A duration component may spell its number
with a octodecillion word, "one octodecillion"
through "nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.169. Even a octodecillion
quectoseconds is 1000000000000000000000000000 seconds, past
either cap, so every exact octodecillion
duration is named over-cap (`one
octodecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octodecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemdecillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a octodecillion form
on `--vr-frames`. A octodecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octodecillion one quectoseconds`,
`one octodecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octodecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11096 / 0, SDK
11098 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.171 Novemdecillion word number durations

A duration component may spell its number
with a novemdecillion word, "one novemdecillion"
through "nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.170. Even a novemdecillion
quectoseconds is 1000000000000000000000000000000 seconds, past
either cap, so every exact novemdecillion
duration is named over-cap (`one
novemdecillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemdecillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one vigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemdecillion form
on `--vr-frames`. A novemdecillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemdecillion one quectoseconds`,
`one novemdecillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemdecillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11104 / 0, SDK
11106 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.172 Vigintillion word number durations

A duration component may spell its number
with a vigintillion word, "one vigintillion"
through "nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.171. Even a vigintillion
quectoseconds is 1000000000000000000000000000000000 seconds, past
either cap, so every exact vigintillion
duration is named over-cap (`one
vigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied vigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unvigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a vigintillion form
on `--vr-frames`. A vigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one vigintillion one quectoseconds`,
`one vigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one vigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11112 / 0, SDK
11114 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.173 Unvigintillion word number durations

A duration component may spell its number
with a unvigintillion word, "one unvigintillion"
through "nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.172. Even a unvigintillion
quectoseconds is 1000000000000000000000000000000000000 seconds, past
either cap, so every exact unvigintillion
duration is named over-cap (`one
unvigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unvigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duovigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a unvigintillion form
on `--vr-frames`. A unvigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unvigintillion one quectoseconds`,
`one unvigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unvigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11120 / 0, SDK
11122 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.174 Duovigintillion word number durations

A duration component may spell its number
with a duovigintillion word, "one duovigintillion"
through "nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.173. Even a duovigintillion
quectoseconds is 1000000000000000000000000000000000000000 seconds, past
either cap, so every exact duovigintillion
duration is named over-cap (`one
duovigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duovigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trevigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duovigintillion form
on `--vr-frames`. A duovigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duovigintillion one quectoseconds`,
`one duovigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duovigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11128 / 0, SDK
11130 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.175 Trevigintillion word number durations

A duration component may spell its number
with a trevigintillion word, "one trevigintillion"
through "nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.174. Even a trevigintillion
quectoseconds is 1000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trevigintillion
duration is named over-cap (`one
trevigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trevigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorvigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trevigintillion form
on `--vr-frames`. A trevigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trevigintillion one quectoseconds`,
`one trevigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trevigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11136 / 0, SDK
11138 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.176 Quattuorvigintillion word number durations

A duration component may spell its number
with a quattuorvigintillion word, "one quattuorvigintillion"
through "nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.175. Even a quattuorvigintillion
quectoseconds is 1000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorvigintillion
duration is named over-cap (`one
quattuorvigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorvigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquavigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorvigintillion form
on `--vr-frames`. A quattuorvigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorvigintillion one quectoseconds`,
`one quattuorvigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorvigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11144 / 0, SDK
11146 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.177 Quinquavigintillion word number durations

A duration component may spell its number
with a quinquavigintillion word, "one quinquavigintillion"
through "nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.176. Even a quinquavigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquavigintillion
duration is named over-cap (`one
quinquavigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquavigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexvigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquavigintillion form
on `--vr-frames`. A quinquavigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquavigintillion one quectoseconds`,
`one quinquavigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquavigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11152 / 0, SDK
11154 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.178 Sexvigintillion word number durations

A duration component may spell its number
with a sexvigintillion word, "one sexvigintillion"
through "nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.177. Even a sexvigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexvigintillion
duration is named over-cap (`one
sexvigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexvigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenvigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexvigintillion form
on `--vr-frames`. A sexvigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexvigintillion one quectoseconds`,
`one sexvigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexvigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11160 / 0, SDK
11162 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.179 Septenvigintillion word number durations

A duration component may spell its number
with a septenvigintillion word, "one septenvigintillion"
through "nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.178. Even a septenvigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenvigintillion
duration is named over-cap (`one
septenvigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenvigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octovigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenvigintillion form
on `--vr-frames`. A septenvigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenvigintillion one quectoseconds`,
`one septenvigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenvigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11168 / 0, SDK
11170 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.180 Octovigintillion word number durations

A duration component may spell its number
with a octovigintillion word, "one octovigintillion"
through "nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.179. Even a octovigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octovigintillion
duration is named over-cap (`one
octovigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octovigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemvigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a octovigintillion form
on `--vr-frames`. A octovigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octovigintillion one quectoseconds`,
`one octovigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octovigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11176 / 0, SDK
11178 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.181 Novemvigintillion word number durations

A duration component may spell its number
with a novemvigintillion word, "one novemvigintillion"
through "nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.180. Even a novemvigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemvigintillion
duration is named over-cap (`one
novemvigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemvigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemvigintillion form
on `--vr-frames`. A novemvigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemvigintillion one quectoseconds`,
`one novemvigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemvigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11184 / 0, SDK
11186 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.182 Trigintillion word number durations

A duration component may spell its number
with a trigintillion word, "one trigintillion"
through "nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.181. Even a trigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trigintillion
duration is named over-cap (`one
trigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one untrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trigintillion form
on `--vr-frames`. A trigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trigintillion one quectoseconds`,
`one trigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11192 / 0, SDK
11194 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.183 Untrigintillion word number durations

A duration component may spell its number
with an untrigintillion word, "one untrigintillion"
through "nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.182. Even an untrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact untrigintillion
duration is named over-cap (`one
untrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied untrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duotrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an untrigintillion form
on `--vr-frames`. An untrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one untrigintillion one quectoseconds`,
`one untrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one untrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11200 / 0, SDK
11202 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.184 Duotrigintillion word number durations

A duration component may spell its number
with a duotrigintillion word, "one duotrigintillion"
through "nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.183. Even a duotrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duotrigintillion
duration is named over-cap (`one
duotrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duotrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one tretrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duotrigintillion form
on `--vr-frames`. A duotrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duotrigintillion one quectoseconds`,
`one duotrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duotrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11208 / 0, SDK
11210 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.185 Tretrigintillion word number durations

A duration component may spell its number
with a tretrigintillion word, "one tretrigintillion"
through "nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.184. Even a tretrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact tretrigintillion
duration is named over-cap (`one
tretrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied tretrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuortrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a tretrigintillion form
on `--vr-frames`. A tretrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one tretrigintillion one quectoseconds`,
`one tretrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one tretrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11216 / 0, SDK
11218 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.186 Quattuortrigintillion word number durations

A duration component may spell its number
with a quattuortrigintillion word, "one quattuortrigintillion"
through "nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.185. Even a quattuortrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuortrigintillion
duration is named over-cap (`one
quattuortrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuortrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquetrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuortrigintillion form
on `--vr-frames`. A quattuortrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuortrigintillion one quectoseconds`,
`one quattuortrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuortrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11224 / 0, SDK
11226 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.187 Quinquetrigintillion word number durations

A duration component may spell its number
with a quinquetrigintillion word, "one quinquetrigintillion"
through "nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.186. Even a quinquetrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquetrigintillion
duration is named over-cap (`one
quinquetrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquetrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sextrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquetrigintillion form
on `--vr-frames`. A quinquetrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquetrigintillion one quectoseconds`,
`one quinquetrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquetrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11232 / 0, SDK
11234 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.188 Sextrigintillion word number durations

A duration component may spell its number
with a sextrigintillion word, "one sextrigintillion"
through "nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.187. Even a sextrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sextrigintillion
duration is named over-cap (`one
sextrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sextrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septentrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sextrigintillion form
on `--vr-frames`. A sextrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sextrigintillion one quectoseconds`,
`one sextrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sextrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11240 / 0, SDK
11242 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.189 Septentrigintillion word number durations

A duration component may spell its number
with a septentrigintillion word, "one septentrigintillion"
through "nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.188. Even a septentrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septentrigintillion
duration is named over-cap (`one
septentrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septentrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octotrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septentrigintillion form
on `--vr-frames`. A septentrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septentrigintillion one quectoseconds`,
`one septentrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septentrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11248 / 0, SDK
11250 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.190 Octotrigintillion word number durations

A duration component may spell its number
with a octotrigintillion word, "one octotrigintillion"
through "nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.189. Even a octotrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octotrigintillion
duration is named over-cap (`one
octotrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octotrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemtrigintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a octotrigintillion form
on `--vr-frames`. A octotrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octotrigintillion one quectoseconds`,
`one octotrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octotrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11256 / 0, SDK
11258 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.191 Novemtrigintillion word number durations

A duration component may spell its number
with a novemtrigintillion word, "one novemtrigintillion"
through "nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.190. Even a novemtrigintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemtrigintillion
duration is named over-cap (`one
novemtrigintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemtrigintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemtrigintillion form
on `--vr-frames`. A novemtrigintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemtrigintillion one quectoseconds`,
`one novemtrigintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemtrigintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11264 / 0, SDK
11266 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.192 Quadragintillion word number durations

A duration component may spell its number
with a quadragintillion word, "one quadragintillion"
through "nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.191. Even a quadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quadragintillion
duration is named over-cap (`one
quadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quadragintillion form
on `--vr-frames`. A quadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quadragintillion one quectoseconds`,
`one quadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11272 / 0, SDK
11274 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.193 Unquadragintillion word number durations

A duration component may spell its number
with an unquadragintillion word, "one unquadragintillion"
through "nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.192. Even an unquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unquadragintillion
duration is named over-cap (`one
unquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unquadragintillion form
on `--vr-frames`. An unquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unquadragintillion one quectoseconds`,
`one unquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11280 / 0, SDK
11282 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.194 Duoquadragintillion word number durations

A duration component may spell its number
with a duoquadragintillion word, "one duoquadragintillion"
through "nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.193. Even a duoquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoquadragintillion
duration is named over-cap (`one
duoquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trequadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoquadragintillion form
on `--vr-frames`. A duoquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoquadragintillion one quectoseconds`,
`one duoquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11288 / 0, SDK
11290 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.195 Trequadragintillion word number durations

A duration component may spell its number
with a trequadragintillion word, "one trequadragintillion"
through "nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.194. Even a trequadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trequadragintillion
duration is named over-cap (`one
trequadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trequadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trequadragintillion form
on `--vr-frames`. A trequadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trequadragintillion one quectoseconds`,
`one trequadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trequadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11296 / 0, SDK
11298 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.196 Quattuorquadragintillion word number durations

A duration component may spell its number
with a quattuorquadragintillion word, "one quattuorquadragintillion"
through "nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.195. Even a quattuorquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorquadragintillion
duration is named over-cap (`one
quattuorquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquequadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorquadragintillion form
on `--vr-frames`. A quattuorquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorquadragintillion one quectoseconds`,
`one quattuorquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11304 / 0, SDK
11306 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.197 Quinquequadragintillion word number durations

A duration component may spell its number
with a quinquequadragintillion word, "one quinquequadragintillion"
through "nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.196. Even a quinquequadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquequadragintillion
duration is named over-cap (`one
quinquequadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquequadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquequadragintillion form
on `--vr-frames`. A quinquequadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquequadragintillion one quectoseconds`,
`one quinquequadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquequadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11312 / 0, SDK
11314 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.198 Sexquadragintillion word number durations

A duration component may spell its number
with a sexquadragintillion word, "one sexquadragintillion"
through "nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.197. Even a sexquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexquadragintillion
duration is named over-cap (`one
sexquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexquadragintillion form
on `--vr-frames`. A sexquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexquadragintillion one quectoseconds`,
`one sexquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11320 / 0, SDK
11322 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.199 Septenquadragintillion word number durations

A duration component may spell its number
with a septenquadragintillion word, "one septenquadragintillion"
through "nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.198. Even a septenquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenquadragintillion
duration is named over-cap (`one
septenquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenquadragintillion form
on `--vr-frames`. A septenquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenquadragintillion one quectoseconds`,
`one septenquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11328 / 0, SDK
11330 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.200 Octoquadragintillion word number durations

A duration component may spell its number
with an octoquadragintillion word, "one octoquadragintillion"
through "nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.199. Even an octoquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoquadragintillion
duration is named over-cap (`one
octoquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemquadragintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoquadragintillion form
on `--vr-frames`. An octoquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoquadragintillion one quectoseconds`,
`one octoquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11336 / 0, SDK
11338 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.201 Novemquadragintillion word number durations

A duration component may spell its number
with a novemquadragintillion word, "one novemquadragintillion"
through "nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.200. Even a novemquadragintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemquadragintillion
duration is named over-cap (`one
novemquadragintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemquadragintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemquadragintillion form
on `--vr-frames`. A novemquadragintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemquadragintillion one quectoseconds`,
`one novemquadragintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemquadragintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11344 / 0, SDK
11346 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.202 Quinquagintillion word number durations

A duration component may spell its number
with a quinquagintillion word, "one quinquagintillion"
through "nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.201. Even a quinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquagintillion
duration is named over-cap (`one
quinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquagintillion form
on `--vr-frames`. A quinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquagintillion one quectoseconds`,
`one quinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11352 / 0, SDK
11354 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.203 Unquinquagintillion word number durations

A duration component may spell its number
with an unquinquagintillion word, "one unquinquagintillion"
through "nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.202. Even an unquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unquinquagintillion
duration is named over-cap (`one
unquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unquinquagintillion form
on `--vr-frames`. An unquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unquinquagintillion one quectoseconds`,
`one unquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11360 / 0, SDK
11362 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.204 Duoquinquagintillion word number durations

A duration component may spell its number
with a duoquinquagintillion word, "one duoquinquagintillion"
through "nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.203. Even a duoquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoquinquagintillion
duration is named over-cap (`one
duoquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trequinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoquinquagintillion form
on `--vr-frames`. A duoquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoquinquagintillion one quectoseconds`,
`one duoquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11368 / 0, SDK
11370 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.205 Trequinquagintillion word number durations

A duration component may spell its number
with a trequinquagintillion word, "one trequinquagintillion"
through "nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.204. Even a trequinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trequinquagintillion
duration is named over-cap (`one
trequinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trequinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trequinquagintillion form
on `--vr-frames`. A trequinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trequinquagintillion one quectoseconds`,
`one trequinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trequinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11376 / 0, SDK
11378 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.206 Quattuorquinquagintillion word number durations

A duration component may spell its number
with a quattuorquinquagintillion word, "one quattuorquinquagintillion"
through "nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.205. Even a quattuorquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorquinquagintillion
duration is named over-cap (`one
quattuorquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquequinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorquinquagintillion form
on `--vr-frames`. A quattuorquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorquinquagintillion one quectoseconds`,
`one quattuorquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11384 / 0, SDK
11386 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.207 Quinquequinquagintillion word number durations

A duration component may spell its number
with a quinquequinquagintillion word, "one quinquequinquagintillion"
through "nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.206. Even a quinquequinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquequinquagintillion
duration is named over-cap (`one
quinquequinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquequinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquequinquagintillion form
on `--vr-frames`. A quinquequinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquequinquagintillion one quectoseconds`,
`one quinquequinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquequinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11392 / 0, SDK
11394 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.208 Sexquinquagintillion word number durations

A duration component may spell its number
with a sexquinquagintillion word, "one sexquinquagintillion"
through "nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.207. Even a sexquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexquinquagintillion
duration is named over-cap (`one
sexquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexquinquagintillion form
on `--vr-frames`. A sexquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexquinquagintillion one quectoseconds`,
`one sexquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11400 / 0, SDK
11402 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.209 Septenquinquagintillion word number durations

A duration component may spell its number
with a septenquinquagintillion word, "one septenquinquagintillion"
through "nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.208. Even a septenquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenquinquagintillion
duration is named over-cap (`one
septenquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenquinquagintillion form
on `--vr-frames`. A septenquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenquinquagintillion one quectoseconds`,
`one septenquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11408 / 0, SDK
11410 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.210 Octoquinquagintillion word number durations

A duration component may spell its number
with an octoquinquagintillion word, "one octoquinquagintillion"
through "nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.209. Even an octoquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoquinquagintillion
duration is named over-cap (`one
octoquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemquinquagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoquinquagintillion form
on `--vr-frames`. An octoquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoquinquagintillion one quectoseconds`,
`one octoquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11416 / 0, SDK
11418 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.211 Novemquinquagintillion word number durations

A duration component may spell its number
with a novemquinquagintillion word, "one novemquinquagintillion"
through "nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.210. Even a novemquinquagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemquinquagintillion
duration is named over-cap (`one
novemquinquagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemquinquagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemquinquagintillion form
on `--vr-frames`. A novemquinquagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemquinquagintillion one quectoseconds`,
`one novemquinquagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemquinquagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11424 / 0, SDK
11426 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.212 Sexagintillion word number durations

A duration component may spell its number
with a sexagintillion word, "one sexagintillion"
through "nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.210. Even a sexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexagintillion
duration is named over-cap (`one
sexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unsexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexagintillion form
on `--vr-frames`. A sexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexagintillion one quectoseconds`,
`one sexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11432 / 0, SDK
11434 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.213 Unsexagintillion word number durations

A duration component may spell its number
with an unsexagintillion word, "one unsexagintillion"
through "nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.212. Even an unsexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unsexagintillion
duration is named over-cap (`one
unsexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unsexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duosexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unsexagintillion form
on `--vr-frames`. A unsexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unsexagintillion one quectoseconds`,
`one unsexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unsexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11440 / 0, SDK
11442 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.214 Duosexagintillion word number durations

A duration component may spell its number
with a duosexagintillion word, "one duosexagintillion"
through "nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.213. Even a duosexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duosexagintillion
duration is named over-cap (`one
duosexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duosexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one tresexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duosexagintillion form
on `--vr-frames`. A duosexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duosexagintillion one quectoseconds`,
`one duosexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duosexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11448 / 0, SDK
11450 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.215 Tresexagintillion word number durations

A duration component may spell its number
with a tresexagintillion word, "one tresexagintillion"
through "nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.214. Even a tresexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact tresexagintillion
duration is named over-cap (`one
tresexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied tresexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorsexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a tresexagintillion form
on `--vr-frames`. A tresexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one tresexagintillion one quectoseconds`,
`one tresexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one tresexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11456 / 0, SDK
11458 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.216 Quattuorsexagintillion word number durations

A duration component may spell its number
with a quattuorsexagintillion word, "one quattuorsexagintillion"
through "nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.215. Even a quattuorsexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorsexagintillion
duration is named over-cap (`one
quattuorsexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorsexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquesexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorsexagintillion form
on `--vr-frames`. A quattuorsexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorsexagintillion one quectoseconds`,
`one quattuorsexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorsexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11464 / 0, SDK
11466 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.217 Quinquesexagintillion word number durations

A duration component may spell its number
with a quinquesexagintillion word, "one quinquesexagintillion"
through "nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.216. Even a quinquesexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquesexagintillion
duration is named over-cap (`one
quinquesexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquesexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexsexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquesexagintillion form
on `--vr-frames`. A quinquesexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquesexagintillion one quectoseconds`,
`one quinquesexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquesexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11472 / 0, SDK
11474 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.218 Sexsexagintillion word number durations

A duration component may spell its number
with a sexsexagintillion word, "one sexsexagintillion"
through "nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.217. Even a sexsexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexsexagintillion
duration is named over-cap (`one
sexsexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexsexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septensexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexsexagintillion form
on `--vr-frames`. A sexsexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexsexagintillion one quectoseconds`,
`one sexsexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexsexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11472 / 0, SDK
11474 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.219 Septensexagintillion word number durations

A duration component may spell its number
with a septensexagintillion word, "one septensexagintillion"
through "nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.218. Even a septensexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septensexagintillion
duration is named over-cap (`one
septensexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septensexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octosexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septensexagintillion form
on `--vr-frames`. A septensexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septensexagintillion one quectoseconds`,
`one septensexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septensexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11488 / 0, SDK
11490 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.220 Octosexagintillion word number durations

A duration component may spell its number
with an octosexagintillion word, "one octosexagintillion"
through "nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.219. Even an octosexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octosexagintillion
duration is named over-cap (`one
octosexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octosexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemsexagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octosexagintillion form
on `--vr-frames`. An octosexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octosexagintillion one quectoseconds`,
`one octosexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octosexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11496 / 0, SDK
11498 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.221 Novemsexagintillion word number durations

A duration component may spell its number
with a novemsexagintillion word, "one novemsexagintillion"
through "nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.220. Even a novemsexagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemsexagintillion
duration is named over-cap (`one
novemsexagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemsexagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemsexagintillion form
on `--vr-frames`. A novemsexagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemsexagintillion one quectoseconds`,
`one novemsexagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemsexagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11504 / 0, SDK
11506 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.222 Septuagintillion word number durations

A duration component may spell its number
with a septuagintillion word, "one septuagintillion"
through "nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.221. Even a septuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septuagintillion
duration is named over-cap (`one
septuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septuagintillion form
on `--vr-frames`. A septuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septuagintillion one quectoseconds`,
`one septuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11512 / 0, SDK
11514 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.223 Unseptuagintillion word number durations

A duration component may spell its number
with an unseptuagintillion word, "one unseptuagintillion"
through "nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.222. Even an unseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unseptuagintillion
duration is named over-cap (`one
unseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unseptuagintillion form
on `--vr-frames`. An unseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unseptuagintillion one quectoseconds`,
`one unseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11520 / 0, SDK
11522 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.224 Duoseptuagintillion word number durations

A duration component may spell its number
with a duoseptuagintillion word, "one duoseptuagintillion"
through "nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.223. Even a duoseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoseptuagintillion
duration is named over-cap (`one
duoseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one treseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoseptuagintillion form
on `--vr-frames`. A duoseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoseptuagintillion one quectoseconds`,
`one duoseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11528 / 0, SDK
11530 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.225 Treseptuagintillion word number durations

A duration component may spell its number
with a treseptuagintillion word, "one treseptuagintillion"
through "nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.224. Even a treseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact treseptuagintillion
duration is named over-cap (`one
treseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied treseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a treseptuagintillion form
on `--vr-frames`. A treseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one treseptuagintillion one quectoseconds`,
`one treseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one treseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11536 / 0, SDK
11538 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.226 Quattuorseptuagintillion word number durations

A duration component may spell its number
with a quattuorseptuagintillion word, "one quattuorseptuagintillion"
through "nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.225. Even a quattuorseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorseptuagintillion
duration is named over-cap (`one
quattuorseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinqueseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorseptuagintillion form
on `--vr-frames`. A quattuorseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorseptuagintillion one quectoseconds`,
`one quattuorseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11544 / 0, SDK
11546 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.227 Quinqueseptuagintillion word number durations

A duration component may spell its number
with a quinqueseptuagintillion word, "one quinqueseptuagintillion"
through "nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
vigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.226. Even a quinqueseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinqueseptuagintillion
duration is named over-cap (`one
quinqueseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinqueseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinqueseptuagintillion form
on `--vr-frames`. A quinqueseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinqueseptuagintillion one quectoseconds`,
`one quinqueseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinqueseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11552 / 0, SDK
11554 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.228 Sexseptuagintillion word number durations

A duration component may spell its number
with a sexseptuagintillion word, "one sexseptuagintillion"
through "nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
unvigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.227. Even a sexseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexseptuagintillion
duration is named over-cap (`one
sexseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexseptuagintillion form
on `--vr-frames`. A sexseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexseptuagintillion one quectoseconds`,
`one sexseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11560 / 0, SDK
11562 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.229 Septenseptuagintillion word number durations

A duration component may spell its number
with a septenseptuagintillion word, "one septenseptuagintillion"
through "nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
duovigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.228. Even a septenseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenseptuagintillion
duration is named over-cap (`one
septenseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenseptuagintillion form
on `--vr-frames`. A septenseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenseptuagintillion one quectoseconds`,
`one septenseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11568 / 0, SDK
11570 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.230 Octoseptuagintillion word number durations

A duration component may spell its number
with an octoseptuagintillion word, "one octoseptuagintillion"
through "nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
trevigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.229. Even an octoseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoseptuagintillion
duration is named over-cap (`one
octoseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemseptuagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoseptuagintillion form
on `--vr-frames`. An octoseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoseptuagintillion one quectoseconds`,
`one octoseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11576 / 0, SDK
11578 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.231 Novemseptuagintillion word number durations

A duration component may spell its number
with a novemseptuagintillion word, "one novemseptuagintillion"
through "nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
quattuorvigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.230. Even a novemseptuagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemseptuagintillion
duration is named over-cap (`one
novemseptuagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemseptuagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemseptuagintillion form
on `--vr-frames`. A novemseptuagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemseptuagintillion one quectoseconds`,
`one novemseptuagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemseptuagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11584 / 0, SDK
11586 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.232 Octogintillion word number durations

A duration component may spell its number
with an octogintillion word, "one octogintillion"
through "nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
quinquavigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.231. Even an octogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octogintillion
duration is named over-cap (`one
octogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unoctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octogintillion form
on `--vr-frames`. An octogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octogintillion one quectoseconds`,
`one octogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11592 / 0, SDK
11594 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.233 Unoctogintillion word number durations

A duration component may spell its number
with an unoctogintillion word, "one unoctogintillion"
through "nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
sexvigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.232. Even an unoctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unoctogintillion
duration is named over-cap (`one
unoctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unoctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duooctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unoctogintillion form
on `--vr-frames`. An unoctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unoctogintillion one quectoseconds`,
`one unoctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unoctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11600 / 0, SDK
11602 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.234 Duooctogintillion word number durations

A duration component may spell its number
with a duooctogintillion word, "one duooctogintillion"
through "nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
septenvigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.233. Even a duooctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duooctogintillion
duration is named over-cap (`one
duooctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duooctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one treoctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duooctogintillion form
on `--vr-frames`. A duooctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duooctogintillion one quectoseconds`,
`one duooctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duooctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11608 / 0, SDK
11610 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.235 Treoctogintillion word number durations

A duration component may spell its number
with a treoctogintillion word, "one treoctogintillion"
through "nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
octovigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.234. Even a treoctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact treoctogintillion
duration is named over-cap (`one
treoctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied treoctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuoroctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a treoctogintillion form
on `--vr-frames`. A treoctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one treoctogintillion one quectoseconds`,
`one treoctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one treoctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11616 / 0, SDK
11618 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.236 Quattuoroctogintillion word number durations

A duration component may spell its number
with a quattuoroctogintillion word, "one quattuoroctogintillion"
through "nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemvigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.235. Even a quattuoroctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuoroctogintillion
duration is named over-cap (`one
quattuoroctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuoroctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinqueoctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuoroctogintillion form
on `--vr-frames`. A quattuoroctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuoroctogintillion one quectoseconds`,
`one quattuoroctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuoroctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11624 / 0, SDK
11626 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.237 Quinqueoctogintillion word number durations

A duration component may spell its number
with a quinqueoctogintillion word, "one quinqueoctogintillion"
through "nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
trigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.236. Even a quinqueoctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinqueoctogintillion
duration is named over-cap (`one
quinqueoctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinqueoctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexoctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinqueoctogintillion form
on `--vr-frames`. A quinqueoctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinqueoctogintillion one quectoseconds`,
`one quinqueoctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinqueoctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11632 / 0, SDK
11634 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.238 Sexoctogintillion word number durations

A duration component may spell its number
with a sexoctogintillion word, "one sexoctogintillion"
through "nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
untrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.237. Even a sexoctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexoctogintillion
duration is named over-cap (`one
sexoctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexoctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenoctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexoctogintillion form
on `--vr-frames`. A sexoctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexoctogintillion one quectoseconds`,
`one sexoctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexoctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11640 / 0, SDK
11642 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.239 Septenoctogintillion word number durations

A duration component may spell its number
with a septenoctogintillion word, "one septenoctogintillion"
through "nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
duotrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.238. Even a septenoctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenoctogintillion
duration is named over-cap (`one
septenoctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenoctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octooctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenoctogintillion form
on `--vr-frames`. A septenoctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenoctogintillion one quectoseconds`,
`one septenoctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenoctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11648 / 0, SDK
11650 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.240 Octooctogintillion word number durations

A duration component may spell its number
with an octooctogintillion word, "one octooctogintillion"
through "nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
tretrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.239. Even an octooctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octooctogintillion
duration is named over-cap (`one
octooctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octooctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemoctogintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octooctogintillion form
on `--vr-frames`. An octooctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octooctogintillion one quectoseconds`,
`one octooctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octooctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11656 / 0, SDK
11658 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.241 Novemoctogintillion word number durations

A duration component may spell its number
with a novemoctogintillion word, "one novemoctogintillion"
through "nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
quattuortrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.240. Even a novemoctogintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemoctogintillion
duration is named over-cap (`one
novemoctogintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemoctogintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one nonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemoctogintillion form
on `--vr-frames`. A novemoctogintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemoctogintillion one quectoseconds`,
`one novemoctogintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemoctogintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11664 / 0, SDK
11666 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.242 Nonagintillion word number durations

A duration component may spell its number
with a nonagintillion word, "one nonagintillion"
through "nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
quinquetrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.241. Even a nonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact nonagintillion
duration is named over-cap (`one
nonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied nonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unnonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a nonagintillion form
on `--vr-frames`. A nonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one nonagintillion one quectoseconds`,
`one nonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one nonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11672 / 0, SDK
11674 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.243 Unnonagintillion word number durations

A duration component may spell its number
with an unnonagintillion word, "one unnonagintillion"
through "nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
sextrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.242. Even an unnonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unnonagintillion
duration is named over-cap (`one
unnonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unnonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duononagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unnonagintillion form
on `--vr-frames`. An unnonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unnonagintillion one quectoseconds`,
`one unnonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unnonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11680 / 0, SDK
11682 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.244 Duononagintillion word number durations

A duration component may spell its number
with a duononagintillion word, "one duononagintillion"
through "nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
septentrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.243. Even a duononagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duononagintillion
duration is named over-cap (`one
duononagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duononagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trenonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duononagintillion form
on `--vr-frames`. A duononagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duononagintillion one quectoseconds`,
`one duononagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duononagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11688 / 0, SDK
11690 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.245 Trenonagintillion word number durations

A duration component may spell its number
with a trenonagintillion word, "one trenonagintillion"
through "nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
octotrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.244. Even a trenonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trenonagintillion
duration is named over-cap (`one
trenonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trenonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuornonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trenonagintillion form
on `--vr-frames`. A trenonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trenonagintillion one quectoseconds`,
`one trenonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trenonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11696 / 0, SDK
11698 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.246 Quattuornonagintillion word number durations

A duration component may spell its number
with a quattuornonagintillion word, "one quattuornonagintillion"
through "nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemtrigintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.245. Even a quattuornonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuornonagintillion
duration is named over-cap (`one
quattuornonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuornonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquenonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuornonagintillion form
on `--vr-frames`. A quattuornonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuornonagintillion one quectoseconds`,
`one quattuornonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuornonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11704 / 0, SDK
11706 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.247 Quinquenonagintillion word number durations

A duration component may spell its number
with a quinquenonagintillion word, "one quinquenonagintillion"
through "nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
quadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.246. Even a quinquenonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquenonagintillion
duration is named over-cap (`one
quinquenonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquenonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexnonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquenonagintillion form
on `--vr-frames`. A quinquenonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquenonagintillion one quectoseconds`,
`one quinquenonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquenonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11712 / 0, SDK
11714 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.248 Sexnonagintillion word number durations

A duration component may spell its number
with a sexnonagintillion word, "one sexnonagintillion"
through "nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
unquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.247. Even a sexnonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexnonagintillion
duration is named over-cap (`one
sexnonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexnonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septennonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexnonagintillion form
on `--vr-frames`. A sexnonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexnonagintillion one quectoseconds`,
`one sexnonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexnonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11720 / 0, SDK
11722 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.249 Septennonagintillion word number durations

A duration component may spell its number
with a septennonagintillion word, "one septennonagintillion"
through "nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
duoquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.248. Even a septennonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septennonagintillion
duration is named over-cap (`one
septennonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septennonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octononagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septennonagintillion form
on `--vr-frames`. A septennonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septennonagintillion one quectoseconds`,
`one septennonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septennonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11728 / 0, SDK
11730 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.250 Octononagintillion word number durations

A duration component may spell its number
with an octononagintillion word, "one octononagintillion"
through "nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
trequadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.249. Even an octononagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octononagintillion
duration is named over-cap (`one
octononagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octononagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemnonagintillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octononagintillion form
on `--vr-frames`. An octononagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octononagintillion one quectoseconds`,
`one octononagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octononagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11736 / 0, SDK
11738 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.251 Novemnonagintillion word number durations

A duration component may spell its number
with a novemnonagintillion word, "one novemnonagintillion"
through "nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
quattuorquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.250. Even a novemnonagintillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemnonagintillion
duration is named over-cap (`one
novemnonagintillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemnonagintillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one centillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemnonagintillion form
on `--vr-frames`. A novemnonagintillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemnonagintillion one quectoseconds`,
`one novemnonagintillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemnonagintillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11744 / 0, SDK
11746 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.252 Centillion word number durations

A duration component may spell its number
with a centillion word, "one centillion"
through "nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
quinquequadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.251. Even a centillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact centillion
duration is named over-cap (`one
centillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied centillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one uncentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a centillion form
on `--vr-frames`. A centillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one centillion one quectoseconds`,
`one centillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one centillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11752 / 0, SDK
11754 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.253 Uncentillion word number durations

A duration component may spell its number
with an uncentillion word, "one uncentillion"
through "nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
sexquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.252. Even an uncentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact uncentillion
duration is named over-cap (`one
uncentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied uncentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duocentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an uncentillion form
on `--vr-frames`. An uncentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one uncentillion one quectoseconds`,
`one uncentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one uncentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11760 / 0, SDK
11762 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.254 Duocentillion word number durations

A duration component may spell its number
with a duocentillion word, "one duocentillion"
through "nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
septenquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.253. Even a duocentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duocentillion
duration is named over-cap (`one
duocentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duocentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trecentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duocentillion form
on `--vr-frames`. A duocentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duocentillion one quectoseconds`,
`one duocentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duocentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11768 / 0, SDK
11770 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.255 Trecentillion word number durations

A duration component may spell its number
with a trecentillion word, "one trecentillion"
through "nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
octoquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.254. Even a trecentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trecentillion
duration is named over-cap (`one
trecentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trecentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorcentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trecentillion form
on `--vr-frames`. A trecentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trecentillion one quectoseconds`,
`one trecentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trecentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11776 / 0, SDK
11778 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.256 Quattuorcentillion word number durations

A duration component may spell its number
with a quattuorcentillion word, "one quattuorcentillion"
through "nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemquadragintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.255. Even a quattuorcentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorcentillion
duration is named over-cap (`one
quattuorcentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorcentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquecentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorcentillion form
on `--vr-frames`. A quattuorcentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorcentillion one quectoseconds`,
`one quattuorcentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorcentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11784 / 0, SDK
11786 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.257 Quinquecentillion word number durations

A duration component may spell its number
with a quinquecentillion word, "one quinquecentillion"
through "nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
quinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.256. Even a quinquecentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquecentillion
duration is named over-cap (`one
quinquecentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquecentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexcentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquecentillion form
on `--vr-frames`. A quinquecentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquecentillion one quectoseconds`,
`one quinquecentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquecentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11792 / 0, SDK
11794 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.258 Sexcentillion word number durations

A duration component may spell its number
with a sexcentillion word, "one sexcentillion"
through "nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
unquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.257. Even a sexcentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexcentillion
duration is named over-cap (`one
sexcentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexcentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septencentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexcentillion form
on `--vr-frames`. A sexcentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexcentillion one quectoseconds`,
`one sexcentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexcentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11800 / 0, SDK
11802 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.259 Septencentillion word number durations

A duration component may spell its number
with a septencentillion word, "one septencentillion"
through "nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
duoquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.258. Even a septencentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septencentillion
duration is named over-cap (`one
septencentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septencentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octocentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septencentillion form
on `--vr-frames`. A septencentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septencentillion one quectoseconds`,
`one septencentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septencentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11808 / 0, SDK
11810 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.260 Octocentillion word number durations

A duration component may spell its number
with an octocentillion word, "one octocentillion"
through "nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
trequinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.259. Even an octocentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octocentillion
duration is named over-cap (`one
octocentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octocentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemcentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octocentillion form
on `--vr-frames`. An octocentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octocentillion one quectoseconds`,
`one octocentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octocentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11816 / 0, SDK
11818 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.261 Novemcentillion word number durations

A duration component may spell its number
with a novemcentillion word, "one novemcentillion"
through "nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
quattuorquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.260. Even a novemcentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemcentillion
duration is named over-cap (`one
novemcentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemcentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one decicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemcentillion form
on `--vr-frames`. A novemcentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemcentillion one quectoseconds`,
`one novemcentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemcentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11824 / 0, SDK
11826 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.262 Decicentillion word number durations

A duration component may spell its number
with a decicentillion word, "one decicentillion"
through "nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
quinquequinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.261. Even a decicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact decicentillion
duration is named over-cap (`one
decicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied decicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one undecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a decicentillion form
on `--vr-frames`. A decicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one decicentillion one quectoseconds`,
`one decicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one decicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11832 / 0, SDK
11834 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.263 Undecicentillion word number durations

A duration component may spell its number
with an undecicentillion word, "one undecicentillion"
through "nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
sexquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.262. Even an undecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact undecicentillion
duration is named over-cap (`one
undecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied undecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duodecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an undecicentillion form
on `--vr-frames`. An undecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one undecicentillion one quectoseconds`,
`one undecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one undecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11840 / 0, SDK
11842 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.264 Duodecicentillion word number durations

A duration component may spell its number
with a duodecicentillion word, "one duodecicentillion"
through "nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
septenquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.263. Even a duodecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duodecicentillion
duration is named over-cap (`one
duodecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duodecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one tredecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duodecicentillion form
on `--vr-frames`. A duodecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duodecicentillion one quectoseconds`,
`one duodecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duodecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11848 / 0, SDK
11850 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.265 Tredecicentillion word number durations

A duration component may spell its number
with a tredecicentillion word, "one tredecicentillion"
through "nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
octoquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.264. Even a tredecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact tredecicentillion
duration is named over-cap (`one
tredecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied tredecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuordecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a tredecicentillion form
on `--vr-frames`. A tredecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one tredecicentillion one quectoseconds`,
`one tredecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one tredecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11856 / 0, SDK
11858 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.266 Quattuordecicentillion word number durations

A duration component may spell its number
with a quattuordecicentillion word, "one quattuordecicentillion"
through "nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemquinquagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.265. Even a quattuordecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuordecicentillion
duration is named over-cap (`one
quattuordecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuordecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquadecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuordecicentillion form
on `--vr-frames`. A quattuordecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuordecicentillion one quectoseconds`,
`one quattuordecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuordecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11864 / 0, SDK
11866 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.267 Quinquadecicentillion word number durations

A duration component may spell its number
with a quinquadecicentillion word, "one quinquadecicentillion"
through "nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
sexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.266. Even a quinquadecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquadecicentillion
duration is named over-cap (`one
quinquadecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquadecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexdecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquadecicentillion form
on `--vr-frames`. A quinquadecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquadecicentillion one quectoseconds`,
`one quinquadecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquadecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11872 / 0, SDK
11874 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.268 Sexdecicentillion word number durations

A duration component may spell its number
with a sexdecicentillion word, "one sexdecicentillion"
through "nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
unsexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.267. Even a sexdecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexdecicentillion
duration is named over-cap (`one
sexdecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexdecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septendecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexdecicentillion form
on `--vr-frames`. A sexdecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexdecicentillion one quectoseconds`,
`one sexdecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexdecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11880 / 0, SDK
11882 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.269 Septendecicentillion word number durations

A duration component may spell its number
with a septendecicentillion word, "one septendecicentillion"
through "nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
duosexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.268. Even a septendecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septendecicentillion
duration is named over-cap (`one
septendecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septendecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octodecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septendecicentillion form
on `--vr-frames`. A septendecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septendecicentillion one quectoseconds`,
`one septendecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septendecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11888 / 0, SDK
11890 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.270 Octodecicentillion word number durations

A duration component may spell its number
with an octodecicentillion word, "one octodecicentillion"
through "nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
tresexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.269. Even an octodecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octodecicentillion
duration is named over-cap (`one
octodecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octodecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemdecicentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octodecicentillion form
on `--vr-frames`. An octodecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octodecicentillion one quectoseconds`,
`one octodecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octodecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11896 / 0, SDK
11898 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.271 Novemdecicentillion word number durations

A duration component may spell its number
with a novemdecicentillion word, "one novemdecicentillion"
through "nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
quattuorsexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.270. Even a novemdecicentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemdecicentillion
duration is named over-cap (`one
novemdecicentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemdecicentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one viginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemdecicentillion form
on `--vr-frames`. A novemdecicentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemdecicentillion one quectoseconds`,
`one novemdecicentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemdecicentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11904 / 0, SDK
11906 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.272 Viginticentillion word number durations

A duration component may spell its number
with a viginticentillion word, "one viginticentillion"
through "nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
quinquesexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.271. Even a viginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact viginticentillion
duration is named over-cap (`one
viginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied viginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a viginticentillion form
on `--vr-frames`. A viginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one viginticentillion one quectoseconds`,
`one viginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one viginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11912 / 0, SDK
11914 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.273 Unviginticentillion word number durations

A duration component may spell its number
with an unviginticentillion word, "one unviginticentillion"
through "nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
sexsexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.272. Even an unviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unviginticentillion
duration is named over-cap (`one
unviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unviginticentillion form
on `--vr-frames`. An unviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unviginticentillion one quectoseconds`,
`one unviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11920 / 0, SDK
11922 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.274 Duoviginticentillion word number durations

A duration component may spell its number
with a duoviginticentillion word, "one duoviginticentillion"
through "nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
septensexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.273. Even a duoviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoviginticentillion
duration is named over-cap (`one
duoviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one treviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoviginticentillion form
on `--vr-frames`. A duoviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoviginticentillion one quectoseconds`,
`one duoviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11928 / 0, SDK
11930 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.275 Treviginticentillion word number durations

A duration component may spell its number
with a treviginticentillion word, "one treviginticentillion"
through "nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
octosexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.274. Even a treviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact treviginticentillion
duration is named over-cap (`one
treviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied treviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a treviginticentillion form
on `--vr-frames`. A treviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one treviginticentillion one quectoseconds`,
`one treviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one treviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11936 / 0, SDK
11938 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.276 Quattuorviginticentillion word number durations

A duration component may spell its number
with a quattuorviginticentillion word, "one quattuorviginticentillion"
through "nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemsexagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.275. Even a quattuorviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorviginticentillion
duration is named over-cap (`one
quattuorviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinqueviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorviginticentillion form
on `--vr-frames`. A quattuorviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorviginticentillion one quectoseconds`,
`one quattuorviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11944 / 0, SDK
11946 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.277 Quinqueviginticentillion word number durations

A duration component may spell its number
with a quinqueviginticentillion word, "one quinqueviginticentillion"
through "nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
septuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.276. Even a quinqueviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinqueviginticentillion
duration is named over-cap (`one
quinqueviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinqueviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinqueviginticentillion form
on `--vr-frames`. A quinqueviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinqueviginticentillion one quectoseconds`,
`one quinqueviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinqueviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11952 / 0, SDK
11954 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.278 Sexviginticentillion word number durations

A duration component may spell its number
with a sexviginticentillion word, "one sexviginticentillion"
through "nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
unseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.277. Even a sexviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexviginticentillion
duration is named over-cap (`one
sexviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexviginticentillion form
on `--vr-frames`. A sexviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexviginticentillion one quectoseconds`,
`one sexviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11960 / 0, SDK
11962 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.279 Septenviginticentillion word number durations

A duration component may spell its number
with a septenviginticentillion word, "one septenviginticentillion"
through "nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
duoseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.278. Even a septenviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenviginticentillion
duration is named over-cap (`one
septenviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenviginticentillion form
on `--vr-frames`. A septenviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenviginticentillion one quectoseconds`,
`one septenviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11968 / 0, SDK
11970 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.280 Octoviginticentillion word number durations

A duration component may spell its number
with an octoviginticentillion word, "one octoviginticentillion"
through "nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
treseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.279. Even an octoviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoviginticentillion
duration is named over-cap (`one
octoviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemviginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoviginticentillion form
on `--vr-frames`. An octoviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoviginticentillion one quectoseconds`,
`one octoviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11976 / 0, SDK
11978 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.281 Novemviginticentillion word number durations

A duration component may spell its number
with a novemviginticentillion word, "one novemviginticentillion"
through "nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
quattuorseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.280. Even a novemviginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemviginticentillion
duration is named over-cap (`one
novemviginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemviginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one triginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemviginticentillion form
on `--vr-frames`. A novemviginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemviginticentillion one quectoseconds`,
`one novemviginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemviginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11984 / 0, SDK
11986 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.282 Triginticentillion word number durations

A duration component may spell its number
with a triginticentillion word, "one triginticentillion"
through "nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
quinqueseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.281. Even a triginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact triginticentillion
duration is named over-cap (`one
triginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied triginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one untriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a triginticentillion form
on `--vr-frames`. A triginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one triginticentillion one quectoseconds`,
`one triginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one triginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 11992 / 0, SDK
11994 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.283 Untriginticentillion word number durations

A duration component may spell its number
with an untriginticentillion word, "one untriginticentillion"
through "nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
sexseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.282. Even an untriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact untriginticentillion
duration is named over-cap (`one
untriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied untriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duotriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an untriginticentillion form
on `--vr-frames`. An untriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one untriginticentillion one quectoseconds`,
`one untriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one untriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12000 / 0, SDK
12002 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.284 Duotriginticentillion word number durations

A duration component may spell its number
with a duotriginticentillion word, "one duotriginticentillion"
through "nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
septenseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.283. Even a duotriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duotriginticentillion
duration is named over-cap (`one
duotriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duotriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one tretriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duotriginticentillion form
on `--vr-frames`. A duotriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duotriginticentillion one quectoseconds`,
`one duotriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duotriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12008 / 0, SDK
12010 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.285 Tretriginticentillion word number durations

A duration component may spell its number
with a tretriginticentillion word, "one tretriginticentillion"
through "nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
octoseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.284. Even a tretriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact tretriginticentillion
duration is named over-cap (`one
tretriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied tretriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuortriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a tretriginticentillion form
on `--vr-frames`. A tretriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one tretriginticentillion one quectoseconds`,
`one tretriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one tretriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12016 / 0, SDK
12018 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.286 Quattuortriginticentillion word number durations

A duration component may spell its number
with a quattuortriginticentillion word, "one quattuortriginticentillion"
through "nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemseptuagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.285. Even a quattuortriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuortriginticentillion
duration is named over-cap (`one
quattuortriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuortriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquetriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuortriginticentillion form
on `--vr-frames`. A quattuortriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuortriginticentillion one quectoseconds`,
`one quattuortriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuortriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12024 / 0, SDK
12026 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.287 Quinquetriginticentillion word number durations

A duration component may spell its number
with a quinquetriginticentillion word, "one quinquetriginticentillion"
through "nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
octogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.286. Even a quinquetriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquetriginticentillion
duration is named over-cap (`one
quinquetriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquetriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sextriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquetriginticentillion form
on `--vr-frames`. A quinquetriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquetriginticentillion one quectoseconds`,
`one quinquetriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquetriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12032 / 0, SDK
12034 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.288 Sextriginticentillion word number durations

A duration component may spell its number
with a sextriginticentillion word, "one sextriginticentillion"
through "nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
unoctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.287. Even a sextriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sextriginticentillion
duration is named over-cap (`one
sextriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sextriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septentriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sextriginticentillion form
on `--vr-frames`. A sextriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sextriginticentillion one quectoseconds`,
`one sextriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sextriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12040 / 0, SDK
12042 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.289 Septentriginticentillion word number durations

A duration component may spell its number
with a septentriginticentillion word, "one septentriginticentillion"
through "nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
duooctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.288. Even a septentriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septentriginticentillion
duration is named over-cap (`one
septentriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septentriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octotriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septentriginticentillion form
on `--vr-frames`. A septentriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septentriginticentillion one quectoseconds`,
`one septentriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septentriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12048 / 0, SDK
12050 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.290 Octotriginticentillion word number durations

A duration component may spell its number
with an octotriginticentillion word, "one octotriginticentillion"
through "nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
treoctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.289. Even an octotriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octotriginticentillion
duration is named over-cap (`one
octotriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octotriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemtriginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octotriginticentillion form
on `--vr-frames`. An octotriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octotriginticentillion one quectoseconds`,
`one octotriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octotriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12056 / 0, SDK
12058 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.291 Novemtriginticentillion word number durations

A duration component may spell its number
with a novemtriginticentillion word, "one novemtriginticentillion"
through "nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
quattuoroctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.290. Even a novemtriginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemtriginticentillion
duration is named over-cap (`one
novemtriginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemtriginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemtriginticentillion form
on `--vr-frames`. A novemtriginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemtriginticentillion one quectoseconds`,
`one novemtriginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemtriginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12064 / 0, SDK
12066 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.292 Quadraginticentillion word number durations

A duration component may spell its number
with a quadraginticentillion word, "one quadraginticentillion"
through "nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
quinqueoctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.291. Even a quadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quadraginticentillion
duration is named over-cap (`one
quadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quadraginticentillion form
on `--vr-frames`. A quadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quadraginticentillion one quectoseconds`,
`one quadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12072 / 0, SDK
12074 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.293 Unquadraginticentillion word number durations

A duration component may spell its number
with an unquadraginticentillion word, "one unquadraginticentillion"
through "nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
sexoctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.292. Even an unquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unquadraginticentillion
duration is named over-cap (`one
unquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unquadraginticentillion form
on `--vr-frames`. An unquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unquadraginticentillion one quectoseconds`,
`one unquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12080 / 0, SDK
12082 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.294 Duoquadraginticentillion word number durations

A duration component may spell its number
with a duoquadraginticentillion word, "one duoquadraginticentillion"
through "nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
septenoctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.293. Even a duoquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoquadraginticentillion
duration is named over-cap (`one
duoquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trequadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoquadraginticentillion form
on `--vr-frames`. A duoquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoquadraginticentillion one quectoseconds`,
`one duoquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12088 / 0, SDK
12090 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.295 Trequadraginticentillion word number durations

A duration component may spell its number
with a trequadraginticentillion word, "one trequadraginticentillion"
through "nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
octooctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.294. Even a trequadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trequadraginticentillion
duration is named over-cap (`one
trequadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trequadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trequadraginticentillion form
on `--vr-frames`. A trequadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trequadraginticentillion one quectoseconds`,
`one trequadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trequadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12096 / 0, SDK
12098 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.296 Quattuorquadraginticentillion word number durations

A duration component may spell its number
with a quattuorquadraginticentillion word, "one quattuorquadraginticentillion"
through "nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemoctogintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.295. Even a quattuorquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorquadraginticentillion
duration is named over-cap (`one
quattuorquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquequadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorquadraginticentillion form
on `--vr-frames`. A quattuorquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorquadraginticentillion one quectoseconds`,
`one quattuorquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12104 / 0, SDK
12106 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.297 Quinquequadraginticentillion word number durations

A duration component may spell its number
with a quinquequadraginticentillion word, "one quinquequadraginticentillion"
through "nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
nonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.296. Even a quinquequadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquequadraginticentillion
duration is named over-cap (`one
quinquequadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquequadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquequadraginticentillion form
on `--vr-frames`. A quinquequadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquequadraginticentillion one quectoseconds`,
`one quinquequadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquequadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12112 / 0, SDK
12114 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.298 Sexquadraginticentillion word number durations

A duration component may spell its number
with a sexquadraginticentillion word, "one sexquadraginticentillion"
through "nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
unnonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.297. Even a sexquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexquadraginticentillion
duration is named over-cap (`one
sexquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexquadraginticentillion form
on `--vr-frames`. A sexquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexquadraginticentillion one quectoseconds`,
`one sexquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12120 / 0, SDK
12122 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.299 Septenquadraginticentillion word number durations

A duration component may spell its number
with a septenquadraginticentillion word, "one septenquadraginticentillion"
through "nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
duononagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.298. Even a septenquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenquadraginticentillion
duration is named over-cap (`one
septenquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenquadraginticentillion form
on `--vr-frames`. A septenquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenquadraginticentillion one quectoseconds`,
`one septenquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12128 / 0, SDK
12130 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.300 Octoquadraginticentillion word number durations

A duration component may spell its number
with an octoquadraginticentillion word, "one octoquadraginticentillion"
through "nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
trenonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.299. Even an octoquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoquadraginticentillion
duration is named over-cap (`one
octoquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemquadraginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoquadraginticentillion form
on `--vr-frames`. An octoquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoquadraginticentillion one quectoseconds`,
`one octoquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12136 / 0, SDK
12138 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.301 Novemquadraginticentillion word number durations

A duration component may spell its number
with a novemquadraginticentillion word, "one novemquadraginticentillion"
through "nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
quattuornonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.300. Even a novemquadraginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemquadraginticentillion
duration is named over-cap (`one
novemquadraginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemquadraginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemquadraginticentillion form
on `--vr-frames`. A novemquadraginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemquadraginticentillion one quectoseconds`,
`one novemquadraginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemquadraginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12144 / 0, SDK
12146 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.302 Quinquaginticentillion word number durations

A duration component may spell its number
with a quinquaginticentillion word, "one quinquaginticentillion"
through "nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
quinquenonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.301. Even a quinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquaginticentillion
duration is named over-cap (`one
quinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquaginticentillion form
on `--vr-frames`. A quinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquaginticentillion one quectoseconds`,
`one quinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12152 / 0, SDK
12154 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.303 Unquinquaginticentillion word number durations

A duration component may spell its number
with an unquinquaginticentillion word, "one unquinquaginticentillion"
through "nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
sexnonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.302. Even an unquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unquinquaginticentillion
duration is named over-cap (`one
unquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unquinquaginticentillion form
on `--vr-frames`. An unquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unquinquaginticentillion one quectoseconds`,
`one unquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12160 / 0, SDK
12162 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.304 Duoquinquaginticentillion word number durations

A duration component may spell its number
with a duoquinquaginticentillion word, "one duoquinquaginticentillion"
through "nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
septennonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.303. Even a duoquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoquinquaginticentillion
duration is named over-cap (`one
duoquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trequinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoquinquaginticentillion form
on `--vr-frames`. A duoquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoquinquaginticentillion one quectoseconds`,
`one duoquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12168 / 0, SDK
12170 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.305 Trequinquaginticentillion word number durations

A duration component may spell its number
with a trequinquaginticentillion word, "one trequinquaginticentillion"
through "nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
octononagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.304. Even a trequinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trequinquaginticentillion
duration is named over-cap (`one
trequinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trequinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trequinquaginticentillion form
on `--vr-frames`. A trequinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trequinquaginticentillion one quectoseconds`,
`one trequinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trequinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12176 / 0, SDK
12178 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.306 Quattuorquinquaginticentillion word number durations

A duration component may spell its number
with a quattuorquinquaginticentillion word, "one quattuorquinquaginticentillion"
through "nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemnonagintillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.305. Even a quattuorquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorquinquaginticentillion
duration is named over-cap (`one
quattuorquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquequinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorquinquaginticentillion form
on `--vr-frames`. A quattuorquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorquinquaginticentillion one quectoseconds`,
`one quattuorquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12184 / 0, SDK
12186 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.307 Quinquequinquaginticentillion word number durations

A duration component may spell its number
with a quinquequinquaginticentillion word, "one quinquequinquaginticentillion"
through "nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
centillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.306. Even a quinquequinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquequinquaginticentillion
duration is named over-cap (`one
quinquequinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquequinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquequinquaginticentillion form
on `--vr-frames`. A quinquequinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquequinquaginticentillion one quectoseconds`,
`one quinquequinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquequinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12192 / 0, SDK
12194 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.308 Sexquinquaginticentillion word number durations

A duration component may spell its number
with a sexquinquaginticentillion word, "one sexquinquaginticentillion"
through "nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
uncentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.307. Even a sexquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexquinquaginticentillion
duration is named over-cap (`one
sexquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexquinquaginticentillion form
on `--vr-frames`. A sexquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexquinquaginticentillion one quectoseconds`,
`one sexquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12200 / 0, SDK
12202 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.309 Septenquinquaginticentillion word number durations

A duration component may spell its number
with a septenquinquaginticentillion word, "one septenquinquaginticentillion"
through "nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
duocentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.308. Even a septenquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenquinquaginticentillion
duration is named over-cap (`one
septenquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenquinquaginticentillion form
on `--vr-frames`. A septenquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenquinquaginticentillion one quectoseconds`,
`one septenquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12208 / 0, SDK
12210 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.310 Octoquinquaginticentillion word number durations

A duration component may spell its number
with an octoquinquaginticentillion word, "one octoquinquaginticentillion"
through "nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
trecentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.309. Even an octoquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoquinquaginticentillion
duration is named over-cap (`one
octoquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemquinquaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoquinquaginticentillion form
on `--vr-frames`. An octoquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoquinquaginticentillion one quectoseconds`,
`one octoquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12216 / 0, SDK
12218 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.311 Novemquinquaginticentillion word number durations

A duration component may spell its number
with a novemquinquaginticentillion word, "one novemquinquaginticentillion"
through "nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
quattuorcentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.310. Even a novemquinquaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemquinquaginticentillion
duration is named over-cap (`one
novemquinquaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemquinquaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemquinquaginticentillion form
on `--vr-frames`. A novemquinquaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemquinquaginticentillion one quectoseconds`,
`one novemquinquaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemquinquaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12224 / 0, SDK
12226 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.312 Sexaginticentillion word number durations

A duration component may spell its number
with a sexaginticentillion word, "one sexaginticentillion"
through "nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
quinquecentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.311. Even a sexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexaginticentillion
duration is named over-cap (`one
sexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unsexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexaginticentillion form
on `--vr-frames`. A sexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexaginticentillion one quectoseconds`,
`one sexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12232 / 0, SDK
12234 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.313 Unsexaginticentillion word number durations

A duration component may spell its number
with an unsexaginticentillion word, "one unsexaginticentillion"
through "nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
sexcentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.312. Even an unsexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unsexaginticentillion
duration is named over-cap (`one
unsexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unsexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duosexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unsexaginticentillion form
on `--vr-frames`. An unsexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unsexaginticentillion one quectoseconds`,
`one unsexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unsexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12240 / 0, SDK
12242 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.314 Duosexaginticentillion word number durations

A duration component may spell its number
with a duosexaginticentillion word, "one duosexaginticentillion"
through "nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
septencentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.313. Even a duosexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duosexaginticentillion
duration is named over-cap (`one
duosexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duosexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one tresexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duosexaginticentillion form
on `--vr-frames`. A duosexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duosexaginticentillion one quectoseconds`,
`one duosexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duosexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12248 / 0, SDK
12250 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.315 Tresexaginticentillion word number durations

A duration component may spell its number
with a tresexaginticentillion word, "one tresexaginticentillion"
through "nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
octocentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.314. Even a tresexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact tresexaginticentillion
duration is named over-cap (`one
tresexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied tresexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorsexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a tresexaginticentillion form
on `--vr-frames`. A tresexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one tresexaginticentillion one quectoseconds`,
`one tresexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one tresexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12256 / 0, SDK
12258 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.316 Quattuorsexaginticentillion word number durations

A duration component may spell its number
with a quattuorsexaginticentillion word, "one quattuorsexaginticentillion"
through "nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemcentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.315. Even a quattuorsexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorsexaginticentillion
duration is named over-cap (`one
quattuorsexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorsexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinquesexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorsexaginticentillion form
on `--vr-frames`. A quattuorsexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorsexaginticentillion one quectoseconds`,
`one quattuorsexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorsexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12264 / 0, SDK
12266 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.317 Quinquesexaginticentillion word number durations

A duration component may spell its number
with a quinquesexaginticentillion word, "one quinquesexaginticentillion"
through "nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
decicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.316. Even a quinquesexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinquesexaginticentillion
duration is named over-cap (`one
quinquesexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinquesexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexsexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinquesexaginticentillion form
on `--vr-frames`. A quinquesexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinquesexaginticentillion one quectoseconds`,
`one quinquesexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinquesexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12272 / 0, SDK
12274 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.318 Sexsexaginticentillion word number durations

A duration component may spell its number
with a sexsexaginticentillion word, "one sexsexaginticentillion"
through "nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
undecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.317. Even a sexsexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexsexaginticentillion
duration is named over-cap (`one
sexsexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexsexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septensexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexsexaginticentillion form
on `--vr-frames`. A sexsexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexsexaginticentillion one quectoseconds`,
`one sexsexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexsexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12280 / 0, SDK
12282 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.319 Septensexaginticentillion word number durations

A duration component may spell its number
with a septensexaginticentillion word, "one septensexaginticentillion"
through "nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
duodecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.318. Even a septensexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septensexaginticentillion
duration is named over-cap (`one
septensexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septensexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octosexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septensexaginticentillion form
on `--vr-frames`. A septensexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septensexaginticentillion one quectoseconds`,
`one septensexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septensexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12288 / 0, SDK
12290 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.320 Octosexaginticentillion word number durations

A duration component may spell its number
with an octosexaginticentillion word, "one octosexaginticentillion"
through "nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
tredecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.319. Even an octosexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octosexaginticentillion
duration is named over-cap (`one
octosexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octosexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemsexaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octosexaginticentillion form
on `--vr-frames`. An octosexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octosexaginticentillion one quectoseconds`,
`one octosexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octosexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12296 / 0, SDK
12298 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.321 Novemsexaginticentillion word number durations

A duration component may spell its number
with a novemsexaginticentillion word, "one novemsexaginticentillion"
through "nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
quattuordecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.320. Even a novemsexaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemsexaginticentillion
duration is named over-cap (`one
novemsexaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemsexaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemsexaginticentillion form
on `--vr-frames`. A novemsexaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemsexaginticentillion one quectoseconds`,
`one novemsexaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemsexaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12304 / 0, SDK
12306 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.322 Septuaginticentillion word number durations

A duration component may spell its number
with a septuaginticentillion word, "one septuaginticentillion"
through "nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
quinquadecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.321. Even a septuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septuaginticentillion
duration is named over-cap (`one
septuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septuaginticentillion form
on `--vr-frames`. A septuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septuaginticentillion one quectoseconds`,
`one septuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12312 / 0, SDK
12314 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.323 Unseptuaginticentillion word number durations

A duration component may spell its number
with an unseptuaginticentillion word, "one unseptuaginticentillion"
through "nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
sexdecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.322. Even an unseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unseptuaginticentillion
duration is named over-cap (`one
unseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duoseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unseptuaginticentillion form
on `--vr-frames`. An unseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unseptuaginticentillion one quectoseconds`,
`one unseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12320 / 0, SDK
12322 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.324 Duoseptuaginticentillion word number durations

A duration component may spell its number
with a duoseptuaginticentillion word, "one duoseptuaginticentillion"
through "nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
septendecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.323. Even a duoseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duoseptuaginticentillion
duration is named over-cap (`one
duoseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duoseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one treseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duoseptuaginticentillion form
on `--vr-frames`. A duoseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duoseptuaginticentillion one quectoseconds`,
`one duoseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duoseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12328 / 0, SDK
12330 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.325 Treseptuaginticentillion word number durations

A duration component may spell its number
with a treseptuaginticentillion word, "one treseptuaginticentillion"
through "nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
octodecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.324. Even a treseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact treseptuaginticentillion
duration is named over-cap (`one
treseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied treseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuorseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a treseptuaginticentillion form
on `--vr-frames`. A treseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one treseptuaginticentillion one quectoseconds`,
`one treseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one treseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12336 / 0, SDK
12338 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.326 Quattuorseptuaginticentillion word number durations

A duration component may spell its number
with a quattuorseptuaginticentillion word, "one quattuorseptuaginticentillion"
through "nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecicentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.325. Even a quattuorseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuorseptuaginticentillion
duration is named over-cap (`one
quattuorseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuorseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinqueseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuorseptuaginticentillion form
on `--vr-frames`. A quattuorseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuorseptuaginticentillion one quectoseconds`,
`one quattuorseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuorseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12344 / 0, SDK
12346 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.327 Quinqueseptuaginticentillion word number durations

A duration component may spell its number
with a quinqueseptuaginticentillion word, "one quinqueseptuaginticentillion"
through "nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
viginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.326. Even a quinqueseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinqueseptuaginticentillion
duration is named over-cap (`one
quinqueseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinqueseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinqueseptuaginticentillion form
on `--vr-frames`. A quinqueseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinqueseptuaginticentillion one quectoseconds`,
`one quinqueseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinqueseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12352 / 0, SDK
12354 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.328 Sexseptuaginticentillion word number durations

A duration component may spell its number
with a sexseptuaginticentillion word, "one sexseptuaginticentillion"
through "nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
unviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.327. Even a sexseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexseptuaginticentillion
duration is named over-cap (`one
sexseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexseptuaginticentillion form
on `--vr-frames`. A sexseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexseptuaginticentillion one quectoseconds`,
`one sexseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12360 / 0, SDK
12362 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.329 Septenseptuaginticentillion word number durations

A duration component may spell its number
with a septenseptuaginticentillion word, "one septenseptuaginticentillion"
through "nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
duoviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.328. Even a septenseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenseptuaginticentillion
duration is named over-cap (`one
septenseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenseptuaginticentillion form
on `--vr-frames`. A septenseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenseptuaginticentillion one quectoseconds`,
`one septenseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12368 / 0, SDK
12370 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.330 Octoseptuaginticentillion word number durations

A duration component may spell its number
with an octoseptuaginticentillion word, "one octoseptuaginticentillion"
through "nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
treviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.329. Even an octoseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoseptuaginticentillion
duration is named over-cap (`one
octoseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemseptuaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoseptuaginticentillion form
on `--vr-frames`. An octoseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoseptuaginticentillion one quectoseconds`,
`one octoseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12376 / 0, SDK
12378 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.331 Novemseptuaginticentillion word number durations

A duration component may spell its number
with a novemseptuaginticentillion word, "one novemseptuaginticentillion"
through "nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
quattuorviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.330. Even a novemseptuaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemseptuaginticentillion
duration is named over-cap (`one
novemseptuaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemseptuaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemseptuaginticentillion form
on `--vr-frames`. A novemseptuaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemseptuaginticentillion one quectoseconds`,
`one novemseptuaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemseptuaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12384 / 0, SDK
12386 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.332 Octoginticentillion word number durations

A duration component may spell its number
with an octoginticentillion word, "one octoginticentillion"
through "nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
quinqueviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.331. Even an octoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octoginticentillion
duration is named over-cap (`one
octoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unoctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octoginticentillion form
on `--vr-frames`. An octoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octoginticentillion one quectoseconds`,
`one octoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12392 / 0, SDK
12394 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.333 Unoctoginticentillion word number durations

A duration component may spell its number
with an unoctoginticentillion word, "one unoctoginticentillion"
through "nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
sexviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.332. Even an unoctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unoctoginticentillion
duration is named over-cap (`one
unoctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unoctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duooctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unoctoginticentillion form
on `--vr-frames`. An unoctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unoctoginticentillion one quectoseconds`,
`one unoctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unoctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12400 / 0, SDK
12402 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.334 Duooctoginticentillion word number durations

A duration component may spell its number
with a duooctoginticentillion word, "one duooctoginticentillion"
through "nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
septenviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.333. Even a duooctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duooctoginticentillion
duration is named over-cap (`one
duooctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duooctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one treoctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duooctoginticentillion form
on `--vr-frames`. A duooctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duooctoginticentillion one quectoseconds`,
`one duooctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duooctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12408 / 0, SDK
12410 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.335 Treoctoginticentillion word number durations

A duration component may spell its number
with a treoctoginticentillion word, "one treoctoginticentillion"
through "nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
octoviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.334. Even a treoctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact treoctoginticentillion
duration is named over-cap (`one
treoctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied treoctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuoroctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a treoctoginticentillion form
on `--vr-frames`. A treoctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one treoctoginticentillion one quectoseconds`,
`one treoctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one treoctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12416 / 0, SDK
12418 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.336 Quattuoroctoginticentillion word number durations

A duration component may spell its number
with a quattuoroctoginticentillion word, "one quattuoroctoginticentillion"
through "nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemviginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.335. Even a quattuoroctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quattuoroctoginticentillion
duration is named over-cap (`one
quattuoroctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quattuoroctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quinqueoctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quattuoroctoginticentillion form
on `--vr-frames`. A quattuoroctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quattuoroctoginticentillion one quectoseconds`,
`one quattuoroctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quattuoroctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12424 / 0, SDK
12426 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.337 Quinqueoctoginticentillion word number durations

A duration component may spell its number
with a quinqueoctoginticentillion word, "one quinqueoctoginticentillion"
through "nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
triginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.336. Even a quinqueoctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact quinqueoctoginticentillion
duration is named over-cap (`one
quinqueoctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied quinqueoctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one sexoctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a quinqueoctoginticentillion form
on `--vr-frames`. A quinqueoctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one quinqueoctoginticentillion one quectoseconds`,
`one quinqueoctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one quinqueoctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12432 / 0, SDK
12434 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.338 Sexoctoginticentillion word number durations

A duration component may spell its number
with a sexoctoginticentillion word, "one sexoctoginticentillion"
through "nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
untriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.337. Even a sexoctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact sexoctoginticentillion
duration is named over-cap (`one
sexoctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied sexoctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one septenoctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a sexoctoginticentillion form
on `--vr-frames`. A sexoctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one sexoctoginticentillion one quectoseconds`,
`one sexoctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one sexoctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12440 / 0, SDK
12442 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.339 Septenoctoginticentillion word number durations

A duration component may spell its number
with a septenoctoginticentillion word, "one septenoctoginticentillion"
through "nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
duotriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.338. Even a septenoctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact septenoctoginticentillion
duration is named over-cap (`one
septenoctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied septenoctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one octooctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a septenoctoginticentillion form
on `--vr-frames`. A septenoctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one septenoctoginticentillion one quectoseconds`,
`one septenoctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one septenoctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12448 / 0, SDK
12450 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.340 Octooctoginticentillion word number durations

A duration component may spell its number
with an octooctoginticentillion word, "one octooctoginticentillion"
through "nine hundred ninety-nine
octooctoginticentillion nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
tretriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.339. Even an octooctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact octooctoginticentillion
duration is named over-cap (`one
octooctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied octooctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one novemoctoginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an octooctoginticentillion form
on `--vr-frames`. An octooctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one octooctoginticentillion one quectoseconds`,
`one octooctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one octooctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12456 / 0, SDK
12458 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.341 Novemoctoginticentillion word number durations

A duration component may spell its number
with a novemoctoginticentillion word, "one novemoctoginticentillion"
through "nine hundred ninety-nine
novemoctoginticentillion nine hundred ninety-nine
octooctoginticentillion nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
quattuortriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.340. Even a novemoctoginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact novemoctoginticentillion
duration is named over-cap (`one
novemoctoginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied novemoctoginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one nonaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a novemoctoginticentillion form
on `--vr-frames`. A novemoctoginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one novemoctoginticentillion one quectoseconds`,
`one novemoctoginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one novemoctoginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12464 / 0, SDK
12466 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.342 Nonaginticentillion word number durations

A duration component may spell its number
with a nonaginticentillion word, "one nonaginticentillion"
through "nine hundred ninety-nine
nonaginticentillion nine hundred ninety-nine
novemoctoginticentillion nine hundred ninety-nine
octooctoginticentillion nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
quinquetriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.341. Even a nonaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact nonaginticentillion
duration is named over-cap (`one
nonaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied nonaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one unnonaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a nonaginticentillion form
on `--vr-frames`. A nonaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one nonaginticentillion one quectoseconds`,
`one nonaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one nonaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12472 / 0, SDK
12474 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.343 Unnonaginticentillion word number durations

A duration component may spell its number
with an unnonaginticentillion word, "one unnonaginticentillion"
through "nine hundred ninety-nine
unnonaginticentillion nine hundred ninety-nine
nonaginticentillion nine hundred ninety-nine
novemoctoginticentillion nine hundred ninety-nine
octooctoginticentillion nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
sextriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.342. Even an unnonaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact unnonaginticentillion
duration is named over-cap (`one
unnonaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied unnonaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one duononaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does an unnonaginticentillion form
on `--vr-frames`. An unnonaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one unnonaginticentillion one quectoseconds`,
`one unnonaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one unnonaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12480 / 0, SDK
12482 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.344 Duononaginticentillion word number durations

A duration component may spell its number
with a duononaginticentillion word, "one duononaginticentillion"
through "nine hundred ninety-nine
duononaginticentillion nine hundred ninety-nine
unnonaginticentillion nine hundred ninety-nine
nonaginticentillion nine hundred ninety-nine
novemoctoginticentillion nine hundred ninety-nine
octooctoginticentillion nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
septentriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.343. Even a duononaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact duononaginticentillion
duration is named over-cap (`one
duononaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied duononaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one trenonaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a duononaginticentillion form
on `--vr-frames`. A duononaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one duononaginticentillion one quectoseconds`,
`one duononaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one duononaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12488 / 0, SDK
12490 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

### M19.345 Trenonaginticentillion word number durations

A duration component may spell its number
with a trenonaginticentillion word, "one trenonaginticentillion"
through "nine hundred ninety-nine
trenonaginticentillion nine hundred ninety-nine
duononaginticentillion nine hundred ninety-nine
unnonaginticentillion nine hundred ninety-nine
nonaginticentillion nine hundred ninety-nine
novemoctoginticentillion nine hundred ninety-nine
octooctoginticentillion nine hundred ninety-nine
septenoctoginticentillion nine hundred ninety-nine
sexoctoginticentillion nine hundred ninety-nine
quinqueoctoginticentillion nine hundred ninety-nine
quattuoroctoginticentillion nine hundred ninety-nine
treoctoginticentillion nine hundred ninety-nine
duooctoginticentillion nine hundred ninety-nine
unoctoginticentillion nine hundred ninety-nine
octoginticentillion nine hundred ninety-nine
novemseptuaginticentillion nine hundred ninety-nine
octoseptuaginticentillion nine hundred ninety-nine
septenseptuaginticentillion nine hundred ninety-nine
sexseptuaginticentillion nine hundred ninety-nine
quinqueseptuaginticentillion nine hundred ninety-nine
quattuorseptuaginticentillion nine hundred ninety-nine
treseptuaginticentillion nine hundred ninety-nine
duoseptuaginticentillion nine hundred ninety-nine
unseptuaginticentillion nine hundred ninety-nine
septuaginticentillion nine hundred ninety-nine
novemsexaginticentillion nine hundred ninety-nine
octosexaginticentillion nine hundred ninety-nine
septensexaginticentillion nine hundred ninety-nine
sexsexaginticentillion nine hundred ninety-nine
quinquesexaginticentillion nine hundred ninety-nine
quattuorsexaginticentillion nine hundred ninety-nine
tresexaginticentillion nine hundred ninety-nine
duosexaginticentillion nine hundred ninety-nine
unsexaginticentillion nine hundred ninety-nine
sexaginticentillion nine hundred ninety-nine
novemquinquaginticentillion nine hundred ninety-nine
octoquinquaginticentillion nine hundred ninety-nine
septenquinquaginticentillion nine hundred ninety-nine
sexquinquaginticentillion nine hundred ninety-nine
quinquequinquaginticentillion nine hundred ninety-nine
quattuorquinquaginticentillion nine hundred ninety-nine
trequinquaginticentillion nine hundred ninety-nine
duoquinquaginticentillion nine hundred ninety-nine
unquinquaginticentillion nine hundred ninety-nine
quinquaginticentillion nine hundred ninety-nine
novemquadraginticentillion nine hundred ninety-nine
octoquadraginticentillion nine hundred ninety-nine
septenquadraginticentillion nine hundred ninety-nine
sexquadraginticentillion nine hundred ninety-nine
quinquequadraginticentillion nine hundred ninety-nine
quattuorquadraginticentillion nine hundred ninety-nine
trequadraginticentillion nine hundred ninety-nine
duoquadraginticentillion nine hundred ninety-nine
unquadraginticentillion nine hundred ninety-nine
quadraginticentillion nine hundred ninety-nine
novemtriginticentillion nine hundred ninety-nine
octotriginticentillion nine hundred ninety-nine
novemdecillion nine hundred ninety-nine
octodecillion nine hundred ninety-nine
septendecillion nine hundred ninety-nine
sexdecillion nine hundred ninety-nine
quindecillion nine hundred ninety-nine
quattuordecillion nine hundred ninety-nine
tredecillion nine hundred ninety-nine
duodecillion nine hundred ninety-nine
undecillion nine hundred ninety-nine
decillion nine hundred ninety-nine
nonillion nine hundred ninety-nine
octillion nine hundred ninety-nine
septillion nine hundred ninety-nine
sextillion nine hundred ninety-nine
quintillion nine hundred ninety-nine
quadrillion nine hundred ninety-nine
trillion nine hundred ninety-nine
billion nine hundred ninety-nine
million nine hundred ninety-nine
thousand nine hundred ninety-nine",
extending M19.344. Even a trenonaginticentillion
quectoseconds is 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
either cap, so every exact trenonaginticentillion
duration is named over-cap (`one
trenonaginticentillion quectoseconds`) instead of a
not-a-count fallback; malformed forms
(no unit, glued, doubled, bare or
mis-multiplied trenonaginticentillion, zero/bare-
hundred/article/missing remainder,
doubled/spaced hyphen, hyphen before
the remainder, `one quattuornonaginticentillion
quectoseconds`, `half a minute`) stay
not-a-count, as does a trenonaginticentillion form
on `--vr-frames`. A trenonaginticentillion value
overflows uint64_t, so it is carried
as an exact digit string; a remainder
breaking whole-millisecond exactness
(`one trenonaginticentillion one quectoseconds`,
`one trenonaginticentillion one rontoseconds`)
stays not-a-count, never saturating
into over-cap. Usage text names it.
Console `--vr-seconds=one trenonaginticentillion
quectoseconds` exercised locally
(named over-cap).

8 new harness checks (stub 12496 / 0, SDK
12498 / 0)
UNVERIFIED-ON-HEADSET /
UNVERIFIED-AGAINST-REAL-DLL stand.

## What CI does not prove

- No OpenXR *runtime* on the runner: the real probe
  runs and answers honestly absent there. The uploaded
  executable opens the mirror window and says no
  runtime / not linked; it does not fake either. On a
  PC with a Rift runtime the same build probes it for
  real — that run is still owed.
- No Rift, no Touch controllers, no real
  `linkpoint_base.dll`: UNVERIFIED-ON-HEADSET and
  UNVERIFIED-AGAINST-REAL-DLL stand until a hardware
  run. The Filament seam (M2) compiles and links in
  the filament-windows job (M19.23), but Engine
  creation and rendering into OpenXR images remain
  unexercised without a Vulkan device and runtime.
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
