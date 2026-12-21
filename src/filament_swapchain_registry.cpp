// filament_swapchain_registry.cpp — see the header.
#include "linkpoint_oculus/filament_swapchain_registry.h"

#include <utility>

namespace lpoculus {
namespace {

FilamentSwapchainDecision blocked(
    std::vector<std::string> blockers) {
    FilamentSwapchainDecision decision;
    decision.blockers = std::move(blockers);
    return decision;
}

bool same_bundle(const FilamentEyeBundle& a,
                 const FilamentEyeBundle& b) {
    return a.colors == b.colors && a.depth == b.depth &&
           a.color_format == b.color_format &&
           a.depth_format == b.depth_format &&
           a.width == b.width && a.height == b.height &&
           a.layer_count == b.layer_count &&
           a.is_protected == b.is_protected;
}

}  // namespace

FilamentSwapchainRegistry::EyeSlot*
FilamentSwapchainRegistry::slot_for(
    FilamentSwapchainHandle handle,
    std::vector<std::string>* blockers) {
    for (EyeSlot& slot : eyes_) {
        if (slot.live.valid() && slot.live == handle) {
            return &slot;
        }
    }
    blockers->push_back(
        "Filament swapchain handle is stale or unknown");
    return nullptr;
}

const FilamentSwapchainRegistry::EyeSlot*
FilamentSwapchainRegistry::slot_for(
    FilamentSwapchainHandle handle) const {
    for (const EyeSlot& slot : eyes_) {
        if (slot.live.valid() && slot.live == handle) {
            return &slot;
        }
    }
    return nullptr;
}

FilamentSwapchainDecision
FilamentSwapchainRegistry::configure(
    const FilamentSeamPlan& plan) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!plan.ready()) {
        return blocked(plan.blockers);
    }
    for (const EyeSlot& slot : eyes_) {
        if (slot.live.valid()) {
            return blocked(
                {"cannot reconfigure the Filament "
                 "swapchain registry while swapchains "
                 "are live"});
        }
    }
    std::array<FilamentEyeBundle, 2> bundles;
    for (size_t eye = 0; eye < bundles.size(); ++eye) {
        bundles[eye] = build_filament_eye_bundle(plan, eye);
        if (!bundles[eye].ready()) {
            return blocked(bundles[eye].blockers);
        }
    }
    for (size_t eye = 0; eye < eyes_.size(); ++eye) {
        eyes_[eye] = EyeSlot{};
        eyes_[eye].bundle = bundles[eye];
    }
    configured_ = true;
    return FilamentSwapchainDecision{};
}

bool FilamentSwapchainRegistry::configured() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return configured_;
}

size_t FilamentSwapchainRegistry::live_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    size_t count = 0;
    for (const EyeSlot& slot : eyes_) {
        if (slot.live.valid()) {
            ++count;
        }
    }
    return count;
}

FilamentSwapchainDecision
FilamentSwapchainRegistry::attach_depth(
    size_t eye_index, void* depth_image,
    int64_t depth_format) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!configured_) {
        return blocked(
            {"Filament swapchain registry is not "
             "configured from a ready seam plan"});
    }
    if (eye_index >= eyes_.size()) {
        return blocked(
            {"eye index is outside the two-eye seam plan"});
    }
    if (depth_image == nullptr) {
        return blocked(
            {"platform depth image handle is null"});
    }
    if (depth_format == kNoFormat) {
        return blocked(
            {"platform depth format is unchosen"});
    }
    EyeSlot& slot = eyes_[eye_index];
    if (slot.live.valid()) {
        return blocked(
            {"cannot attach platform depth under a live "
             "Filament swapchain; Filament read the "
             "bundle at creation"});
    }
    if (slot.bundle.depth != nullptr &&
        (slot.bundle.depth != depth_image ||
         slot.bundle.depth_format != depth_format)) {
        return blocked(
            {"a different platform depth image is "
             "already attached to this eye"});
    }
    slot.bundle.depth = depth_image;
    slot.bundle.depth_format = depth_format;
    return FilamentSwapchainDecision{};
}

