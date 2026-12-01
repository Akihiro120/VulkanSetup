# vksetup_add_shaders(<target> <shader files...>)
#
# Compiles GLSL shaders (.vert .frag .comp .geom .tesc .tese .mesh .task
# .rgen .rmiss .rchit .rahit .rint .rcall) to SPIR-V when <target> builds.
# Each "foo.vert" becomes "foo.vert.spv" in
#   ${CMAKE_BINARY_DIR}/shaders/<target>/
# and that directory is passed to <target> as the VKSETUP_SHADER_DIR define.
#
# Uses glslc if it is available, otherwise glslangValidator.

find_program(VKSETUP_GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" "$ENV{VULKAN_SDK}/Bin")
find_program(VKSETUP_GLSLANG glslangValidator HINTS "$ENV{VULKAN_SDK}/bin" "$ENV{VULKAN_SDK}/Bin")

set(VKSETUP_SHADER_TARGET_ENV "vulkan1.3" CACHE STRING "Target environment for shader compilation")

function(vksetup_add_shaders target)
    if(NOT VKSETUP_GLSLC AND NOT VKSETUP_GLSLANG)
        message(FATAL_ERROR "vksetup_add_shaders: neither glslc nor glslangValidator was found. "
                            "Install the Vulkan SDK (or `brew install glslang` / `shaderc`).")
    endif()

    set(out_dir "${CMAKE_BINARY_DIR}/shaders/${target}")
    set(spv_files "")

    foreach(src IN LISTS ARGN)
        get_filename_component(src_abs "${src}" ABSOLUTE)
        get_filename_component(name "${src}" NAME)
        set(spv "${out_dir}/${name}.spv")

        if(VKSETUP_GLSLC)
            set(cmd "${VKSETUP_GLSLC}" --target-env=${VKSETUP_SHADER_TARGET_ENV}
                    -MD -MF "${spv}.d" -o "${spv}" "${src_abs}")
            set(depfile DEPFILE "${spv}.d")
        else()
            set(cmd "${VKSETUP_GLSLANG}" -V --target-env ${VKSETUP_SHADER_TARGET_ENV}
                    -o "${spv}" "${src_abs}")
            set(depfile "")
        endif()

        add_custom_command(
            OUTPUT "${spv}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${out_dir}"
            COMMAND ${cmd}
            DEPENDS "${src_abs}"
            ${depfile}
            COMMENT "Compiling shader ${name}"
            VERBATIM)
        list(APPEND spv_files "${spv}")
    endforeach()

    add_custom_target(${target}_shaders DEPENDS ${spv_files} SOURCES ${ARGN})
    add_dependencies(${target} ${target}_shaders)
    target_compile_definitions(${target} PRIVATE VKSETUP_SHADER_DIR="${out_dir}")
endfunction()
