cmake_minimum_required(VERSION 3.14)

project(TextureForge VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# -----------------------------------------------------------------------------
# GLFW
# -----------------------------------------------------------------------------
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# -----------------------------------------------------------------------------
# Dear ImGui
# -----------------------------------------------------------------------------
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        docking
)
FetchContent_MakeAvailable(imgui)

# -----------------------------------------------------------------------------
# STB
# -----------------------------------------------------------------------------
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master
)
FetchContent_MakeAvailable(stb)

# -----------------------------------------------------------------------------
# Main Executable
# -----------------------------------------------------------------------------
add_executable(TextureForge src/main.cpp)

# Define sources for ImGui backends which we need to compile
# ImGui doesn't create a library target by default with FetchContent in older versions,
# but often it's easier to just include the sources we need or create a library manually.
# For simplicity in this setup, we'll create an interface lib or just add sources.
# A common pattern with raw FetchContent of ImGui is to add the .cpp files to the target.

set(IMGUI_DIR ${imgui_SOURCE_DIR})
target_sources(TextureForge PRIVATE
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(TextureForge PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${stb_SOURCE_DIR}
)

target_link_libraries(TextureForge PRIVATE glfw)

# Link OpenGL (System specific)
if(WIN32)
    target_link_libraries(TextureForge PRIVATE opengl32)
else()
    target_link_libraries(TextureForge PRIVATE GL)
endif()
