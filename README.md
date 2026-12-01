# VulkanSetup

A CMake project you pull into any Vulkan app with `FetchContent`. Gives you one
target, `VulkanSetup::VulkanSetup`, with everything wired together.

| Library | Version | Notes |
|---|---|---|
| [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) | 1.4.369 | |
| [volk](https://github.com/zeux/volk) | 1.4.350 | Function loader. `VK_NO_PROTOTYPES` is defined for you |
| [vk-bootstrap](https://github.com/charles-lunarg/vk-bootstrap) | 1.4.369 | Instance / device / swapchain setup |
| [VulkanMemoryAllocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | 3.5.0 | Implementation already compiled |
| [GLFW](https://github.com/glfw/glfw) | 3.5.1 | |
| [GLM](https://github.com/g-truc/glm) | 1.0.3 | `GLM_FORCE_DEPTH_ZERO_TO_ONE`, `GLM_FORCE_RADIANS` |
| [stb](https://github.com/nothings/stb) | master @ 6b5799b | `stb_image`, `stb_image_write`, `stb_image_resize2`, `stb_truetype`, implementations already compiled |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.1-docking | GLFW + Vulkan backends (volk) · option `VKSETUP_IMGUI` |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | master @ 5b473bc | option `VKSETUP_IMGUIZMO` |
| [fastgltf](https://github.com/spnda/fastgltf) | 1.0.2 | **off** by default · option `VKSETUP_FASTGLTF` |

The other headers in the stb repo (`stb_ds.h`, `stb_rect_pack.h`, `stb_perlin.h`, …) are on the
include path too. They are header-only, so define their `*_IMPLEMENTATION` in one of your own `.cpp` files.

## Use it

```cmake
cmake_minimum_required(VERSION 3.24)
project(MyGame CXX)

include(FetchContent)
FetchContent_Declare(VulkanSetup
    GIT_REPOSITORY https://github.com/Akihiro120/VulkanSetup.git
    GIT_TAG        main)          # better: pin a tag or commit
# set(VKSETUP_FASTGLTF ON)        # options go before MakeAvailable
FetchContent_MakeAvailable(VulkanSetup)

add_executable(MyGame src/main.cpp)
target_link_libraries(MyGame PRIVATE VulkanSetup::VulkanSetup)

# Optional: compile GLSL to SPIR-V when MyGame builds.
vksetup_add_shaders(MyGame shaders/mesh.vert shaders/mesh.frag)
```

```cpp
#include <vksetup/vksetup.hpp>   // volk, GLFW, VMA, vk-bootstrap, GLM, stb, ImGui, ImGuizmo

int main() {
    vksetup::initLoader();                         // before glfwInit()
    glfwInit();
    // ...
    auto instance = vkb::InstanceBuilder{vkGetInstanceProcAddr}
                        .require_api_version(1, 3, 0) /* ... */ .build().value();
    volkLoadInstanceOnly(instance);
    // ... select physical device, build device ...
    volkLoadDevice(device);
    VmaAllocator allocator = vksetup::createAllocator(instance, device);
}
```

See [`example/main.cpp`](example/main.cpp) for a complete program: a triangle using
dynamic rendering + sync2, with an ImGui window and an ImGuizmo gizmo.

## Helpers

| | |
|---|---|
| `vksetup::initLoader()` | `volkInitialize()`, with a fallback to the loader CMake found (for example Homebrew's `/opt/homebrew/lib`), then gives it to GLFW. Call it before `glfwInit()`. |
| `vksetup::createAllocator(...)` | Creates a `VmaAllocator` using volk's function pointers. Takes raw handles or `vkb::Instance` / `vkb::Device`. |
| `VK_CHECK(expr)` | Aborts with file, line and the `VkResult` name. |
| `vksetup_add_shaders(target files...)` | Compiles to `build/shaders/<target>/<name>.spv` using `glslc`, or `glslangValidator` if that's missing. Defines `VKSETUP_SHADER_DIR` for the target. |

## Options

| Option | Default | |
|---|---|---|
| `VKSETUP_IMGUI` | `ON` | Dear ImGui + backends |
| `VKSETUP_IMGUIZMO` | `ON` | ImGuizmo (needs ImGui) |
| `VKSETUP_FASTGLTF` | `OFF` | fastgltf |
| `VKSETUP_IMGUI_TAG` | `v1.93.1-docking` | Any ImGui tag |
| `VKSETUP_SHADER_TARGET_ENV` | `vulkan1.3` | Passed to the shader compiler |
| `VKSETUP_BUILD_EXAMPLES` | `ON` only when built standalone | |

If your project already defines one of the targets (`glfw`, `glm::glm`, `Vulkan::Headers`,
`volk::volk`, `vk-bootstrap::vk-bootstrap`, `GPUOpen::VulkanMemoryAllocator`, `imgui::imgui`,
`imguizmo::imguizmo`, `fastgltf::fastgltf`), VulkanSetup uses yours instead of fetching it.

To use a local checkout of a dependency, set `-DFETCHCONTENT_SOURCE_DIR_<NAME>=/path`.

## Build the example

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/example/vksetup_triangle
```

Debug builds turn on validation layers if they are installed. Set `VKSETUP_AUTOCLOSE=<seconds>` to make the example exit by itself (useful in CI).

**Requirements:** CMake ≥ 3.24, a C++20 compiler, a Vulkan loader + driver (Vulkan SDK, or on macOS
`brew install vulkan-loader molten-vk vulkan-validationlayers glslang`).

> **macOS + Homebrew:** if the validation layer isn't picked up, the loader probably isn't searching
> `/opt/homebrew/share`. Some terminals (Ghostty, for example) set `XDG_DATA_DIRS` without it. Add
> `export XDG_DATA_DIRS="/opt/homebrew/share:$XDG_DATA_DIRS"` to your shell profile, or set
> `VK_ADD_LAYER_PATH=/opt/homebrew/share/vulkan/explicit_layer.d`.
