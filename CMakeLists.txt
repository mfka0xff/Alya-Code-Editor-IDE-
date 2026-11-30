cmake_minimum_required(VERSION 3.24)
project(Alya VERSION 0.1.0 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.8
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw imgui)

add_library(imgui_backend STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui_backend PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(imgui_backend PUBLIC glfw)

if(WIN32)
    target_link_libraries(imgui_backend PUBLIC opengl32)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(imgui_backend PUBLIC OpenGL::GL)
endif()

set(ALYA_SOURCES
    src/main.cpp
    src/app/application.cpp
    src/core/config.cpp
    src/editor/piece_table.cpp
    src/editor/document.cpp
    src/editor/syntax.cpp
    src/editor/editor_view.cpp
    src/theme/theme.cpp
    src/ui/draw.cpp
    src/ui/titlebar.cpp
    src/ui/sidebar.cpp
    src/ui/tabs.cpp
    src/ui/statusbar.cpp
    src/ui/command_palette.cpp
    src/ui/theme_panel.cpp
    src/ui/tooltip.cpp
    src/ui/settings_panel.cpp
    src/ui/help_modal.cpp
)

if(WIN32)
    list(APPEND ALYA_SOURCES
        src/platform/platform_win32.cpp
        src/platform/alya.rc
    )
else()
    list(APPEND ALYA_SOURCES src/platform/platform_linux.cpp)
endif()

add_executable(Alya ${ALYA_SOURCES})

target_include_directories(Alya PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Alya PRIVATE imgui_backend)

if(WIN32)
    target_compile_definitions(Alya PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    target_link_libraries(Alya PRIVATE dwmapi ole32 shell32 comdlg32)
    set_target_properties(Alya PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
        target_compile_options(Alya PRIVATE /W4 /utf-8 /permissive- /EHsc)
        target_link_options(Alya PRIVATE /ENTRY:mainCRTStartup)
    else()
        target_compile_options(Alya PRIVATE -Wall -Wextra -Wpedantic)
    endif()
else()
    target_compile_options(Alya PRIVATE -Wall -Wextra -Wpedantic)
    find_package(Threads REQUIRED)
    target_link_libraries(Alya PRIVATE Threads::Threads util)
endif()
