// filament_depth_plan.cpp — see filament_depth_plan.h.
//
// Pure half shared by both builds. The live owner
// resolves Vulkan entry points from the dynamically
// loaded loader (no Vulkan headers, the established
// pattern); every entry point is resolved before
// anything is created, format support is queried live,
// and partial creation rolls back.
#include "linkpoint_oculus/filament_depth_plan.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace lpoculus {

std::vector<int64_t> filament_depth_format_preference() {
    return {kVkFormatD32Sfloat, kVkFormatD24UnormS8Uint,
            kVkFormatD32SfloatS8Uint, kVkFormatD16Unorm};
}

namespace {

bool format_has_stencil(int64_t format) {
    return format == kVkFormatD24UnormS8Uint ||
           format == kVkFormatD32SfloatS8Uint;
}

std::string format_name(int64_t format) {
    switch (format) {
        case kVkFormatD16Unorm:
            return "VK_FORMAT_D16_UNORM";
        case kVkFormatD32Sfloat:
            return "VK_FORMAT_D32_SFLOAT";
        case kVkFormatD24UnormS8Uint:
            return "VK_FORMAT_D24_UNORM_S8_UINT";
        case kVkFormatD32SfloatS8Uint:
            return "VK_FORMAT_D32_SFLOAT_S8_UINT";
        default:
            return "VkFormat " + std::to_string(format);
    }
}

}  // namespace

FilamentDepthFormatDecision choose_filament_depth_format(
    const std::vector<FilamentDepthFormatCandidate>&
        candidates) {
    FilamentDepthFormatDecision decision;
    for (const int64_t wanted :
         filament_depth_format_preference()) {
        for (const FilamentDepthFormatCandidate& candidate :
             candidates) {
            if (candidate.format != wanted) continue;
            if ((candidate.optimal_tiling_features &
                 kVkFormatFeatureDepthStencilAttachmentBit) !=
                0) {
                decision.format = wanted;
                decision.has_stencil =
                    format_has_stencil(wanted);
                return decision;
            }
        }
    }
    std::string queried;
    for (const FilamentDepthFormatCandidate& candidate :
         candidates) {
        if (!queried.empty()) queried += ", ";
        queried += format_name(candidate.format);
    }
    decision.blockers.push_back(
        "no depth format supports depth-stencil "
        "attachment on this physical device (queried: " +
        (queried.empty() ? std::string("none") : queried) +
        ")");
    return decision;
}

FilamentDepthMemoryDecision
choose_filament_depth_memory_type(
    uint32_t memory_type_bits,
    const std::vector<uint32_t>& type_property_flags) {
    FilamentDepthMemoryDecision decision;
    for (size_t index = 0;
         index < type_property_flags.size() && index < 32;
         ++index) {
        if ((memory_type_bits & (1u << index)) == 0)
            continue;
        if ((type_property_flags[index] &
             kVkMemoryPropertyDeviceLocalBit) != 0) {
            decision.memory_type_index =
                static_cast<uint32_t>(index);
            return decision;
        }
    }
    decision.blockers.push_back(
        "no device-local memory type is allowed for the "
        "depth image (memoryTypeBits " +
        std::to_string(memory_type_bits) + ")");
    return decision;
}

FilamentDepthPlan build_filament_depth_plan(
    const FilamentSeamPlan& seam,
    const FilamentDepthFormatDecision& format) {
    FilamentDepthPlan plan;
    plan.format = format.format;
    plan.has_stencil = format.has_stencil;
    plan.eye_count = seam.eyes.size();
    if (!seam.ready())
        plan.blockers.insert(plan.blockers.end(),
                             seam.blockers.begin(),
                             seam.blockers.end());
    if (!format.ok())
        plan.blockers.insert(plan.blockers.end(),
                             format.blockers.begin(),
                             format.blockers.end());
    if (format.format == kNoFormat && format.ok())
        plan.blockers.push_back(
            "no depth format chosen for the platform "
            "depth image");
    if (seam.eyes.size() != 2) {
        plan.blockers.push_back(
            "expected 2 swapchain extents for the depth "
            "images, got " +
            std::to_string(seam.eyes.size()));
    } else {
        for (size_t eye = 0; eye < 2; ++eye) {
            plan.widths[eye] = seam.eyes[eye].width;
            plan.heights[eye] = seam.eyes[eye].height;
            if (seam.eyes[eye].width == 0 ||
                seam.eyes[eye].height == 0)
                plan.blockers.push_back(
                    "eye " + std::to_string(eye) +
                    " swapchain extent is zero; no depth "
                    "image extent");
            if (seam.eyes[eye].sample_count != 1)
                plan.blockers.push_back(
                    "eye " + std::to_string(eye) +
                    " swapchain is multisampled; the "
                    "single-sample depth image cannot "
                    "attach");
        }
    }
    return plan;
}