FilamentSwapchainDecision
FilamentSwapchainRegistry::detach_depth(size_t eye_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (eye_index >= eyes_.size()) {
        return blocked(
            {"eye index is outside the two-eye seam plan"});
    }
    EyeSlot& slot = eyes_[eye_index];
    if (slot.live.valid()) {
        return blocked(
            {"cannot detach platform depth under a live "
             "Filament swapchain"});
    }
    slot.bundle.depth = nullptr;
    slot.bundle.depth_format = kNoFormat;
    if (slot.pending_bundle.has_value()) {
        slot.pending_bundle->depth = nullptr;
        slot.pending_bundle->depth_format = kNoFormat;
    }
    return FilamentSwapchainDecision{};
}

bool FilamentSwapchainRegistry::depth_attached(
    size_t eye_index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return eye_index < eyes_.size() &&
           eyes_[eye_index].bundle.depth != nullptr &&
           eyes_[eye_index].bundle.depth_format !=
               kNoFormat;
}

bool FilamentSwapchainRegistry::image_pending(
    size_t eye_index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return eye_index < eyes_.size() &&
           eyes_[eye_index].shell_acquired_index !=
               kFilamentInvalidImageIndex;
}

bool FilamentSwapchainRegistry::any_image_pending()
    const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const EyeSlot& slot : eyes_) {
        if (slot.shell_acquired_index !=
            kFilamentInvalidImageIndex) {
            return true;
        }
    }
    return false;
}

FilamentSwapchainDecision FilamentSwapchainRegistry::create(
    size_t eye_index, uint32_t width, uint32_t height) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!configured_) {
        return blocked(
            {"Filament swapchain registry is not "
             "configured from a ready seam plan"});
    }
    if (eye_index >= eyes_.size()) {
        return blocked(
            {"eye index is outside the two-eye seam plan"});
    }
    EyeSlot& slot = eyes_[eye_index];
    if (slot.live.valid()) {
        return blocked(
            {"this eye already has a live Filament "
             "swapchain"});
    }
    if ((width != 0 || height != 0) &&
        (width != slot.bundle.width ||
         height != slot.bundle.height)) {
        return blocked(
            {"requested Filament swapchain extent does "
             "not match the OpenXR swapchain extent"});
    }
    slot.live = FilamentSwapchainHandle{next_id_++};
    slot.shell_acquired_index = kFilamentInvalidImageIndex;
    slot.filament_acquired = false;
    slot.resized = slot.pending_bundle.has_value();
    FilamentSwapchainDecision decision;
    decision.handle = slot.live;
    return decision;
}

bool FilamentSwapchainRegistry::bundle(
    FilamentSwapchainHandle handle,
    FilamentEyeBundle* out) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const EyeSlot* slot = slot_for(handle);
    if (slot == nullptr || out == nullptr) {
        return false;
    }
    *out = slot->bundle;
    return true;
}

FilamentSwapchainDecision
FilamentSwapchainRegistry::set_shell_acquired(
    size_t eye_index, uint32_t image_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (eye_index >= eyes_.size()) {
        return blocked(
            {"eye index is outside the two-eye seam plan"});
    }
    EyeSlot& slot = eyes_[eye_index];
    if (!slot.live.valid()) {
        return blocked(
            {"shell acquired an OpenXR image for an eye "
             "with no live Filament swapchain"});
    }
    if (slot.shell_acquired_index !=
        kFilamentInvalidImageIndex) {
        return blocked(
            {"shell acquired a second OpenXR image before "
             "the first was presented"});
    }
    const FilamentAcquireDecision checked =
        evaluate_filament_acquire(slot.bundle, image_index);
    if (!checked.ok()) {
        return blocked(checked.blockers);
    }
    slot.shell_acquired_index = image_index;
    FilamentSwapchainDecision decision;
    decision.handle = slot.live;
    decision.image_index = image_index;
    return decision;
}

