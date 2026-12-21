// filament_swapchain_registry.h — M19.21: the per-eye
// swapchain state machine behind the custom Filament
// VulkanPlatform (filament_platform.h).
//
// M19.20 settled the seam and pinned the subclass shape,
// but every swapchain override still answered failure/null.
// The Engine leg needs the real behaviour, and most of it
// is pure state that does not need Filament headers to
// prove: which eye a Filament swapchain wraps, which image
// index the shell acquired from OpenXR for that eye, that
// Filament's acquire() hands back exactly that index once,
// that present() names the same index and then clears it
// (presentation itself is xrEndFrame, owned by the shell),
// that a stale/destroyed handle never works again, and
// that an OpenXR swapchain recreation surfaces as
// hasResized/recreate instead of Filament rendering into
// images the runtime replaced.
//
// This registry is that state machine, always compiled and
// harness-tested. XrFilamentPlatform (compiled only when
// Filament is linked) is a thin translation layer over it:
// createSwapChain takes an XrFilamentEyeToken as the
// native-window pointer, getSwapChainBundle copies the
// registry bundle into Filament's SwapChainBundle, acquire
// fills ImageSyncData from the registry decision (image
// ready semaphore null — the shell already waited
// xrWaitSwapchainImage before recording the index), and
// present records the finished-drawing semaphore for the
// shell to wait before it releases the image and ends the
// frame.
//
// Threading: set_shell_acquired runs on the shell frame
// thread; the platform overrides run on Filament's backend
// thread. Every registry method takes the internal mutex,
// so the hand-off is safe without either side holding a
// lock across a Vulkan/OpenXR call.
//
// No Engine is created here and Filament is still not
// linked into the build (the M19.20 source-build finding
// stands). UNVERIFIED-ON-HEADSET /
// UNVERIFIED-AGAINST-REAL-DLL stand.
#pragma once

#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_seam_probe.h"

namespace lpoculus {

// Passed as the native-window pointer to Filament's
// createSwapChain: there is no window, so the token names
// which eye's OpenXR swapchain the Filament swapchain
// wraps. The shell keeps one token per eye alive for the
// Engine's lifetime.
struct XrFilamentEyeToken {
    size_t eye_index = 0;
};

// Registry handle for one live Filament swapchain. Ids are
// monotonic and never reused, so a destroyed handle stays
// stale forever instead of aliasing a later swapchain.
struct FilamentSwapchainHandle {
    uint64_t id = 0;

    bool valid() const { return id != 0; }
    bool operator==(const FilamentSwapchainHandle& other)
        const {
        return id == other.id;
    }
    bool operator!=(const FilamentSwapchainHandle& other)
        const {
        return id != other.id;
    }
};

// Matches ImageSyncData::INVALID_IMAGE_INDEX in Filament
// 1.81's VulkanPlatform.h.
inline constexpr uint32_t kFilamentInvalidImageIndex =
    UINT32_MAX;

// Outcome of one registry call. `blockers` empty = the
// call did what it says; otherwise nothing changed and
// every blocker is named. `handle`/`image_index` carry
// the created handle / acquired-or-presented index when
// relevant.
struct FilamentSwapchainDecision {
    FilamentSwapchainHandle handle;
    uint32_t image_index = kFilamentInvalidImageIndex;
    std::vector<std::string> blockers;

    bool ok() const { return blockers.empty(); }
};

class FilamentSwapchainRegistry {
public:
    FilamentSwapchainRegistry() = default;
    FilamentSwapchainRegistry(
        const FilamentSwapchainRegistry&) = delete;
    FilamentSwapchainRegistry& operator=(
        const FilamentSwapchainRegistry&) = delete;

    // Adopts the per-eye bundles from a ready seam plan.
    // A blocked plan carries its blockers through (the
    // registry never invents bundles the plan refused);
    // reconfiguring while swapchains are live blocks —
    // destroy them first, or use update_eye_bundle for an
    // OpenXR recreation.
    FilamentSwapchainDecision configure(
        const FilamentSeamPlan& plan);

    bool configured() const;
    size_t live_count() const;

    // M19.26: attach the platform-owned depth image to
    // an eye's bundle before its Filament swapchain is
    // created (Filament reads the bundle at creation).
    // Blocks unconfigured, eye out of range, null image,
    // unchosen format, a live swapchain for the eye, or
    // a different depth already attached. The registry
    // never owns the image; the depth owner destroys it
    // after the Engine, then detaches.
    FilamentSwapchainDecision attach_depth(
        size_t eye_index, void* depth_image,
        int64_t depth_format);
    // Detach after the Engine/swapchains are gone.
    // Blocks while the eye's swapchain is live.
    FilamentSwapchainDecision detach_depth(
        size_t eye_index);
    bool depth_attached(size_t eye_index) const;

