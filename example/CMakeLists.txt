add_executable(vksetup_triangle main.cpp)
target_link_libraries(vksetup_triangle PRIVATE VulkanSetup::VulkanSetup)
vksetup_add_shaders(vksetup_triangle
    shaders/triangle.vert
    shaders/triangle.frag)
