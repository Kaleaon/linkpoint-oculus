// xr_swapchain_clear_probe.cpp — see
// xr_swapchain_clear_probe.h.
//
// Pure half shared by both builds. The live half rides the
// M19.14 locate-views probe: inputs validated in the begun
// frame (M19.16), then the M19.17 write in the frame leg's
// acquired-images observer — after acquire+wait, before
// release. Vulkan command entry points are resolved from the
// dynamically loaded loader (no Vulkan headers, the
// established pattern); every entry point is resolved before
// anything is created, and the submit fence is waited
// (bounded) before the observer returns.
#include "linkpoint_oculus/xr_swapchain_clear_probe.h"

#include <cmath>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace lpoculus {

XrSwapchainClearInputs build_xr_swapchain_clear_inputs(
    void* vk_device, void* vk_queue,
    int32_t graphics_queue_family, uint64_t usage_flags,
    int64_t format,
    const std::vector<std::vector<void*>>& images,
    const std::vector<SwapchainEyeInputs>& eyes,
    const float clear_color[4]) {
    XrSwapchainClearInputs inputs;
    inputs.vk_device = vk_device;
    inputs.vk_queue = vk_queue;
    inputs.graphics_queue_family = graphics_queue_family;
    inputs.usage_flags = usage_flags;
    inputs.format = format;
    inputs.images = images;
    for (int channel = 0; channel < 4; ++channel)
        inputs.clear_color[channel] = clear_color[channel];

    if (vk_device == nullptr)
        inputs.blockers.push_back(
            "no VkDevice for the swapchain clear");
    if (vk_queue == nullptr)
        inputs.blockers.push_back(
            "no VkQueue for the swapchain clear");
    if (graphics_queue_family == kNoQueueFamily)
        inputs.blockers.push_back(
            "no graphics queue family for the clear command "
            "pool");
    if ((usage_flags & kSwapchainUsageColorAttachmentBit) == 0)
        inputs.blockers.push_back(
            "swapchains created without colour-attachment "
            "usage");
    if ((usage_flags & kSwapchainUsageTransferDstBit) == 0)
        inputs.blockers.push_back(
            "swapchains created without transfer-dst usage "
            "(vkCmdClearColorImage is a transfer write)");
    if (format == kNoFormat)
        inputs.blockers.push_back(
            "no swapchain format chosen for the clear");
    if (images.size() != 2) {
        inputs.blockers.push_back(
            "expected swapchain images for 2 eyes, got " +
            std::to_string(images.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye) {
            const std::string name =
                "eye " + std::to_string(eye) + " ";
            if (images[eye].empty())
                inputs.blockers.push_back(
                    name + "swapchain has no image handles");
            for (size_t i = 0; i < images[eye].size(); ++i) {
                if (images[eye][i] == nullptr) {
                    inputs.blockers.push_back(
                        name + "image " + std::to_string(i) +
                        " handle is null");
                    continue;
                }
                // One VkImage in two slots would clear the
                // same image twice and leave another
                // unwritten; name it instead.
                for (size_t other_eye = 0; other_eye < 2;
                     ++other_eye)
                    for (size_t j = 0;
                         j < images[other_eye].size(); ++j)
                        if ((other_eye != eye || j != i) &&
                            images[other_eye][j] ==
                                images[eye][i]) {
                            inputs.blockers.push_back(
                                name + "image " +
                                std::to_string(i) +
                                " handle is repeated");
                            other_eye = 2;
                            break;
                        }
            }
        }
    }
    if (eyes.size() != 2) {
        inputs.blockers.push_back(
            "expected 2 swapchain extents for the clear, got " +
            std::to_string(eyes.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye)
            if (eyes[eye].width == 0 || eyes[eye].height == 0)
                inputs.blockers.push_back(
                    "eye " + std::to_string(eye) +
                    " swapchain extent is zero");
    }
    for (int channel = 0; channel < 4; ++channel) {
        const float value = clear_color[channel];
        if (!std::isfinite(value) || value < 0.0f ||
            value > 1.0f) {
            inputs.blockers.push_back(
                "clear colour channel " +
                std::to_string(channel) +
                " is not finite in [0,1]");
            break;
        }
    }
    return inputs;
}

XrSwapchainClearWritePlan build_xr_swapchain_clear_write_plan(
    const XrSwapchainClearInputs& inputs,
    const std::vector<uint32_t>& acquired_indices) {
    XrSwapchainClearWritePlan plan;
    plan.acquired_indices = acquired_indices;
    if (!inputs.ready()) {
        plan.blockers = inputs.blockers;
        return plan;
    }
    if (acquired_indices.size() != 2) {
        plan.blockers.push_back(
            "expected acquired image indices for 2 eyes, got " +
            std::to_string(acquired_indices.size()));
        return plan;
    }
    for (size_t eye = 0; eye < 2; ++eye) {
        const uint32_t index = acquired_indices[eye];
        if (index >= inputs.images[eye].size()) {
            plan.blockers.push_back(
                "eye " + std::to_string(eye) +
                " acquired image index " +
                std::to_string(index) +
                " is outside its " +
                std::to_string(inputs.images[eye].size()) +
                " enumerated images");
            continue;
        }
        plan.images.push_back(inputs.images[eye][index]);
    }
    if (plan.images.size() == 2 &&
        plan.images[0] == plan.images[1])
        plan.blockers.push_back(
            "both eyes acquired the same VkImage handle");
    return plan;
}

std::string xr_swapchain_clear_summary(
    const XrSwapchainClearProbe& probe) {
    if (probe.images_cleared == 2 && probe.fence_signalled) {
        std::string out =
            "OpenXR swapchain clear completed (probe): 2 "
            "images cleared";
        if (probe.acquired_indices.size() == 2)
            out += " (indices " +
                   std::to_string(probe.acquired_indices[0]) +
                   "/" +
                   std::to_string(probe.acquired_indices[1]) +
                   ", queue family " +
                   std::to_string(
                       probe.graphics_queue_family) +
                   ")";
        out +=
            ", fence signalled, zero layers submitted by the "
            "standalone clear leg";
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.write_attempted || probe.attempted) {
        if (probe.inputs_ready && !probe.write_attempted) {
            std::string out =
                "OpenXR swapchain clear inputs ready (probe): "
                "VkDevice + queue family " +
                std::to_string(probe.graphics_queue_family);
            if (probe.images_per_eye.size() == 2)
                out += ", images " +
                       std::to_string(
                           probe.images_per_eye[0]) +
                       "/" +
                       std::to_string(
                           probe.images_per_eye[1]);
            out +=
                ", transfer-dst usage, not cleared (no "
                "acquired pair this frame)";
            if (!probe.reason.empty())
                out += "; " + probe.reason;
            return out;
        }
        std::string out =
            "OpenXR swapchain clear failed: " +
            (probe.reason.empty()
                 ? std::string("clear inputs not ready")
                 : probe.reason);
        if (probe.vk_result_reported)
            out += " (VkResult " +
                   std::to_string(probe.vk_result) + ")";
        return out;
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR swapchain clear not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR swapchain clear not attempted: " +
               probe.reason;
    return "OpenXR swapchain clear not attempted: " +
           xr_locate_views_summary(probe.locate_probe);
}

namespace {

constexpr int32_t kVkSuccess = 0;
constexpr int32_t kVkTimeout = 2;

// Opaque handles; only ever passed back to the loader.
using CreateCommandPoolFn =
    int32_t (*)(void*, const VkCommandPoolCreateInfoMirror*,
                const void*, void**);
using DestroyCommandPoolFn = void (*)(void*, void*, const void*);
using AllocateCommandBuffersFn =
    int32_t (*)(void*, const VkCommandBufferAllocateInfoMirror*,
                void**);
using FreeCommandBuffersFn =
    void (*)(void*, void*, uint32_t, void* const*);
using BeginCommandBufferFn =
    int32_t (*)(void*, const VkCommandBufferBeginInfoMirror*);
using EndCommandBufferFn = int32_t (*)(void*);
using CmdPipelineBarrierFn =
    void (*)(void*, uint32_t, uint32_t, uint32_t, uint32_t,
             const void*, uint32_t, const void*, uint32_t,
             const VkImageMemoryBarrierMirror*);
using CmdClearColorImageFn =
    void (*)(void*, void*, int32_t,
             const VkClearColorValueMirror*, uint32_t,
             const VkImageSubresourceRangeMirror*);
using CreateFenceFn = int32_t (*)(void*,
                                  const VkFenceCreateInfoMirror*,
                                  const void*, void**);
using DestroyFenceFn = void (*)(void*, void*, const void*);
using QueueSubmitFn = int32_t (*)(void*, uint32_t,
                                  const VkSubmitInfoMirror*,
                                  void*);
using WaitForFencesFn =
    int32_t (*)(void*, uint32_t, void* const*, uint32_t,
                uint64_t);

void* open_library(const std::string& path, std::string* error) {
#if defined(_WIN32)
    const std::wstring wpath(path.begin(), path.end());
    HMODULE h = LoadLibraryW(wpath.c_str());
    if (!h && error) *error = "LoadLibrary(" + path + ") failed";
    return static_cast<void*>(h);
#else
    void* h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h && error) {
        const char* dl = dlerror();  // once — second is NULL
        *error = dl ? dl : "dlopen(" + path + ") failed";
    }
    return h;
#endif
}

void* resolve(void* handle, const char* name) {
#if defined(_WIN32)
    return reinterpret_cast<void*>(
        GetProcAddress(static_cast<HMODULE>(handle), name));
#else
    return dlsym(handle, name);
#endif
}

void close_library(void* handle) {
#if defined(_WIN32)
    if (handle) FreeLibrary(static_cast<HMODULE>(handle));
#else
    if (handle) dlclose(handle);
#endif
}

bool fail(XrSwapchainClearProbe* out, int32_t rc,
          const char* what) {
    out->vk_result_reported = true;
    out->vk_result = rc;
    out->reason = what;
    return false;
}

// Records and submits the clear for the acquired pair and
// waits its fence. Runs inside the frame leg's
// acquired-images observer: release follows immediately on
// return, so nothing here may outlive the call — except on a
// fence timeout, where destroying in-use objects would be
// invalid and the pool/fence are deliberately leaked (named)
// rather than freed under a wedged queue.
void write_clear(const XrSwapchainClearInputs& inputs,
                 const XrSwapchainClearWritePlan& plan,
                 const std::string& loader_path,
                 XrSwapchainClearProbe* out) {
    out->write_attempted = true;
    std::string error;
    void* library = open_library(loader_path, &error);
    if (!library) {
        out->reason = error;
        return;
    }
    struct LibraryGuard {
        void* handle;
        ~LibraryGuard() { close_library(handle); }
    } library_guard{library};

    // Every entry point resolved before anything is created:
    // never create what cannot be destroyed.
    const auto create_pool =
        reinterpret_cast<CreateCommandPoolFn>(
            resolve(library, "vkCreateCommandPool"));
    const auto destroy_pool =
        reinterpret_cast<DestroyCommandPoolFn>(
            resolve(library, "vkDestroyCommandPool"));
    const auto allocate_buffers =
        reinterpret_cast<AllocateCommandBuffersFn>(
            resolve(library, "vkAllocateCommandBuffers"));
    const auto free_buffers =
        reinterpret_cast<FreeCommandBuffersFn>(
            resolve(library, "vkFreeCommandBuffers"));
    const auto begin_buffer =
        reinterpret_cast<BeginCommandBufferFn>(
            resolve(library, "vkBeginCommandBuffer"));
    const auto end_buffer =
        reinterpret_cast<EndCommandBufferFn>(
            resolve(library, "vkEndCommandBuffer"));
    const auto cmd_barrier =
        reinterpret_cast<CmdPipelineBarrierFn>(
            resolve(library, "vkCmdPipelineBarrier"));
    const auto cmd_clear =
        reinterpret_cast<CmdClearColorImageFn>(
            resolve(library, "vkCmdClearColorImage"));
    const auto create_fence = reinterpret_cast<CreateFenceFn>(
        resolve(library, "vkCreateFence"));
    const auto destroy_fence = reinterpret_cast<DestroyFenceFn>(
        resolve(library, "vkDestroyFence"));
    const auto queue_submit = reinterpret_cast<QueueSubmitFn>(
        resolve(library, "vkQueueSubmit"));
    const auto wait_fences = reinterpret_cast<WaitForFencesFn>(
        resolve(library, "vkWaitForFences"));
    const struct {
        const char* name;
        const void* fn;
    } required[] = {
        {"vkCreateCommandPool",
         reinterpret_cast<const void*>(create_pool)},
        {"vkDestroyCommandPool",
         reinterpret_cast<const void*>(destroy_pool)},
        {"vkAllocateCommandBuffers",
         reinterpret_cast<const void*>(allocate_buffers)},
        {"vkFreeCommandBuffers",
         reinterpret_cast<const void*>(free_buffers)},
        {"vkBeginCommandBuffer",
         reinterpret_cast<const void*>(begin_buffer)},
        {"vkEndCommandBuffer",
         reinterpret_cast<const void*>(end_buffer)},
        {"vkCmdPipelineBarrier",
         reinterpret_cast<const void*>(cmd_barrier)},
        {"vkCmdClearColorImage",
         reinterpret_cast<const void*>(cmd_clear)},
        {"vkCreateFence",
         reinterpret_cast<const void*>(create_fence)},
        {"vkDestroyFence",
         reinterpret_cast<const void*>(destroy_fence)},
        {"vkQueueSubmit",
         reinterpret_cast<const void*>(queue_submit)},
        {"vkWaitForFences",
         reinterpret_cast<const void*>(wait_fences)},
    };
    for (const auto& entry : required) {
        if (!entry.fn) {
            out->reason = std::string("Vulkan loader does not "
                                      "export ") +
                          entry.name;
            return;
        }
    }

    void* device = inputs.vk_device;
    void* pool = nullptr;
    VkCommandPoolCreateInfoMirror pool_info;
    pool_info.queue_family_index =
        static_cast<uint32_t>(inputs.graphics_queue_family);
    int32_t rc =
        create_pool(device, &pool_info, nullptr, &pool);
    if (rc != kVkSuccess || !pool) {
        fail(out, rc, "vkCreateCommandPool failed");
        return;
    }
    // From here the pool (and below, the fence) are destroyed
    // on every path except a fence timeout — see header note.
    bool submitted = false;
    bool fence_timed_out = false;
    void* fence = nullptr;
    void* command_buffer = nullptr;
    auto cleanup = [&]() {
        if (fence_timed_out) return;  // leaked, named in reason
        if (fence) destroy_fence(device, fence, nullptr);
        if (command_buffer)
            free_buffers(device, pool, 1, &command_buffer);
        destroy_pool(device, pool, nullptr);
    };

    VkCommandBufferAllocateInfoMirror allocate_info;
    allocate_info.command_pool = pool;
    rc = allocate_buffers(device, &allocate_info,
                          &command_buffer);
    if (rc != kVkSuccess || !command_buffer) {
        fail(out, rc, "vkAllocateCommandBuffers failed");
        cleanup();
        return;
    }
    const VkCommandBufferBeginInfoMirror begin_info;
    rc = begin_buffer(command_buffer, &begin_info);
    if (rc != kVkSuccess) {
        fail(out, rc, "vkBeginCommandBuffer failed");
        cleanup();
        return;
    }
    // UNDEFINED -> TRANSFER_DST_OPTIMAL: contents discarded
    // (the clear overwrites every pixel); xrWaitSwapchainImage
    // already guaranteed the compositor is done with them.
    VkImageMemoryBarrierMirror to_transfer[2];
    for (size_t eye = 0; eye < 2; ++eye) {
        to_transfer[eye].src_access_mask = 0;
        to_transfer[eye].dst_access_mask =
            kVkAccessTransferWriteBit;
        to_transfer[eye].old_layout = plan.barrier_old_layout;
        to_transfer[eye].new_layout = plan.clear_layout;
        to_transfer[eye].image = plan.images[eye];
    }
    cmd_barrier(command_buffer, kVkPipelineStageTopOfPipeBit,
                kVkPipelineStageTransferBit, 0, 0, nullptr, 0,
                nullptr, 2, to_transfer);
    VkClearColorValueMirror clear_value;
    for (int channel = 0; channel < 4; ++channel)
        clear_value.float32[channel] =
            inputs.clear_color[channel];
    const VkImageSubresourceRangeMirror range;
    for (size_t eye = 0; eye < 2; ++eye)
        cmd_clear(command_buffer, plan.images[eye],
                  plan.clear_layout, &clear_value, 1, &range);
    // TRANSFER_DST_OPTIMAL -> COLOR_ATTACHMENT_OPTIMAL, the
    // layout the compositor expects at release; the transfer
    // writes are made available to colour-attachment reads.
    VkImageMemoryBarrierMirror to_colour[2];
    for (size_t eye = 0; eye < 2; ++eye) {
        to_colour[eye].src_access_mask =
            kVkAccessTransferWriteBit;
        to_colour[eye].dst_access_mask =
            kVkAccessColorAttachmentReadBit;
        to_colour[eye].old_layout = plan.clear_layout;
        to_colour[eye].new_layout = plan.release_layout;
        to_colour[eye].image = plan.images[eye];
    }
    cmd_barrier(command_buffer, kVkPipelineStageTransferBit,
                kVkPipelineStageColorAttachmentOutputBit, 0, 0,
                nullptr, 0, nullptr, 2, to_colour);
    rc = end_buffer(command_buffer);
    if (rc != kVkSuccess) {
        fail(out, rc, "vkEndCommandBuffer failed");
        cleanup();
        return;
    }
    const VkFenceCreateInfoMirror fence_info;
    rc = create_fence(device, &fence_info, nullptr, &fence);
    if (rc != kVkSuccess || !fence) {
        fail(out, rc, "vkCreateFence failed");
        cleanup();
        return;
    }
    VkSubmitInfoMirror submit_info;
    submit_info.command_buffer_count = 1;
    submit_info.command_buffers = &command_buffer;
    rc = queue_submit(inputs.vk_queue, 1, &submit_info, fence);
    if (rc != kVkSuccess) {
        fail(out, rc, "vkQueueSubmit failed");
        cleanup();
        return;
    }
    submitted = true;
    rc = wait_fences(device, 1, &fence, 1,
                     kSwapchainClearFenceTimeoutNs);
    if (rc == kVkTimeout) {
        fence_timed_out = true;
        fail(out, rc,
             "clear fence did not signal within 1 s — "
             "command pool/fence deliberately leaked, images "
             "not counted cleared");
        cleanup();
        return;
    }
    if (rc != kVkSuccess) {
        // A wait error other than timeout leaves completion
        // unknown; same leak rule as timeout.
        fence_timed_out = submitted;
        fail(out, rc, "vkWaitForFences failed");
        cleanup();
        return;
    }
    out->fence_signalled = true;
    out->images_cleared = 2;
    cleanup();
}

}  // namespace

XrSwapchainClearProbe probe_xr_swapchain_clear(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrLocatedViewsObserver& extra_located_observer,
    const XrFrameEndLayerProvider& frame_end_provider,
    bool keep_reference_space_alive,
    XrSwapchainClearLiveState* live_state,
    uint32_t max_frames,
    const XrAcquiredImagesObserver& extra_acquired_observer,
    const XrFrameSessionHooks& session_hooks) {
    XrSwapchainClearProbe out;
    // Inputs validated pre-acquire (M19.16) are kept for the
    // acquired-images observer; both observers run inside the
    // same frame, in that order.
    XrSwapchainClearInputs inputs;
    bool inputs_built = false;
    XrLocatedViewsObserver observer =
        [&](const XrFrameLiveHandles& live, void* space,
            const std::vector<ViewMirror>& views) {
        out.attempted = true;
        // M19.19 loop: per-frame truth resets — the submit
        // decision must read this frame's clear, never an
        // earlier frame's fence.
        inputs_built = false;
        out.inputs_ready = false;
        out.images_per_eye.clear();
        out.write_attempted = false;
        out.images_cleared = 0;
        out.fence_signalled = false;
        if (live_state) *live_state = XrSwapchainClearLiveState{};
        inputs = build_xr_swapchain_clear_inputs(
            live.vk_device, live.vk_queue,
            live.graphics_queue_family, live.usage_flags,
            live.format, live.images, live.eyes,
            kSwapchainClearColor);
        inputs_built = true;
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            out.reason = inputs.blockers[0];
            if (inputs.blockers.size() > 1)
                out.reason +=
                    " (+" +
                    std::to_string(
                        inputs.blockers.size() - 1) +
                    " more)";
        } else {
            out.inputs_ready = true;
            out.graphics_queue_family =
                inputs.graphics_queue_family;
            for (const std::vector<void*>& eye : inputs.images)
                out.images_per_eye.push_back(
                    static_cast<uint32_t>(eye.size()));
        }
        if (live_state)
            live_state->inputs_ready = out.inputs_ready;
        // M19.18 builds its layer here whether or not the
        // clear inputs are ready; the submit decision, not
        // this observer, is what blocks an unwritten layer.
        if (extra_located_observer)
            extra_located_observer(live, space, views);
    };
    XrAcquiredImagesObserver acquired_observer =
        [&](const XrFrameLiveHandles& live,
            const std::vector<uint32_t>& acquired_indices) {
        out.acquired_indices = acquired_indices;
        // M19.25: the external writer (Filament frame leg)
        // gets the write window first; if it handled the
        // frame, the clear must not overwrite it. It
        // signals through live_state, so an extra observer
        // without live_state can observe but never
        // suppress.
        if (extra_acquired_observer) {
            extra_acquired_observer(live, acquired_indices);
            if (live_state &&
                live_state->external_write_handled)
                return;
        }
        if (!inputs_built) {
            // Views never validated, so the pre-acquire
            // observer never ran; build from the same live
            // handles rather than skipping the write window.
            out.attempted = true;
            inputs = build_xr_swapchain_clear_inputs(
                live.vk_device, live.vk_queue,
                live.graphics_queue_family, live.usage_flags,
                live.format, live.images, live.eyes,
                kSwapchainClearColor);
            inputs_built = true;
            if (inputs.ready()) {
                out.inputs_ready = true;
                out.graphics_queue_family =
                    inputs.graphics_queue_family;
                for (const std::vector<void*>& eye :
                     inputs.images)
                    out.images_per_eye.push_back(
                        static_cast<uint32_t>(eye.size()));
            }
        }
        const XrSwapchainClearWritePlan plan =
            build_xr_swapchain_clear_write_plan(
                inputs, acquired_indices);
        if (!plan.ready()) {
            out.blockers = plan.blockers;
            out.reason = plan.blockers[0];
            if (plan.blockers.size() > 1)
                out.reason +=
                    " (+" +
                    std::to_string(plan.blockers.size() - 1) +
                    " more)";
            return;
        }
        const std::string loader_path =
            !path.empty() ? path
            : !loader.loader_name.empty()
                ? loader.loader_name
#if defined(_WIN32)
                : "vulkan-1.dll";
#else
                : "libvulkan.so.1";
#endif
        write_clear(inputs, plan, loader_path, &out);
        if (live_state) {
            live_state->inputs_ready = out.inputs_ready;
            live_state->write_attempted = out.write_attempted;
            live_state->fence_signalled = out.fence_signalled;
            live_state->images_cleared = out.images_cleared;
        }
    };
    out.locate_probe = probe_xr_locate_views(
        probe, loader, path, observer, acquired_observer,
        frame_end_provider, keep_reference_space_alive,
        max_frames, session_hooks);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The locate leg stopped before either observer ran;
        // its blockers/reason are the honest clear line too.
        out.blockers = out.locate_probe.blockers;
        out.reason = out.locate_probe.reason;
    }
    return out;
}

}  // namespace lpoculus