FilamentSwapchainDecision
FilamentSwapchainRegistry::withdraw_shell_acquired(
    size_t eye_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (eye_index >= eyes_.size()) {
        return blocked(
            {"eye index is outside the two-eye seam plan"});
    }
    EyeSlot& slot = eyes_[eye_index];
    if (!slot.live.valid()) {
        return blocked(
            {"no live Filament swapchain to withdraw an "
             "acquired image from"});
    }
    if (slot.shell_acquired_index ==
        kFilamentInvalidImageIndex) {
        return blocked(
            {"no shell-acquired image pending to "
             "withdraw"});
    }
    if (slot.filament_acquired) {
        return blocked(
            {"Filament already acquired the image; it "
             "must be presented, not withdrawn"});
    }
    FilamentSwapchainDecision decision;
    decision.handle = slot.live;
    decision.image_index = slot.shell_acquired_index;
    slot.shell_acquired_index = kFilamentInvalidImageIndex;
    return decision;
}

FilamentSwapchainDecision FilamentSwapchainRegistry::acquire(
    FilamentSwapchainHandle handle) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> blockers;
    EyeSlot* slot = slot_for(handle, &blockers);
    if (slot == nullptr) {
        return blocked(std::move(blockers));
    }
    if (slot->resized) {
        return blocked(
            {"Filament swapchain has resized; recreate "
             "before acquiring"});
    }
    if (slot->filament_acquired) {
        return blocked(
            {"Filament acquired twice without presenting"});
    }
    if (slot->shell_acquired_index ==
        kFilamentInvalidImageIndex) {
        return blocked(
            {"shell has not acquired an OpenXR image for "
             "this eye yet"});
    }
    slot->filament_acquired = true;
    FilamentSwapchainDecision decision;
    decision.handle = handle;
    decision.image_index = slot->shell_acquired_index;
    return decision;
}

FilamentSwapchainDecision FilamentSwapchainRegistry::present(
    FilamentSwapchainHandle handle, uint32_t image_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> blockers;
    EyeSlot* slot = slot_for(handle, &blockers);
    if (slot == nullptr) {
        return blocked(std::move(blockers));
    }
    if (!slot->filament_acquired) {
        return blocked(
            {"Filament presented without acquiring"});
    }
    if (image_index != slot->shell_acquired_index) {
        return blocked(
            {"Filament presented an image index the shell "
             "did not acquire from OpenXR"});
    }
    slot->filament_acquired = false;
    slot->shell_acquired_index = kFilamentInvalidImageIndex;
    slot->last_presented_index = image_index;
    ++slot->presents;
    FilamentSwapchainDecision decision;
    decision.handle = handle;
    decision.image_index = image_index;
    return decision;
}

bool FilamentSwapchainRegistry::has_resized(
    FilamentSwapchainHandle handle) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const EyeSlot* slot = slot_for(handle);
    return slot != nullptr && slot->resized;
}

bool FilamentSwapchainRegistry::is_protected(
    FilamentSwapchainHandle handle) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const EyeSlot* slot = slot_for(handle);
    return slot != nullptr && slot->bundle.is_protected;
}

