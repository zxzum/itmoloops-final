include(FetchContent)

# --- SDL2 ---
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)

FetchContent_Declare(
        SDL2
        URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-2.30.9.zip
)
FetchContent_MakeAvailable(SDL2)

# --- ImGui (stable release zip, NO docking branch needed) ---
FetchContent_Declare(
        imgui
        URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.6.zip
)
FetchContent_MakeAvailable(imgui)

add_library(imgui_lib
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer2.cpp
)

target_include_directories(imgui_lib PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(imgui_lib PUBLIC SDL2::SDL2)

# tinyfiledialogs (optional, but you used it)
add_library(tinyfiledialogs_lib
        vendor/tinyfiledialogs/tinyfiledialogs.c
)
target_include_directories(tinyfiledialogs_lib PUBLIC vendor/tinyfiledialogs)

add_executable(itmoloops_gui
        main_gui.cpp
)

# Help IDEs (CLion) + robust headers lookup on macOS
target_include_directories(itmoloops_gui PRIVATE
        ${SDL2_SOURCE_DIR}/include
        ${SDL2_BINARY_DIR}/include
        ${SDL2_SOURCE_DIR}/include/SDL2
        ${SDL2_BINARY_DIR}/include/SDL2
)

target_link_libraries(itmoloops_gui PRIVATE
        itmoloops_lib
        SDL2::SDL2
        imgui_lib
        tinyfiledialogs_lib
)

target_compile_features(itmoloops_gui PRIVATE cxx_std_20)

# Silence a bunch of macOS SDK deprecation warnings inside SDL2 sources (optional)
if(APPLE)
  target_compile_options(SDL2 PRIVATE -Wno-deprecated-declarations)
  target_compile_options(SDL2-static PRIVATE -Wno-deprecated-declarations)
endif()