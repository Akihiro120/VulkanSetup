// Single-header library implementations live here, compiled exactly once.

// Declarations first (this also includes volk before VMA, which VMA needs for
// vmaImportVulkanFunctionsFromVolk). Re-including below with *_IMPLEMENTATION
// defined then emits only the implementation sections.
#include "vksetup/vksetup.hpp"

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <stb_image_resize2.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#if !defined(_WIN32)
#include <dlfcn.h>
#endif

namespace vksetup {

bool initLoader()
{
    VkResult result = volkInitialize();

#if !defined(_WIN32) && defined(VKSETUP_FALLBACK_LOADER_PATH)
    // volk only dlopens bare library names. Loaders outside the default
    // search path (e.g. /opt/homebrew/lib on macOS) need the full path.
    if (result != VK_SUCCESS) {
        if (void* lib = dlopen(VKSETUP_FALLBACK_LOADER_PATH, RTLD_NOW | RTLD_LOCAL)) {
            auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
            if (gipa) {
                volkInitializeCustom(gipa);
                result = VK_SUCCESS;
            }
        }
    }
#endif

    if (result != VK_SUCCESS) {
        std::fprintf(stderr, "vksetup: could not find a Vulkan loader\n");
        return false;
    }

    // Make GLFW use the same loader instead of searching on its own.
    glfwInitVulkanLoader(vkGetInstanceProcAddr);
    return true;
}

VmaAllocator createAllocator(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device,
                             uint32_t apiVersion, VmaAllocatorCreateFlags flags)
{
    VmaAllocatorCreateInfo info{};
    info.instance = instance;
    info.physicalDevice = physicalDevice;
    info.device = device;
    info.vulkanApiVersion = apiVersion;
    info.flags = flags;

    VmaVulkanFunctions functions{};
    VK_CHECK(vmaImportVulkanFunctionsFromVolk(&info, &functions));
    info.pVulkanFunctions = &functions;

    VmaAllocator allocator = VK_NULL_HANDLE;
    VK_CHECK(vmaCreateAllocator(&info, &allocator));
    return allocator;
}

VmaAllocator createAllocator(const vkb::Instance& instance, const vkb::Device& device,
                             VmaAllocatorCreateFlags flags)
{
    return createAllocator(instance.instance, device.physical_device.physical_device, device.device,
                           instance.instance_version, flags);
}

const char* resultString(VkResult result)
{
    switch (result) {
#define VKSETUP_CASE(x) case x: return #x
        VKSETUP_CASE(VK_SUCCESS);
        VKSETUP_CASE(VK_NOT_READY);
        VKSETUP_CASE(VK_TIMEOUT);
        VKSETUP_CASE(VK_EVENT_SET);
        VKSETUP_CASE(VK_EVENT_RESET);
        VKSETUP_CASE(VK_INCOMPLETE);
        VKSETUP_CASE(VK_ERROR_OUT_OF_HOST_MEMORY);
        VKSETUP_CASE(VK_ERROR_OUT_OF_DEVICE_MEMORY);
        VKSETUP_CASE(VK_ERROR_INITIALIZATION_FAILED);
        VKSETUP_CASE(VK_ERROR_DEVICE_LOST);
        VKSETUP_CASE(VK_ERROR_MEMORY_MAP_FAILED);
        VKSETUP_CASE(VK_ERROR_LAYER_NOT_PRESENT);
        VKSETUP_CASE(VK_ERROR_EXTENSION_NOT_PRESENT);
        VKSETUP_CASE(VK_ERROR_FEATURE_NOT_PRESENT);
        VKSETUP_CASE(VK_ERROR_INCOMPATIBLE_DRIVER);
        VKSETUP_CASE(VK_ERROR_TOO_MANY_OBJECTS);
        VKSETUP_CASE(VK_ERROR_FORMAT_NOT_SUPPORTED);
        VKSETUP_CASE(VK_ERROR_FRAGMENTED_POOL);
        VKSETUP_CASE(VK_ERROR_OUT_OF_POOL_MEMORY);
        VKSETUP_CASE(VK_ERROR_SURFACE_LOST_KHR);
        VKSETUP_CASE(VK_ERROR_NATIVE_WINDOW_IN_USE_KHR);
        VKSETUP_CASE(VK_SUBOPTIMAL_KHR);
        VKSETUP_CASE(VK_ERROR_OUT_OF_DATE_KHR);
#undef VKSETUP_CASE
    default: return "VK_ERROR_<unknown>";
    }
}

} // namespace vksetup
