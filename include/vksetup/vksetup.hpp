#pragma once

// One include for the whole stack. Order matters: volk must come before
// anything that includes vulkan.h, and before VMA so VMA sees volk.

#include <volk.h>

#include <GLFW/glfw3.h>

#include <vk_mem_alloc.h>
#include <VkBootstrap.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <stb_image.h>
#include <stb_image_write.h>
#include <stb_image_resize2.h>
#include <stb_truetype.h>

#ifdef VKSETUP_HAS_IMGUI
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#endif

#ifdef VKSETUP_HAS_IMGUIZMO
#include <ImGuizmo.h>
#endif

#ifdef VKSETUP_HAS_FASTGLTF
#include <fastgltf/core.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/types.hpp>
#endif

#include <cstdio>
#include <cstdlib>

// Abort with file/line if a Vulkan call does not return VK_SUCCESS.
#define VK_CHECK(expr)                                                              \
    do {                                                                            \
        VkResult vk_check_result_ = (expr);                                         \
        if (vk_check_result_ != VK_SUCCESS) {                                       \
            std::fprintf(stderr, "%s:%d: %s failed: %s\n", __FILE__, __LINE__,      \
                         #expr, vksetup::resultString(vk_check_result_));           \
            std::abort();                                                           \
        }                                                                           \
    } while (0)

namespace vksetup {

// Loads the Vulkan loader through volk and hands it to GLFW.
// Call this once, BEFORE glfwInit().
bool initLoader();

// Creates a VMA allocator that pulls its function pointers from volk.
// Call volkLoadDevice(device) (or volkLoadInstance/Device) first.
VmaAllocator createAllocator(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device,
                             uint32_t apiVersion = VK_API_VERSION_1_3,
                             VmaAllocatorCreateFlags flags = 0);

// Same, using the objects vk-bootstrap built.
VmaAllocator createAllocator(const vkb::Instance& instance, const vkb::Device& device,
                             VmaAllocatorCreateFlags flags = 0);

const char* resultString(VkResult result);

} // namespace vksetup
