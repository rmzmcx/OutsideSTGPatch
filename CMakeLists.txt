cmake_minimum_required(VERSION 3.24)
project(OutsideSTGPatch VERSION 1.0 LANGUAGES CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Build with Visual Studio for x64.")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(detours
    GIT_REPOSITORY https://github.com/microsoft/Detours.git
    GIT_TAG v4.0.1 GIT_SHALLOW TRUE)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.5 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(detours imgui)

add_library(detours STATIC
    ${detours_SOURCE_DIR}/src/detours.cpp
    ${detours_SOURCE_DIR}/src/modules.cpp
    ${detours_SOURCE_DIR}/src/disasm.cpp
    ${detours_SOURCE_DIR}/src/image.cpp
    ${detours_SOURCE_DIR}/src/creatwth.cpp)
target_include_directories(detours PUBLIC ${detours_SOURCE_DIR}/src)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)

add_library(OutsideSTGPatch SHARED
    outsidestgpatch/game.cpp
    outsidestgpatch/games/like_dreamer.cpp
    outsidestgpatch/games/cosmo_dreamer.cpp
    outsidestgpatch/frame_interpolation/presentation_schedule.cpp
    outsidestgpatch/config.cpp
    outsidestgpatch/d3d11_overlay.cpp
    outsidestgpatch/frame_interpolation_method_B/layer_cache.cpp
    outsidestgpatch/menu.cpp)
target_link_libraries(OutsideSTGPatch PRIVATE imgui d3dcompiler dwmapi comctl32)
target_link_options(OutsideSTGPatch PRIVATE /EXPORT:DetourFinishHelperProcess,@1)

add_executable(osp_loader WIN32 osp_loader/main.cpp)
add_dependencies(osp_loader OutsideSTGPatch)
foreach(target IN ITEMS OutsideSTGPatch osp_loader)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_options(${target} PRIVATE /utf-8 /W4 /permissive-)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(${target} PRIVATE detours)
endforeach()

add_custom_command(TARGET OutsideSTGPatch POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${detours_SOURCE_DIR}/LICENSE.md" "$<TARGET_FILE_DIR:OutsideSTGPatch>/LICENSE-Detours.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${imgui_SOURCE_DIR}/LICENSE.txt" "$<TARGET_FILE_DIR:OutsideSTGPatch>/LICENSE-ImGui.txt"
    VERBATIM)
