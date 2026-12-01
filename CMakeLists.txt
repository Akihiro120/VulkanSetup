cmake_minimum_required(VERSION 3.24)

project(VulkanSetup VERSION 1.0.0 LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(VKSETUP_IMGUI           "Fetch Dear ImGui (GLFW + Vulkan backends)" ON)
option(VKSETUP_IMGUIZMO        "Fetch ImGuizmo (requires VKSETUP_IMGUI)"   ON)
option(VKSETUP_FASTGLTF        "Fetch fastgltf (glTF 2.0 loader)"          OFF)
option(VKSETUP_BUILD_EXAMPLES  "Build the triangle example"                ${PROJECT_IS_TOP_LEVEL})

set(VKSETUP_IMGUI_TAG "v1.93.1-docking" CACHE STRING "Dear ImGui git tag (use a -docking tag for docking/viewports)")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

include(VulkanSetupDependencies)
include(VulkanSetupShaders)

# ---------------------------------------------------------------------------
# vksetup_impl: one static library that holds every "single-header" library
# implementation (VMA, stb_*), plus a few helpers, so consumers never have to
# #define *_IMPLEMENTATION themselves.
# ---------------------------------------------------------------------------
add_library(vksetup_impl STATIC src/vksetup.cpp)
add_library(VulkanSetup::Impl ALIAS vksetup_impl)
target_compile_features(vksetup_impl PUBLIC cxx_std_20)
target_include_directories(vksetup_impl PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/include>)
target_link_libraries(vksetup_impl PUBLIC
    Vulkan::Headers
    volk::volk
    vk-bootstrap::vk-bootstrap
    GPUOpen::VulkanMemoryAllocator
    glfw
    glm::glm
    vksetup_stb)
target_compile_definitions(vksetup_impl PUBLIC
    # Everything goes through volk, so never let vulkan.h declare prototypes.
    VK_NO_PROTOTYPES
    # VMA gets its function pointers from volk (see vksetup::createAllocator).
    VMA_STATIC_VULKAN_FUNCTIONS=0
    VMA_DYNAMIC_VULKAN_FUNCTIONS=1
    # We include volk ourselves; stop GLFW from pulling in an OpenGL header.
    GLFW_INCLUDE_NONE
    # Vulkan clip space conventions for GLM.
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_RADIANS
    GLM_ENABLE_EXPERIMENTAL)

# If the system has a Vulkan loader, remember its path as a fallback for
# platforms where dlopen("libvulkan...") fails by default (e.g. Homebrew on macOS).
find_package(Vulkan QUIET COMPONENTS)
if(Vulkan_LIBRARY)
    get_filename_component(_vksetup_loader "${Vulkan_LIBRARY}" REALPATH)
    target_compile_definitions(vksetup_impl PRIVATE VKSETUP_FALLBACK_LOADER_PATH="${_vksetup_loader}")

    # On macOS, layer manifests (e.g. Homebrew's validation layer) name their
    # library by bare filename, and dyld only finds those through the app's
    # rpaths. Give every app linking VulkanSetup an rpath to the loader's folder,
    # which is where Homebrew and the LunarG SDK keep the layer libraries too.
    if(APPLE)
        get_filename_component(_vksetup_loader_dir "${Vulkan_LIBRARY}" DIRECTORY)
        target_link_options(vksetup_impl INTERFACE "LINKER:-rpath,${_vksetup_loader_dir}")
    endif()
endif()

# ---------------------------------------------------------------------------
# VulkanSetup::VulkanSetup — the one target consumers link against.
# ---------------------------------------------------------------------------
add_library(VulkanSetup INTERFACE)
add_library(VulkanSetup::VulkanSetup ALIAS VulkanSetup)
target_link_libraries(VulkanSetup INTERFACE vksetup_impl)

if(VKSETUP_IMGUI)
    target_link_libraries(vksetup_impl PUBLIC imgui::imgui)
    target_compile_definitions(vksetup_impl PUBLIC VKSETUP_HAS_IMGUI=1)
endif()
if(VKSETUP_IMGUI AND VKSETUP_IMGUIZMO)
    target_link_libraries(vksetup_impl PUBLIC imguizmo::imguizmo)
    target_compile_definitions(vksetup_impl PUBLIC VKSETUP_HAS_IMGUIZMO=1)
endif()
if(VKSETUP_FASTGLTF)
    target_link_libraries(vksetup_impl PUBLIC fastgltf::fastgltf)
    target_compile_definitions(vksetup_impl PUBLIC VKSETUP_HAS_FASTGLTF=1)
endif()

if(VKSETUP_BUILD_EXAMPLES)
    add_subdirectory(example)
endif()
