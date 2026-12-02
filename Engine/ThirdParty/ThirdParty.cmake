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

# Downloads single files of a library, each checked against its SHA256, into
# <deps>/<Name>-files, and sets <Name>_FILES_DIR. Used when a library ships as a single
# header or a few files, so the rest of its repository is never downloaded. A file that is
# already there with the right hash is not downloaded again
#
#   engine_fetch_files(Name BASE_URL <url> FILES <path> <sha256> <path> <sha256> ...)
function(engine_fetch_files Name)
    cmake_parse_arguments(PARSE_ARGV 1 Arg "" "BASE_URL" "FILES")
    set(Directory "${FETCHCONTENT_BASE_DIR}/${Name}-files")
    list(LENGTH Arg_FILES Count)
    math(EXPR Last "${Count} - 1")
    foreach(Index RANGE 0 ${Last} 2)
        math(EXPR HashIndex "${Index} + 1")
        list(GET Arg_FILES ${Index} File)
        list(GET Arg_FILES ${HashIndex} Hash)
        set(Target "${Directory}/${File}")
        if(EXISTS "${Target}")
            file(SHA256 "${Target}" Existing)
            if(Existing STREQUAL Hash)
                continue()
            endif()
        endif()
        file(DOWNLOAD "${Arg_BASE_URL}/${File}" "${Target}" EXPECTED_HASH SHA256=${Hash} TLS_VERIFY ON STATUS Status)
        list(GET Status 0 Code)
        if(NOT Code EQUAL 0)
            list(GET Status 1 Message)
            message(FATAL_ERROR "Could not download '${Arg_BASE_URL}/${File}': ${Message}. Check the network, then configure again.")
        endif()
    endforeach()
    set(${Name}_FILES_DIR "${Directory}" PARENT_SCOPE)
endfunction()

# --- Dear ImGui: tool and debug user interfaces -------------------------------------------
# The docking branch of the release: the same widgets, plus docking for editor panels.
# Only the core files and the two SDL3 backends are downloaded; the library is defined here
engine_fetch_files(imgui
    BASE_URL https://raw.githubusercontent.com/ocornut/imgui/v1.93.1-docking
    FILES
        imgui.cpp                             44d21743583bb6d1d17c229aff843bbae776b0efa6d0c4b543ed75e73cc5a080
        imgui.h                               6a35ad31270ba4f7421ab8b21d9fcf73ecca2c4b0057fa9332520ec50ca0fbb3
        imgui_internal.h                      fcb89f6a62ce499f9b6566c14336f339e40bb6e2a78194679112d32ad21adf16
        imconfig.h                            fa91f606da783669ffd485f3f9e0cd0d92cddeac459efce4c2b9327cce7a3233
        imgui_draw.cpp                        1429b84cf7543a8b4665b348d9584689d486301845bb74fbc5861957b0d2527b
        imgui_tables.cpp                      21dee187d607398542836721836271ddd94622a49318a272f278caa85db92634
        imgui_widgets.cpp                     06520cff5ef43f090e2e297891e39ad452added3c6980c5b934fa66d7b340199
        imgui_demo.cpp                        4da9182616e53030908a6b6d01d4140ced49a03314cc6848d41de06c01fe890f
        imstb_rectpack.h                      c2fd035bb5579aaaaf8481501ade939020234426474717c02841729b43fa88ff
        imstb_textedit.h                      1596ceb3f28e83dbfe690e4bf525e2a77abde8002fae2eb15508c37a8583fca7
        imstb_truetype.h                      e5d9abe6e4b99ac827d4830330014d766d0cdd85c5b206284a9920ebe7132f8f
        backends/imgui_impl_sdl3.cpp          72b35ebcc44e985fe86aa4331510bf8daa3b54a59fb23437126e93c592ce66b7
        backends/imgui_impl_sdl3.h            a7716305e9312d32d7ffb7806555d3ba518c6df6dbf26077d5f6a6e022c6efe5
        backends/imgui_impl_sdlrenderer3.cpp  7051dfce23456b9d4765d101c1b893824e3f2648eef1009f0df52e9fe71886dc
        backends/imgui_impl_sdlrenderer3.h    a991ad19c30c1a47ef3cd43622d3415a9acbfab71d35465a3a7046c71c01eab9
)

