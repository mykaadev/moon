# Every external library the engine uses, with its pinned version and archive hash
# Modules refer to them by the short name given to engine_register_dependency()
#
# To upgrade a library: change its URL, set the new SHA256 (sha256sum <archive>), then
# build from clean

include_guard(GLOBAL)
include(FetchContent)

# --- SDL3: window, input, 2D rendering, processes and file dialogs ----------------------
# Built as a static library, so shipped games carry no extra shared libraries
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz
    URL_HASH SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
)
FetchContent_MakeAvailable(SDL3)
engine_register_dependency(SDL3 SDL3::SDL3)

# --- Dear ImGui: tool and debug user interfaces -------------------------------------------
# The archive has no CMake build of its own; SOURCE_SUBDIR points at a folder without one
# so that it is only downloaded, and the library is defined here
FetchContent_Declare(imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz
    URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
    SOURCE_SUBDIR docs
)
FetchContent_MakeAvailable(imgui)

add_library(ThirdPartyImGui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
)
target_include_directories(ThirdPartyImGui SYSTEM PUBLIC
    "${imgui_SOURCE_DIR}"
    "${imgui_SOURCE_DIR}/backends"
)
target_link_libraries(ThirdPartyImGui PRIVATE SDL3::SDL3)
engine_register_dependency(ImGui ThirdPartyImGui)

# --- toml++: reading and writing TOML files ---------------------------------------------
# Used as a single header, without exceptions
FetchContent_Declare(tomlplusplus
    URL https://github.com/marzer/tomlplusplus/archive/refs/tags/v3.5.1.tar.gz
    URL_HASH SHA256=4821c769370a6489b6a37814f16f3769eee0f2e733a5c129d5d99e2515a95c2b
    SOURCE_SUBDIR docs
)
FetchContent_MakeAvailable(tomlplusplus)

add_library(ThirdPartyToml INTERFACE)
target_include_directories(ThirdPartyToml SYSTEM INTERFACE "${tomlplusplus_SOURCE_DIR}")
target_compile_definitions(ThirdPartyToml INTERFACE TOML_EXCEPTIONS=0)
engine_register_dependency(toml++ ThirdPartyToml)

# --- doctest: unit tests ----------------------------------------------------------------
set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)

FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
)
FetchContent_MakeAvailable(doctest)
engine_register_dependency(doctest doctest::doctest)
engine_register_dependency(doctest_main doctest::doctest_with_main)