FilamentDepthTeardownDecision
build_filament_depth_teardown_decision(bool depth_created,
                                       bool engine_live,
                                       bool image_pending,
                                       bool flushed) {
    FilamentDepthTeardownDecision decision;
    if (!depth_created) {
        decision.action =
            FilamentDepthTeardownAction::kNothingLive;
        return decision;
    }
    if (engine_live)
        decision.blockers.push_back(
            "Filament Engine still live; depth images "
            "destroy after the Engine");
    if (image_pending)
        decision.blockers.push_back(
            "an OpenXR image is still pending; depth "
            "images leak by name rather than destroy "
            "under it");
    if (!flushed)
        decision.blockers.push_back(
            "teardown flush did not complete; depth "
            "images leak by name rather than destroy "
            "under unproven GPU work");
    decision.action = decision.blockers.empty()
                          ? FilamentDepthTeardownAction::
                                kDestroyDepth
                          : FilamentDepthTeardownAction::
                                kLeakByName;
    return decision;
}

std::string filament_depth_plan_summary(
    const FilamentDepthPlan& plan) {
    if (!plan.ready()) {
        std::string out =
            "Filament depth plan blocked: " +
            plan.blockers[0];
        if (plan.blockers.size() > 1)
            out += " (+" +
                   std::to_string(plan.blockers.size() - 1) +
                   " more)";
        return out;
    }
    return "Filament depth plan ready: format " +
           std::to_string(plan.format) + " per eye at " +
           std::to_string(plan.widths[0]) + "x" +
           std::to_string(plan.heights[0]) +
           ", device-local, platform-owned";
}

namespace {

// Vulkan mirrors, spelled locally; size asserts pin the
// 64-bit ABI (the shell's established pattern).
struct VkFormatPropertiesMirror {
    uint32_t linear_tiling_features = 0;
    uint32_t optimal_tiling_features = 0;
    uint32_t buffer_features = 0;
};
static_assert(sizeof(VkFormatPropertiesMirror) == 12,
              "VkFormatProperties mirror");

struct VkMemoryTypeMirror {
    uint32_t property_flags = 0;
    uint32_t heap_index = 0;
};
struct VkMemoryHeapMirror {
    uint64_t size = 0;
    uint32_t flags = 0;
    uint32_t reserved = 0;
};
struct VkPhysicalDeviceMemoryPropertiesMirror {
    uint32_t memory_type_count = 0;
    VkMemoryTypeMirror memory_types[32];
    uint32_t memory_heap_count = 0;
    VkMemoryHeapMirror memory_heaps[16];
};
static_assert(
    sizeof(VkPhysicalDeviceMemoryPropertiesMirror) == 520,
    "VkPhysicalDeviceMemoryProperties mirror");

struct VkImageCreateInfoMirror {
    uint32_t s_type = 14;  // VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO
    const void* p_next = nullptr;
    uint32_t flags = 0;
    uint32_t image_type = 1;  // VK_IMAGE_TYPE_2D
    int32_t format = 0;
    uint32_t extent_width = 0;
    uint32_t extent_height = 0;
    uint32_t extent_depth = 1;
    uint32_t mip_levels = 1;
    uint32_t array_layers = 1;
    uint32_t samples = 1;  // VK_SAMPLE_COUNT_1_BIT
    uint32_t tiling = 0;   // VK_IMAGE_TILING_OPTIMAL
    uint32_t usage =
        kVkImageUsageDepthStencilAttachmentBit;
    uint32_t sharing_mode = 0;  // VK_SHARING_MODE_EXCLUSIVE
    uint32_t queue_family_index_count = 0;
    const uint32_t* p_queue_family_indices = nullptr;
    uint32_t initial_layout = 0;  // VK_IMAGE_LAYOUT_UNDEFINED
    uint32_t reserved = 0;
};
static_assert(sizeof(VkImageCreateInfoMirror) == 88,
              "VkImageCreateInfo mirror");

struct VkMemoryRequirementsMirror {
    uint64_t size = 0;
    uint64_t alignment = 0;
    uint32_t memory_type_bits = 0;
    uint32_t reserved = 0;
};
static_assert(sizeof(VkMemoryRequirementsMirror) == 24,
              "VkMemoryRequirements mirror");

struct VkMemoryAllocateInfoMirror {
    uint32_t s_type = 5;  // VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO
    const void* p_next = nullptr;
    uint64_t allocation_size = 0;
    uint32_t memory_type_index = 0;
    uint32_t reserved = 0;
};
static_assert(sizeof(VkMemoryAllocateInfoMirror) == 32,
              "VkMemoryAllocateInfo mirror");

using GetFormatPropertiesFn = void (*)(void*, int32_t,
                                       VkFormatPropertiesMirror*);
using GetMemoryPropertiesFn =
    void (*)(void*, VkPhysicalDeviceMemoryPropertiesMirror*);
using CreateImageFn = int32_t (*)(void*,
                                  const VkImageCreateInfoMirror*,
                                  const void*, void**);
using GetImageMemoryRequirementsFn =
    void (*)(void*, void*, VkMemoryRequirementsMirror*);
using AllocateMemoryFn =
    int32_t (*)(void*, const VkMemoryAllocateInfoMirror*,
                const void*, void**);
using BindImageMemoryFn =
    int32_t (*)(void*, void*, void*, uint64_t);
using DestroyImageFn = void (*)(void*, void*, const void*);
using FreeMemoryFn = void (*)(void*, void*, const void*);

void* open_library(const std::string& path,
                   std::string* error) {
#if defined(_WIN32)
    const std::wstring wpath(path.begin(), path.end());
    HMODULE handle = LoadLibraryW(wpath.c_str());
    if (!handle && error)
        *error = "LoadLibrary(" + path + ") failed";
    return static_cast<void*>(handle);
#else
    void* handle =
        dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle && error) {
        const char* dl = dlerror();  // once — second is NULL
        *error = dl ? dl : "dlopen(" + path + ") failed";
    }
    return handle;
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

std::string default_loader_path() {
#if defined(_WIN32)
    return "vulkan-1.dll";
#else
    return "libvulkan.so.1";
#endif
}

}  // namespace

