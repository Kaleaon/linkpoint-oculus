// vulkan_loader_probe.h — M19.7: does this machine's Vulkan
// loader actually offer what the M19.6 session plan will ask
// for?
//
// The plan merges the runtime-required instance extensions with
// the shell's additions, but nothing had checked those names
// against the loader that vkCreateInstance will run on: a
// missing instance extension is exactly the opaque
// VK_ERROR_EXTENSION_NOT_PRESENT M2 would otherwise meet first
// on a headset PC. This module dynamically loads the system
// Vulkan loader (vulkan-1.dll on Windows, libvulkan.so.1
// elsewhere — no Vulkan headers, no link-time dependency, the
// base_bridge pattern), asks it for its instance API version
// and its instance extension list, and evaluates a plan
// against the answer, naming every gap.
//
// Reporting only: no VkInstance is created. Device extensions
// cannot be checked here — they belong to a physical device,
// which only exists once an instance does (the next leg).
// Absence is honest: no loader, or a loader missing the
// enumeration entry points, is named in `reason`, never
// papered over with an assumed capability list.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/vulkan_session_plan.h"

namespace lpoculus {

struct VulkanLoaderProbe {
    // The loader library opened and both enumeration entry
    // points resolved. False = see reason; every other field
    // is then unreported, never guessed.
    bool loader_present = false;
    // Library name that was opened (or attempted).
    std::string loader_name;
    // vkEnumerateInstanceVersion answered. A loader too old
    // to export it is a Vulkan 1.0 loader by spec: version
    // fields then read 1.0.0 with this flag false, so "1.0
    // because ancient" never reads as "1.0 reported".
    bool version_reported = false;
    uint32_t api_major = 0;
    uint32_t api_minor = 0;
    uint32_t api_patch = 0;
    // vkEnumerateInstanceExtensionProperties answered (an
    // empty list is an answer; unreported is not).
    bool instance_extensions_reported = false;
    std::vector<std::string> instance_extensions;
    // Why the loader is absent/unusable, or empty when present.
    std::string reason;
};

// Opens the Vulkan loader (default system name when `path` is
// empty; an explicit path exists for the harness's honesty
// check) and enumerates version + instance extensions,
// bounded two-call like the M19.5 lists. The library is closed
// before returning — this probe keeps no handle, because M2's
// instance leg will load it again and own it.
VulkanLoaderProbe probe_vulkan_loader(const std::string& path = "");

// The subset of `required` the loader does not offer, in
// required order. When the extension list was never reported
// every required name counts as missing — unreported is not
// "probably fine".
std::vector<std::string> missing_instance_extensions(
    const VulkanLoaderProbe& loader,
    const std::vector<std::string>& required);

// Evaluates a session plan against the loader: every reason
// vkCreateInstance with the plan's inputs would fail on this
// machine, in loader, version, extension order. An absent
// loader names only itself (stale fields are never evaluated).
// A loader whose API version is below the plan's requested
// version blocks by both numbers. Each missing instance
// extension is named. Empty = the loader side of instance
// creation is clear (device extensions and the physical
// device remain the next leg's question).
std::vector<std::string> evaluate_plan_against_loader(
    const VulkanSessionPlan& plan, const VulkanLoaderProbe& loader);

// One human line for the mirror status area / console, e.g.
// "Vulkan loader 1.3.275, 24 instance extensions" or "Vulkan
// loader absent: <reason>".
std::string vulkan_loader_summary(const VulkanLoaderProbe& loader);

}  // namespace lpoculus
