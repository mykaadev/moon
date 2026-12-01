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
# The docking branch of the release: the same widgets, plus docking for editor panels.
# The archive has no CMake build of its own; SOURCE_SUBDIR points at a folder without one
# so that it is only downloaded, and the library is defined here
FetchContent_Declare(imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1-docking.tar.gz
    URL_HASH SHA256=055a0b9023905e7ad9c0852706a7b19ca4cc8a34e56f4b25732edb9d8efda961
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

# --- EnTT: entity storage inside MWorld ----------------------------------------------------
# Header-only, without exceptions. Only the World module uses it, privately. SOURCE_SUBDIR
# points at a folder without a CMakeLists.txt, so EnTT's own tests and docs are not built
FetchContent_Declare(entt
    URL https://github.com/skypjack/entt/archive/refs/tags/v4.0.0.tar.gz
    URL_HASH SHA256=32a2ff2c72cb047dfd57306006ef238820b70da7c6ce4e7e8a507ac63365212e
    SOURCE_SUBDIR single_include
)
FetchContent_MakeAvailable(entt)

add_library(ThirdPartyEnTT INTERFACE)
target_include_directories(ThirdPartyEnTT SYSTEM INTERFACE "${entt_SOURCE_DIR}/src")
target_compile_definitions(ThirdPartyEnTT INTERFACE ENTT_NO_EXCEPTION ENTT_NO_ETO)
engine_register_dependency(EnTT ThirdPartyEnTT)

# --- stb_truetype: rasterizes TrueType fonts into glyph textures --------------------------
# The stb archive is header-only; the implementation is compiled once, here, in its own
# library, so its code never meets the engine warning flags
FetchContent_Declare(stb
    URL https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz
    URL_HASH SHA256=87e9ecd2d2e0cb8fa35bf5a93ea6ca3999595ea4f0a4738ed1aac0a34cbd4da9
    SOURCE_SUBDIR docs
)
FetchContent_MakeAvailable(stb)

set(ENGINE_STB_TRUETYPE_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Generated/StbTrueType.c")
file(WRITE "${ENGINE_STB_TRUETYPE_SOURCE}" "#define STB_TRUETYPE_IMPLEMENTATION\n#include \"stb_truetype.h\"\n")
add_library(ThirdPartyStbTrueType STATIC "${ENGINE_STB_TRUETYPE_SOURCE}")
target_include_directories(ThirdPartyStbTrueType SYSTEM PUBLIC "${stb_SOURCE_DIR}")
engine_register_dependency(stb_truetype ThirdPartyStbTrueType)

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

# --- Box2D: 2D physics ------------------------------------------------------------------
# Built as a static library without its samples, tests or documentation. Only the Physics2D
# module uses it, privately
set(BOX2D_SAMPLES OFF CACHE BOOL "" FORCE)
set(BOX2D_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(BOX2D_DOCS OFF CACHE BOOL "" FORCE)
set(BOX2D_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BOX2D_VALIDATE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(box2d
    URL https://github.com/erincatto/box2d/archive/refs/tags/v3.2.0.tar.gz
    URL_HASH SHA256=ffec747b27a2267016f8d0240d658c82d187fb2271fa0f69fcbe53fbc067180d
)
FetchContent_MakeAvailable(box2d)
engine_register_dependency(Box2D box2d::box2d)