FilamentDepthImages::~FilamentDepthImages() {
    destroy_locked();
}

void* FilamentDepthImages::image(size_t eye_index) const {
    return eye_index < images_.size() ? images_[eye_index]
                                      : nullptr;
}

void FilamentDepthImages::destroy_locked() {
    if (library_ != nullptr && vk_device_ != nullptr) {
        const auto destroy_image =
            reinterpret_cast<DestroyImageFn>(
                resolve(library_, "vkDestroyImage"));
        const auto free_memory =
            reinterpret_cast<FreeMemoryFn>(
                resolve(library_, "vkFreeMemory"));
        for (size_t eye = images_.size(); eye-- > 0;) {
            if (images_[eye] != nullptr && destroy_image)
                destroy_image(vk_device_, images_[eye],
                              nullptr);
            if (memory_[eye] != nullptr && free_memory)
                free_memory(vk_device_, memory_[eye],
                            nullptr);
        }
    }
    images_ = {{nullptr, nullptr}};
    memory_ = {{nullptr, nullptr}};
    if (library_ != nullptr) close_library(library_);
    library_ = nullptr;
    vk_device_ = nullptr;
    created_ = false;
}

FilamentDepthDecision FilamentDepthImages::destroy() {
    FilamentDepthDecision decision;
    decision.format = plan_.format;
    destroy_locked();
    return decision;
}