add_library(ThirdPartyImGui STATIC
    "${imgui_FILES_DIR}/imgui.cpp"
    "${imgui_FILES_DIR}/imgui_demo.cpp"
    "${imgui_FILES_DIR}/imgui_draw.cpp"
    "${imgui_FILES_DIR}/imgui_tables.cpp"
    "${imgui_FILES_DIR}/imgui_widgets.cpp"
    "${imgui_FILES_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_FILES_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
)
target_include_directories(ThirdPartyImGui SYSTEM PUBLIC
    "${imgui_FILES_DIR}"
    "${imgui_FILES_DIR}/backends"
)
target_link_libraries(ThirdPartyImGui PRIVATE SDL3::SDL3)
engine_register_dependency(ImGui ThirdPartyImGui)

# --- toml++: reading and writing TOML files ---------------------------------------------
# Its single header, without exceptions
engine_fetch_files(tomlplusplus
    BASE_URL https://raw.githubusercontent.com/marzer/tomlplusplus/v3.5.1
    FILES toml.hpp 5825db469880415c1698c6f4fa3197b68cd0d14aafcc73abc3703fb5dfe7091a
)

add_library(ThirdPartyToml INTERFACE)
target_include_directories(ThirdPartyToml SYSTEM INTERFACE "${tomlplusplus_FILES_DIR}")
target_compile_definitions(ThirdPartyToml INTERFACE TOML_EXCEPTIONS=0)
engine_register_dependency(toml++ ThirdPartyToml)

# --- EnTT: entity storage inside MWorld ----------------------------------------------------
# Its single header, without exceptions. Only the World module uses it, privately
engine_fetch_files(entt
    BASE_URL https://raw.githubusercontent.com/skypjack/entt/v4.0.0/single_include
    FILES entt/entt.hpp eedcb83fedffe640334ef69a0647625a186cf1daeb333b21b0a1445f01e89b6c
)

add_library(ThirdPartyEnTT INTERFACE)
target_include_directories(ThirdPartyEnTT SYSTEM INTERFACE "${entt_FILES_DIR}")
target_compile_definitions(ThirdPartyEnTT INTERFACE ENTT_NO_EXCEPTION ENTT_NO_ETO)
engine_register_dependency(EnTT ThirdPartyEnTT)

# --- stb_truetype: rasterizes TrueType fonts into glyph textures --------------------------
# Its single header. The implementation is compiled once, here, in its own library, so its
# code never meets the engine warning flags
engine_fetch_files(stb
    BASE_URL https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799
    FILES stb_truetype.h 428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f
          stb_vorbis.c   97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764
)

set(ENGINE_STB_TRUETYPE_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Generated/StbTrueType.c")
file(WRITE "${ENGINE_STB_TRUETYPE_SOURCE}" "#define STB_TRUETYPE_IMPLEMENTATION\n#include \"stb_truetype.h\"\n")
add_library(ThirdPartyStbTrueType STATIC "${ENGINE_STB_TRUETYPE_SOURCE}")
target_include_directories(ThirdPartyStbTrueType SYSTEM PUBLIC "${stb_FILES_DIR}")
engine_register_dependency(stb_truetype ThirdPartyStbTrueType)

# --- stb_vorbis: decodes Ogg Vorbis sounds -------------------------------------------------
# Its single C file, from the same stb version and under the same license (stb-LICENSE.txt).
# The engine includes it with STB_VORBIS_HEADER_ONLY for the declarations
set(ENGINE_STB_VORBIS_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Generated/StbVorbis.c")
file(WRITE "${ENGINE_STB_VORBIS_SOURCE}" "#include \"stb_vorbis.c\"\n")
add_library(ThirdPartyStbVorbis STATIC "${ENGINE_STB_VORBIS_SOURCE}")
target_include_directories(ThirdPartyStbVorbis SYSTEM PUBLIC "${stb_FILES_DIR}")
engine_register_dependency(stb_vorbis ThirdPartyStbVorbis)

# --- doctest: unit tests ----------------------------------------------------------------
# Its single header. doctest_main adds the test runner's main(), compiled once, here
engine_fetch_files(doctest
    BASE_URL https://raw.githubusercontent.com/doctest/doctest/v2.5.3
    FILES doctest/doctest.h cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421
)

add_library(ThirdPartyDoctest INTERFACE)
target_include_directories(ThirdPartyDoctest SYSTEM INTERFACE "${doctest_FILES_DIR}")
engine_register_dependency(doctest ThirdPartyDoctest)

set(ENGINE_DOCTEST_MAIN_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Generated/DoctestMain.cpp")
file(WRITE "${ENGINE_DOCTEST_MAIN_SOURCE}" "#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN\n#include <doctest/doctest.h>\n")
add_library(ThirdPartyDoctestMain STATIC "${ENGINE_DOCTEST_MAIN_SOURCE}")
target_link_libraries(ThirdPartyDoctestMain PUBLIC ThirdPartyDoctest)
engine_register_dependency(doctest_main ThirdPartyDoctestMain)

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
