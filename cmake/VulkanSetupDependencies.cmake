# Fetches every third-party dependency. A dependency is skipped if the parent
# project already defines its target, so you can bring your own version.
#
# To work on a local checkout of any of these, set e.g.
#   -DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# Keep third-party options from leaking into the parent's cache unexpectedly.
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

macro(vksetup_fetch name url)
    FetchContent_Declare(${name}
        URL "${url}"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SYSTEM          # treat third-party headers as system headers (no warnings)
        ${ARGN})
endmacro()

# --- Vulkan-Headers ---------------------------------------------------------
if(NOT TARGET Vulkan::Headers)
    vksetup_fetch(vulkan_headers
        https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.4.369.tar.gz)
    set(VULKAN_HEADERS_ENABLE_TESTS   OFF)
    set(VULKAN_HEADERS_ENABLE_INSTALL OFF)
    set(VULKAN_HEADERS_ENABLE_MODULE  OFF)
    FetchContent_MakeAvailable(vulkan_headers)
endif()

# --- volk (Vulkan meta-loader) ----------------------------------------------
if(NOT TARGET volk::volk)
    vksetup_fetch(volk https://github.com/zeux/volk/archive/refs/tags/1.4.350.tar.gz)
    set(VOLK_PULL_IN_VULKAN OFF)   # we link Vulkan::Headers ourselves below
    set(VOLK_INSTALL OFF)
    FetchContent_MakeAvailable(volk)
    target_link_libraries(volk PUBLIC Vulkan::Headers)
endif()

# --- vk-bootstrap -----------------------------------------------------------
if(NOT TARGET vk-bootstrap::vk-bootstrap)
    vksetup_fetch(vk_bootstrap
        https://github.com/charles-lunarg/vk-bootstrap/archive/refs/tags/v1.4.369.tar.gz)
    set(VK_BOOTSTRAP_TEST    OFF)
    set(VK_BOOTSTRAP_INSTALL OFF)
    FetchContent_MakeAvailable(vk_bootstrap)
endif()

# --- Vulkan Memory Allocator ------------------------------------------------
if(NOT TARGET GPUOpen::VulkanMemoryAllocator)
    vksetup_fetch(vma
        https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/archive/refs/tags/v3.5.0.tar.gz)
    set(VMA_ENABLE_INSTALL OFF)
    set(VMA_BUILD_SAMPLES  OFF)
    set(VMA_BUILD_DOCUMENTATION OFF)
    FetchContent_MakeAvailable(vma)
endif()

# --- GLFW -------------------------------------------------------------------
if(NOT TARGET glfw)
    vksetup_fetch(glfw https://github.com/glfw/glfw/archive/refs/tags/3.5.1.tar.gz)
    set(GLFW_BUILD_DOCS     OFF)
    set(GLFW_BUILD_TESTS    OFF)
    set(GLFW_BUILD_EXAMPLES OFF)
    set(GLFW_INSTALL        OFF)
    FetchContent_MakeAvailable(glfw)
endif()

# --- GLM --------------------------------------------------------------------
if(NOT TARGET glm::glm)
    vksetup_fetch(glm https://github.com/g-truc/glm/archive/refs/tags/1.0.3.tar.gz)
    set(GLM_BUILD_TESTS   OFF)
    set(GLM_BUILD_INSTALL OFF)
    set(GLM_ENABLE_CXX_20 ON)
    FetchContent_MakeAvailable(glm)
endif()

# --- stb (no CMake of its own) -------------------------------------------------
# Implementations are compiled once in src/vksetup.cpp.
vksetup_fetch(stb
    https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz)
# stb_image_resize2 moved to its own repository.
vksetup_fetch(stb_image_resize
    https://github.com/nothings/stb_image_resize/archive/a4f303e34a92d1410d510cbe85a1781ce4b8c9fd.tar.gz)
FetchContent_MakeAvailable(stb stb_image_resize)
add_library(vksetup_stb INTERFACE)
add_library(VulkanSetup::stb ALIAS vksetup_stb)
target_include_directories(vksetup_stb SYSTEM INTERFACE
    "${stb_SOURCE_DIR}"
    "${stb_image_resize_SOURCE_DIR}")

# --- Dear ImGui (no CMake of its own) ----------------------------------------
if(VKSETUP_IMGUI AND NOT TARGET imgui::imgui)
    vksetup_fetch(imgui
        https://github.com/ocornut/imgui/archive/refs/tags/${VKSETUP_IMGUI_TAG}.tar.gz)
    FetchContent_MakeAvailable(imgui)

    add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
    add_library(imgui::imgui ALIAS imgui)
    target_include_directories(imgui SYSTEM PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
        ${imgui_SOURCE_DIR}/misc/cpp)
    target_compile_definitions(imgui PUBLIC
        IMGUI_IMPL_VULKAN_USE_VOLK
        VK_NO_PROTOTYPES
        GLFW_INCLUDE_NONE)
    target_link_libraries(imgui PUBLIC volk::volk glfw)
endif()

# --- ImGuizmo (no usable CMake of its own; needs ImGui) -----------------------------
if(VKSETUP_IMGUI AND VKSETUP_IMGUIZMO AND NOT TARGET imguizmo::imguizmo)
    vksetup_fetch(imguizmo
        https://github.com/CedricGuillemet/ImGuizmo/archive/5b473bc30438dc128520b90b688745bca85c4a91.tar.gz
        SOURCE_SUBDIR _none)  # download only; skip its demo-oriented CMakeLists
    FetchContent_MakeAvailable(imguizmo)
    add_library(imguizmo STATIC
        ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp
        ${imguizmo_SOURCE_DIR}/src/ImSequencer.cpp
        ${imguizmo_SOURCE_DIR}/src/ImCurveEdit.cpp
        ${imguizmo_SOURCE_DIR}/src/ImGradient.cpp
        ${imguizmo_SOURCE_DIR}/src/GraphEditor.cpp)
    add_library(imguizmo::imguizmo ALIAS imguizmo)
    target_include_directories(imguizmo SYSTEM PUBLIC ${imguizmo_SOURCE_DIR}/src)
    target_link_libraries(imguizmo PUBLIC imgui::imgui)
endif()

# --- fastgltf (optional) --------------------------------------------------------
if(VKSETUP_FASTGLTF AND NOT TARGET fastgltf::fastgltf)
    vksetup_fetch(fastgltf https://github.com/spnda/fastgltf/archive/refs/tags/v1.0.2.tar.gz)
    FetchContent_MakeAvailable(fastgltf)
endif()