    // True while the shell has recorded an acquired
    // OpenXR image for the eye that Filament has not yet
    // presented (pending or filament-acquired). Engine /
    // swapchain teardown must wait for it to clear.
    bool image_pending(size_t eye_index) const;
    bool any_image_pending() const;

    // Creates the Filament swapchain for one eye. Exactly
    // one live swapchain per eye; a requested extent of
    // 0x0 means the bundle extent, any other extent must
    // match the bundle exactly (the OpenXR images are the
    // size they are).
    FilamentSwapchainDecision create(size_t eye_index,
                                     uint32_t width,
                                     uint32_t height);

    // The bundle Filament should render into for a live
    // handle. False (and `out` untouched) for a stale
    // handle.
    bool bundle(FilamentSwapchainHandle handle,
                FilamentEyeBundle* out) const;

    // Shell side: record the index xrAcquireSwapchainImage
    // returned for this eye (after xrWaitSwapchainImage).
    // Blocks with no live swapchain, an out-of-bundle
    // index, or an index already pending/acquired — the
    // shell must present/release before acquiring again.
    FilamentSwapchainDecision set_shell_acquired(
        size_t eye_index, uint32_t image_index);

    // Shell side (M19.25): withdraw a recorded index
    // Filament never acquired — Renderer::beginFrame
    // refused (frame pacing), so no acquire/present will
    // ever come for it and leaving it pending would block
    // every later frame. Blocks with nothing pending or
    // once Filament has acquired (present must follow).
    FilamentSwapchainDecision withdraw_shell_acquired(
        size_t eye_index);

    // Filament side: hand back the shell-acquired index,
    // once. Blocks when the shell has not acquired, when
    // Filament already acquired this frame, or when the
    // swapchain has resized and must recreate first.
    FilamentSwapchainDecision acquire(
        FilamentSwapchainHandle handle);

    // Filament side: present the acquired index. This is
    // bookkeeping only — xrEndFrame presents — but the
    // index must be the acquired one, and presenting
    // clears the frame so the next shell acquire is legal.
    FilamentSwapchainDecision present(
        FilamentSwapchainHandle handle, uint32_t image_index);

    bool has_resized(FilamentSwapchainHandle handle) const;
    bool is_protected(FilamentSwapchainHandle handle) const;

    // OpenXR recreated this eye's swapchain: stash the new
    // bundle and mark the live handle resized (Filament
    // then calls recreate). With no live swapchain the
    // configured bundle is replaced directly. An identical
    // bundle is a no-op, not a resize.
    FilamentSwapchainDecision update_eye_bundle(
        size_t eye_index, const FilamentEyeBundle& bundle);

    // Filament side: adopt the pending bundle. Blocks
    // while an image is pending/acquired (present it
    // first) and when nothing resized.
    FilamentSwapchainDecision recreate(
        FilamentSwapchainHandle handle);

    // Destroys a live swapchain; the configured bundle
    // stays, so the eye can be created again. The handle
    // is stale from here on.
    FilamentSwapchainDecision destroy(
        FilamentSwapchainHandle handle);

    // Which eye a live handle wraps; false when stale.
    bool eye_of(FilamentSwapchainHandle handle,
                size_t* eye_index) const;

    uint64_t presents(size_t eye_index) const;
    // Last presented index for the eye, or
    // kFilamentInvalidImageIndex before the first present
    // (and after destroy).
    uint32_t last_presented_index(size_t eye_index) const;

private:
    struct EyeSlot {
        FilamentEyeBundle bundle;
        std::optional<FilamentEyeBundle> pending_bundle;
        FilamentSwapchainHandle live;
        uint32_t shell_acquired_index =
            kFilamentInvalidImageIndex;
        bool filament_acquired = false;
        bool resized = false;
        uint64_t presents = 0;
        uint32_t last_presented_index =
            kFilamentInvalidImageIndex;
    };

    // Caller holds mutex_. Returns nullptr and fills
    // `blockers` for a stale handle.
    EyeSlot* slot_for(FilamentSwapchainHandle handle,
                      std::vector<std::string>* blockers);
    const EyeSlot* slot_for(
        FilamentSwapchainHandle handle) const;

    mutable std::mutex mutex_;
    bool configured_ = false;
    std::array<EyeSlot, 2> eyes_;
    uint64_t next_id_ = 1;
};

}  // namespace lpoculus