FilamentDepthDecision FilamentDepthImages::create(
    const FilamentSeamPlan& seam,
    const std::string& loader_path) {
    FilamentDepthDecision decision;
    if (created_) {
        decision.format = plan_.format;
        decision.blockers.push_back(
            "platform depth images already created; "
            "destroy them before creating again");
        return decision;
    }
    if (!seam.ready()) {
        decision.blockers = seam.blockers;
        return decision;
    }
    if (seam.vk_physical_device == nullptr ||
        seam.vk_device == nullptr) {
        decision.blockers.push_back(
            "no VkPhysicalDevice/VkDevice for the "
            "platform depth images");
        return decision;
    }
    const std::string path = loader_path.empty()
                                 ? default_loader_path()
                                 : loader_path;
    std::string error;
    void* library = open_library(path, &error);
    if (library == nullptr) {
        decision.blockers.push_back(error);
        return decision;
    }
    // Every entry point resolved before anything is
    // created: never create what cannot be destroyed.
    const auto get_format_properties =
        reinterpret_cast<GetFormatPropertiesFn>(resolve(
            library, "vkGetPhysicalDeviceFormatProperties"));
    const auto get_memory_properties =
        reinterpret_cast<GetMemoryPropertiesFn>(resolve(
            library,
            "vkGetPhysicalDeviceMemoryProperties"));
    const auto create_image = reinterpret_cast<CreateImageFn>(
        resolve(library, "vkCreateImage"));
    const auto get_requirements =
        reinterpret_cast<GetImageMemoryRequirementsFn>(
            resolve(library,
                    "vkGetImageMemoryRequirements"));
    const auto allocate_memory =
        reinterpret_cast<AllocateMemoryFn>(
            resolve(library, "vkAllocateMemory"));
    const auto bind_image_memory =
        reinterpret_cast<BindImageMemoryFn>(
            resolve(library, "vkBindImageMemory"));
    const auto destroy_image =
        reinterpret_cast<DestroyImageFn>(
            resolve(library, "vkDestroyImage"));
    const auto free_memory = reinterpret_cast<FreeMemoryFn>(
        resolve(library, "vkFreeMemory"));
    const struct {
        const char* name;
        const void* fn;
    } required[] = {
        {"vkGetPhysicalDeviceFormatProperties",
         reinterpret_cast<const void*>(
             get_format_properties)},
        {"vkGetPhysicalDeviceMemoryProperties",
         reinterpret_cast<const void*>(
             get_memory_properties)},
        {"vkCreateImage",
         reinterpret_cast<const void*>(create_image)},
        {"vkGetImageMemoryRequirements",
         reinterpret_cast<const void*>(get_requirements)},
        {"vkAllocateMemory",
         reinterpret_cast<const void*>(allocate_memory)},
        {"vkBindImageMemory",
         reinterpret_cast<const void*>(bind_image_memory)},
        {"vkDestroyImage",
         reinterpret_cast<const void*>(destroy_image)},
        {"vkFreeMemory",
         reinterpret_cast<const void*>(free_memory)},
    };
    for (const auto& entry : required) {
        if (entry.fn == nullptr) {
            decision.blockers.push_back(
                std::string("Vulkan loader does not "
                            "export ") +
                entry.name);
            close_library(library);
            return decision;
        }
    }

    // Live format support, preference order.
    std::vector<FilamentDepthFormatCandidate> candidates;
    for (const int64_t format :
         filament_depth_format_preference()) {
        VkFormatPropertiesMirror properties;
        get_format_properties(seam.vk_physical_device,
                              static_cast<int32_t>(format),
                              &properties);
        candidates.push_back(
            {format, properties.optimal_tiling_features});
    }
    const FilamentDepthFormatDecision format =
        choose_filament_depth_format(candidates);
    plan_ = build_filament_depth_plan(seam, format);
    if (!plan_.ready()) {
        decision.blockers = plan_.blockers;
        close_library(library);
        return decision;
    }

    VkPhysicalDeviceMemoryPropertiesMirror memory_properties;
    get_memory_properties(seam.vk_physical_device,
                          &memory_properties);
    std::vector<uint32_t> type_flags;
    const uint32_t type_count =
        memory_properties.memory_type_count > 32
            ? 32
            : memory_properties.memory_type_count;
    for (uint32_t index = 0; index < type_count; ++index)
        type_flags.push_back(
            memory_properties.memory_types[index]
                .property_flags);

    vk_device_ = seam.vk_device;
    library_ = library;
    for (size_t eye = 0; eye < 2; ++eye) {
        VkImageCreateInfoMirror info;
        info.format = static_cast<int32_t>(plan_.format);
        info.extent_width = plan_.widths[eye];
        info.extent_height = plan_.heights[eye];
        info.mip_levels = plan_.mip_levels;
        info.array_layers = plan_.array_layers;
        info.samples = plan_.samples;
        info.usage = plan_.usage_flags;
        void* image = nullptr;
        int32_t rc = create_image(vk_device_, &info, nullptr,
                                  &image);
        if (rc != 0 || image == nullptr) {
            decision.blockers.push_back(
                "vkCreateImage failed for the eye " +
                std::to_string(eye) + " depth image "
                "(VkResult " +
                std::to_string(rc) + ")");
            destroy_locked();
            return decision;
        }
        images_[eye] = image;
        VkMemoryRequirementsMirror requirements;
        get_requirements(vk_device_, image, &requirements);
        const FilamentDepthMemoryDecision memory_type =
            choose_filament_depth_memory_type(
                requirements.memory_type_bits, type_flags);
        if (!memory_type.ok()) {
            decision.blockers = memory_type.blockers;
            destroy_locked();
            return decision;
        }
        VkMemoryAllocateInfoMirror allocate;
        allocate.allocation_size = requirements.size;
        allocate.memory_type_index =
            memory_type.memory_type_index;
        void* memory = nullptr;
        rc = allocate_memory(vk_device_, &allocate, nullptr,
                             &memory);
        if (rc != 0 || memory == nullptr) {
            decision.blockers.push_back(
                "vkAllocateMemory failed for the eye " +
                std::to_string(eye) + " depth image "
                "(VkResult " +
                std::to_string(rc) + ")");
            destroy_locked();
            return decision;
        }
        memory_[eye] = memory;
        rc = bind_image_memory(vk_device_, image, memory, 0);
        if (rc != 0) {
            decision.blockers.push_back(
                "vkBindImageMemory failed for the eye " +
                std::to_string(eye) + " depth image "
                "(VkResult " +
                std::to_string(rc) + ")");
            destroy_locked();
            return decision;
        }
    }
    created_ = true;
    decision.format = plan_.format;
    return decision;
}

}  // namespace lpoculus
