cmake_minimum_required(VERSION 3.22)

project(vk_imgui_triangle LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(VULKAN_HEADERS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(VULKAN_HEADERS_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(VK_BOOTSTRAP_TEST OFF CACHE BOOL "" FORCE)
set(VK_BOOTSTRAP_INSTALL OFF CACHE BOOL "" FORCE)
set(VK_BOOTSTRAP_VULKAN_HEADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/Vulkan-Headers/include" CACHE FILEPATH "" FORCE)

find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)

add_subdirectory(external/glfw)
add_subdirectory(external/vk-bootstrap)
find_package(Vulkan REQUIRED)

add_library(imgui STATIC
    external/imgui-docking/imgui.cpp
    external/imgui-docking/imgui_draw.cpp
    external/imgui-docking/imgui_tables.cpp
    external/imgui-docking/imgui_widgets.cpp
)
target_include_directories(imgui PUBLIC external/imgui-docking)

set(SHADER_SOURCES
    src/triangle.vert
    src/triangle.frag
    src/imgui.vert
    src/imgui.frag
)

set(SHADER_OUTPUTS)
foreach(shader ${SHADER_SOURCES})
    get_filename_component(shader_name ${shader} NAME)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/shaders/${shader_name}.spv")
    add_custom_command(
        OUTPUT ${output}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
        COMMAND ${GLSLANG_VALIDATOR} -V "${CMAKE_CURRENT_SOURCE_DIR}/${shader}" -o ${output}
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${shader}"
        VERBATIM
    )
    list(APPEND SHADER_OUTPUTS ${output})
endforeach()

add_custom_target(compile_shaders DEPENDS ${SHADER_OUTPUTS})

add_executable(vk_imgui_triangle
    src/glfwbackend.cpp
    src/imguicontext.cpp
    src/main.cpp
    src/renderwindow.cpp
)
add_dependencies(vk_imgui_triangle compile_shaders)
target_include_directories(vk_imgui_triangle PRIVATE
    src
    external/imgui-docking
    external/vk-bootstrap/src
)
target_compile_definitions(vk_imgui_triangle PRIVATE
    VKIMGUI_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders"
)
target_link_libraries(vk_imgui_triangle PRIVATE
    glfw
    imgui
    vk-bootstrap::vk-bootstrap
    Vulkan::Vulkan
)
