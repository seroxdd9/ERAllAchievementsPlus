cmake_minimum_required(VERSION 3.20)
project(er_achievement_mod)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ── Sources ──────────────────────────────────────────────────────────────────
file(GLOB_RECURSE SOURCES "src/*.cpp")

set(IMGUI_SOURCES
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/backends/imgui_impl_dx12.cpp
    vendor/imgui/backends/imgui_impl_win32.cpp
)

# ── DLL target ───────────────────────────────────────────────────────────────
add_library(er_achievement_mod SHARED
    ${SOURCES}
    ${IMGUI_SOURCES}
)

target_include_directories(er_achievement_mod PRIVATE
    include
    vendor/imgui
    vendor/imgui/backends
    vendor/minhook/include
)

# Link MinHook (static lib, place in vendor/minhook/lib/)
target_link_libraries(er_achievement_mod PRIVATE
    "${CMAKE_SOURCE_DIR}/vendor/minhook/lib/MinHook.x64.lib"
    d3d12 dxgi d3dcompiler
)

# Output as dinput8.dll (loaded by game automatically)
set_target_properties(er_achievement_mod PROPERTIES
    OUTPUT_NAME "dinput8"
    SUFFIX ".dll"
)

target_compile_definitions(er_achievement_mod PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
)