FilamentSwapchainDecision
FilamentSwapchainRegistry::update_eye_bundle(
    size_t eye_index, const FilamentEyeBundle& bundle) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!configured_) {
        return blocked(
            {"Filament swapchain registry is not "
             "configured from a ready seam plan"});
    }
    if (eye_index >= eyes_.size()) {
        return blocked(
            {"eye index is outside the two-eye seam plan"});
    }
    if (!bundle.ready()) {
        return blocked(bundle.blockers);
    }
    EyeSlot& slot = eyes_[eye_index];
    const FilamentEyeBundle& current =
        slot.pending_bundle.has_value()
            ? *slot.pending_bundle
            : slot.bundle;
    // M19.26: a recreated OpenXR bundle arrives with
    // null depth (the seam never carries it). Carry the
    // attached platform depth over when the extent is
    // unchanged; an extent change needs the depth image
    // recreated first — block by name instead of
    // silently dropping to null depth.
    FilamentEyeBundle adopted = bundle;
    if (adopted.depth == nullptr &&
        current.depth != nullptr) {
        if (adopted.width != current.width ||
            adopted.height != current.height) {
            return blocked(
                {"OpenXR swapchain extent changed; the "
                 "platform depth image must be recreated "
                 "at the new extent before the bundle "
                 "update"});
        }
        adopted.depth = current.depth;
        adopted.depth_format = current.depth_format;
    }
    if (same_bundle(current, adopted)) {
        FilamentSwapchainDecision decision;
        decision.handle = slot.live;
        return decision;
    }
    if (!slot.live.valid()) {
        slot.bundle = adopted;
        slot.pending_bundle.reset();
        slot.resized = false;
    } else {
        slot.pending_bundle = adopted;
        slot.resized = true;
    }
    FilamentSwapchainDecision decision;
    decision.handle = slot.live;
    return decision;
}

FilamentSwapchainDecision FilamentSwapchainRegistry::recreate(
    FilamentSwapchainHandle handle) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> blockers;
    EyeSlot* slot = slot_for(handle, &blockers);
    if (slot == nullptr) {
        return blocked(std::move(blockers));
    }
    if (!slot->resized || !slot->pending_bundle.has_value()) {
        return blocked(
            {"Filament swapchain recreate with no pending "
             "OpenXR bundle"});
    }
    if (slot->shell_acquired_index !=
        kFilamentInvalidImageIndex) {
        return blocked(
            {"Filament swapchain recreate while an OpenXR "
             "image is pending or acquired; present it "
             "first"});
    }
    slot->bundle = *slot->pending_bundle;
    slot->pending_bundle.reset();
    slot->resized = false;
    FilamentSwapchainDecision decision;
    decision.handle = handle;
    return decision;
}

FilamentSwapchainDecision FilamentSwapchainRegistry::destroy(
    FilamentSwapchainHandle handle) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> blockers;
    EyeSlot* slot = slot_for(handle, &blockers);
    if (slot == nullptr) {
        return blocked(std::move(blockers));
    }
    slot->live = FilamentSwapchainHandle{};
    slot->shell_acquired_index = kFilamentInvalidImageIndex;
    slot->filament_acquired = false;
    slot->last_presented_index = kFilamentInvalidImageIndex;
    slot->resized = slot->pending_bundle.has_value();
    if (slot->pending_bundle.has_value()) {
        slot->bundle = *slot->pending_bundle;
        slot->pending_bundle.reset();
        slot->resized = false;
    }
    FilamentSwapchainDecision decision;
    decision.handle = handle;
    return decision;
}

bool FilamentSwapchainRegistry::eye_of(
    FilamentSwapchainHandle handle, size_t* eye_index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (eye_index == nullptr) {
        return false;
    }
    for (size_t eye = 0; eye < eyes_.size(); ++eye) {
        if (eyes_[eye].live.valid() &&
            eyes_[eye].live == handle) {
            *eye_index = eye;
            return true;
        }
    }
    return false;
}

uint64_t FilamentSwapchainRegistry::presents(
    size_t eye_index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (eye_index >= eyes_.size()) {
        return 0;
    }
    return eyes_[eye_index].presents;
}

uint32_t FilamentSwapchainRegistry::last_presented_index(
    size_t eye_index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (eye_index >= eyes_.size()) {
        return kFilamentInvalidImageIndex;
    }
    return eyes_[eye_index].last_presented_index;
}

}  // namespace lpoculus
