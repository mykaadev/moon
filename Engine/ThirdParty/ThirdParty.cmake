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
    SYSTEM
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
# Only the core files, the SDL3 platform backend and the Vulkan backend are downloaded; the library is defined here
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
        backends/imgui_impl_vulkan.cpp        feefb894b569438c1a542307fc7f8701d8be5c382ca04594d6c074cc3246a29a
        backends/imgui_impl_vulkan.h          59c6bf3293db5d10fd26f0abe9c6f8653149f3718cef0fbd76a9034a43adb573
)

add_library(ThirdPartyImGui STATIC
    "${imgui_FILES_DIR}/imgui.cpp"
    "${imgui_FILES_DIR}/imgui_demo.cpp"
    "${imgui_FILES_DIR}/imgui_draw.cpp"
    "${imgui_FILES_DIR}/imgui_tables.cpp"
    "${imgui_FILES_DIR}/imgui_widgets.cpp"
    "${imgui_FILES_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_FILES_DIR}/backends/imgui_impl_vulkan.cpp"
)
target_include_directories(ThirdPartyImGui SYSTEM PUBLIC
    "${imgui_FILES_DIR}"
    "${imgui_FILES_DIR}/backends"
)
target_compile_definitions(ThirdPartyImGui PUBLIC IMGUI_IMPL_VULKAN_USE_VOLK)
target_link_libraries(ThirdPartyImGui PRIVATE SDL3::SDL3 ThirdPartyVulkan)
engine_register_dependency(ImGui ThirdPartyImGui)

# --- Vulkan: the GPU API the renderer draws with ----------------------------------------------
# The Khronos headers (Apache-2.0 OR MIT, used under MIT), the core and the video headers they
# include; SDL makes the window's surface, so no platform header is needed. volk loads the
# Vulkan functions at run time, so the engine links no Vulkan library; VMA places images and
# buffers in GPU memory. Both are MIT, compiled into ThirdPartyVulkan
engine_fetch_files(vulkanheaders
    BASE_URL https://raw.githubusercontent.com/KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include
    FILES
        vulkan/vulkan.h                                  096f50152d0b298d8df84a561a37d8190c8a60af34dff0e2cc8328b24491a640
        vulkan/vulkan_core.h                             2f64fd6c7c3f342b0e44f039f1c359b7f0e6cfcb71a7dca1cc5156282faa3b51
        vulkan/vk_platform.h                             a2cd9085c66776845d2524c3b0e73ccf4827ba046aa6f676c4b8ddbed47d6552
        vk_video/vulkan_video_codec_av1std_decode.h      7e3a1ce177c12546d410f3179ce1b81f2da7a8eba4f525b29cd563ab4099c0e5
        vk_video/vulkan_video_codec_av1std_encode.h      8d166b4543260a38347860443b1a59c7a5e86cdb0d0facaf4c704f667de030e3
        vk_video/vulkan_video_codec_av1std.h             c75c1d324b97d247aef0008024bc7f3adb98c741ab7f66c882ec38fdacc7ee33
        vk_video/vulkan_video_codec_h264std_decode.h     37b970c3d80536ad1ac074cfe19b58ee03c3075378e02179e1dc5e4351266821
        vk_video/vulkan_video_codec_h264std_encode.h     227e092b53c4e7ca1a948ed021704511c1ed16040cd6188ff6703e5ae66db64d
        vk_video/vulkan_video_codec_h264std.h            fded484cef9f90fbbd089e0647268f36e5f4292179fbc5428a2c9e8d7709bbe9
        vk_video/vulkan_video_codec_h265std_decode.h     879a0dd370a1b1ad184638906c52bdfe7d80d639fbc5a5baa8b02d7c5b60b147
        vk_video/vulkan_video_codec_h265std_encode.h     abb3e72af22e4e0a3dbe5dff7be1b275949388809fb3987830341e8f495ea1c7
        vk_video/vulkan_video_codec_h265std.h            0b81f8986ada015ef2e127449eff9d9634899bb59a0a9277a4054e9ec4416c12
        vk_video/vulkan_video_codecs_common.h            d2e7caa396c521d03d491a269572b1d31b925b5127d22fda14199951ebae89f8
        vk_video/vulkan_video_codec_vp9std_decode.h      1ceb1a8d0e3370e508cf688a6e57dc314cd82186b60f3cef420ea4b1b483865d
        vk_video/vulkan_video_codec_vp9std.h             0a47125865376a3fe7014b69ff6db9d04e30ebf8c4d15664f1d894649ad5c09d
)
engine_fetch_files(volk
    BASE_URL https://raw.githubusercontent.com/zeux/volk/vulkan-sdk-1.4.363.0
    FILES
        volk.c   64159146b843e1b3d9f5dc14035b2716e16868b9e5ec4d7aef8f57f6b674a875
        volk.h   458079eb76ba20ec5cb97bb696e82e94c6662b67dbbc5150cb13e691aeab7e06
)
engine_fetch_files(vma
    BASE_URL https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/v3.5.0/include
    FILES vk_mem_alloc.h 41a5897caee36a46d636873a1f6a2518371d4d419cd299d40457e63bde64ecea
)

# VMA's code goes in one file of its own; it finds the Vulkan functions through volk
set(ENGINE_VMA_SOURCE "${CMAKE_BINARY_DIR}/Generated/VmaImplementation.cpp")
file(WRITE "${ENGINE_VMA_SOURCE}" "#include <volk.h>\n#define VMA_IMPLEMENTATION\n#include <vk_mem_alloc.h>\n")
add_library(ThirdPartyVulkan STATIC "${volk_FILES_DIR}/volk.c" "${ENGINE_VMA_SOURCE}")
target_include_directories(ThirdPartyVulkan SYSTEM PUBLIC "${vulkanheaders_FILES_DIR}" "${volk_FILES_DIR}" "${vma_FILES_DIR}")
target_compile_definitions(ThirdPartyVulkan PUBLIC VK_NO_PROTOTYPES VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=1)
target_link_libraries(ThirdPartyVulkan PRIVATE ${CMAKE_DL_LIBS})
engine_register_dependency(Vulkan ThirdPartyVulkan)

# --- cgltf: reading glTF models -------------------------------------------------------------
# Its single file, MIT, with the JSON parser jsmn inside it (MIT); its code goes in one file of its own
engine_fetch_files(cgltf
    BASE_URL https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.15
    FILES cgltf.h e378a21c084bf1f288bb799de827bb26906efb024255f1ecf1705ea13f11c6ec
)
set(ENGINE_CGLTF_SOURCE "${CMAKE_BINARY_DIR}/Generated/CgltfImplementation.c")
file(WRITE "${ENGINE_CGLTF_SOURCE}" "#define CGLTF_IMPLEMENTATION\n#include <cgltf.h>\n")
add_library(ThirdPartyCgltf STATIC "${ENGINE_CGLTF_SOURCE}")
target_include_directories(ThirdPartyCgltf SYSTEM PUBLIC "${cgltf_FILES_DIR}")
engine_register_dependency(cgltf ThirdPartyCgltf)

# --- Slang: the shader language and its compiler, slangc -----------------------------------
# Apache-2.0 with the LLVM exception. Only the compiler is used, while building, to turn the
# engine's .slang shaders into SPIR-V; nothing of it is linked into the programs
# The release for the machine that builds
if(CMAKE_HOST_WIN32)
    set(ENGINE_SLANG_ARCHIVE windows-x86_64.tar.gz)
    set(ENGINE_SLANG_HASH 76382805ade1a6569d86f75c37b1460d938967fa741ea5820e54152058ab06e5)
else()
    set(ENGINE_SLANG_ARCHIVE linux-x86_64-glibc-2.28.tar.gz)
    set(ENGINE_SLANG_HASH 1027518f8cb6930142f5dd6323bb22151c6cf0faa24dd0cd83c80f3ee8522f42)
endif()
FetchContent_Declare(slang
    URL https://github.com/shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-${ENGINE_SLANG_ARCHIVE}
    URL_HASH SHA256=${ENGINE_SLANG_HASH}
    SOURCE_SUBDIR NoProject
)
FetchContent_MakeAvailable(slang)
set(ENGINE_SLANGC "${slang_SOURCE_DIR}/bin/slangc${CMAKE_HOST_EXECUTABLE_SUFFIX}" CACHE INTERNAL "The Slang shader compiler")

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

# --- stb_vorbis: decodes Ogg Vorbis sounds -------------------------------------------------
# Its single C file, under the stb license (stb-LICENSE.txt). The engine includes it with
# STB_VORBIS_HEADER_ONLY for the declarations
engine_fetch_files(stb
    BASE_URL https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799
    FILES
        stb_vorbis.c        97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764
        stb_image.h         dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020
        stb_image_write.h   5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b
)
set(ENGINE_STB_VORBIS_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Generated/StbVorbis.c")
file(WRITE "${ENGINE_STB_VORBIS_SOURCE}" "#include \"stb_vorbis.c\"\n")
add_library(ThirdPartyStbVorbis STATIC "${ENGINE_STB_VORBIS_SOURCE}")
target_include_directories(ThirdPartyStbVorbis SYSTEM PUBLIC "${stb_FILES_DIR}")
engine_register_dependency(stb_vorbis ThirdPartyStbVorbis)

# --- stb_image and stb_image_write: decode PNG and JPEG images, write PNG files -------------
# Their single headers, under the stb license, built with PNG and JPEG only and without C file
# calls: the engine reads and writes the bytes itself. SDL3 has a copy of stb_image of its own
# inside, with static functions, so the two never meet. The engine includes the headers for
# the declarations
set(ENGINE_STB_IMAGE_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Generated/StbImage.c")
file(WRITE "${ENGINE_STB_IMAGE_SOURCE}" "#define STB_IMAGE_IMPLEMENTATION\n#include \"stb_image.h\"\n#define STB_IMAGE_WRITE_IMPLEMENTATION\n#include \"stb_image_write.h\"\n")
add_library(ThirdPartyStbImage STATIC "${ENGINE_STB_IMAGE_SOURCE}")
target_include_directories(ThirdPartyStbImage SYSTEM PUBLIC "${stb_FILES_DIR}")
target_compile_definitions(ThirdPartyStbImage PUBLIC STBI_ONLY_PNG STBI_ONLY_JPEG STBI_NO_STDIO STBI_NO_LINEAR STBI_NO_HDR STBI_WRITE_NO_STDIO)
engine_register_dependency(stb_image ThirdPartyStbImage)

# --- MikkTSpace: tangents for normal maps -------------------------------------------------
# Its two files, under the zlib license (MikkTSpace-LICENSE.txt): the reference way to make
# tangents, which modeling tools bake normal maps with
engine_fetch_files(mikktspace
    BASE_URL https://raw.githubusercontent.com/mmikk/MikkTSpace/3e895b49d05ea07e4c2133156cfa94369e19e409
    FILES
        mikktspace.c   de87e74107df766ce68108801262bd8d53899414236b59810509a8fc2a51e288
        mikktspace.h   17fc433894f24c73753d548086cc4d8c5c0379f4a6edfb98b5da243e4f0bc3d0
)
add_library(ThirdPartyMikkTSpace STATIC "${mikktspace_FILES_DIR}/mikktspace.c")
target_include_directories(ThirdPartyMikkTSpace SYSTEM PUBLIC "${mikktspace_FILES_DIR}")
engine_register_dependency(mikktspace ThirdPartyMikkTSpace)

# --- bc7enc: encodes images into the GPU's BC7 blocks ---------------------------------------
# Its two files, under the MIT license or public domain, as one chooses (bc7enc-LICENSE.txt;
# Moon takes MIT). Only the cook, in the authoring tools, encodes; games read the blocks as they are
engine_fetch_files(bc7enc
    BASE_URL https://raw.githubusercontent.com/richgel999/bc7enc_rdo/b9438627eef73a1157e84201b6fa6eb2ffd6d9f0
    FILES
        bc7enc.cpp   b90444a091530a13c61fa6375583fcc9bc9ca47e474fd71f818876de68c1b581
        bc7enc.h     f40f4a956ed6a8845b7909e83831de09512424408b32ca29551bf49aee2fecf6
)
add_library(ThirdPartyBc7enc STATIC "${bc7enc_FILES_DIR}/bc7enc.cpp")
target_include_directories(ThirdPartyBc7enc SYSTEM PUBLIC "${bc7enc_FILES_DIR}")
engine_register_dependency(bc7enc ThirdPartyBc7enc)

# --- meshoptimizer: clusters and simplification for Selene ---------------------------------
# Only the files Selene's cook needs, under the MIT license (meshoptimizer-LICENSE.txt): cutting
# meshes into clusters, grouping clusters, and simplifying with locked borders. Only the cook, in
# the authoring tools, calls it
engine_fetch_files(meshoptimizer
    BASE_URL https://raw.githubusercontent.com/zeux/meshoptimizer/9e1f07b159d3cb777f1c67ed31fc11fd117986f4/src
    FILES
        meshoptimizer.h   e3688ef553f603391747895a5c221ef1528574cc7f8173782417a96cb531f61b
        allocator.cpp     d2cc48691fe2f4c6d097bf7a766389cfb7f83ca14a5f747e3944332656d02254
        clusterizer.cpp   a2775edf77d86a9a5f0ca82f4635ce6ce741bbda79fd9a652ffc8c5dd61d3b0e
        partition.cpp     cf34f00dd7a550c7b18b31c35d683ac2efb9e1d711bcec411649d311477d4b2d
        simplifier.cpp    719303b6970398631e30724e8eebc6cd2e7e08b67fe8ab7cbf7eecafdaa08616
)
add_library(ThirdPartyMeshoptimizer STATIC
    "${meshoptimizer_FILES_DIR}/allocator.cpp"
    "${meshoptimizer_FILES_DIR}/clusterizer.cpp"
    "${meshoptimizer_FILES_DIR}/partition.cpp"
    "${meshoptimizer_FILES_DIR}/simplifier.cpp"
)
target_include_directories(ThirdPartyMeshoptimizer SYSTEM PUBLIC "${meshoptimizer_FILES_DIR}")
engine_register_dependency(meshoptimizer ThirdPartyMeshoptimizer)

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
    SYSTEM
)
FetchContent_MakeAvailable(box2d)
engine_register_dependency(Box2D box2d::box2d)

# --- Box3D: 3D physics ------------------------------------------------------------------
# Built as a static library; its samples, tests and documentation are only built when it is
# the top-level project. Double precision keeps world positions exact far from the origin,
# for large worlds. Only the Physics3D module uses it, privately
set(BOX3D_DOUBLE_PRECISION ON CACHE BOOL "" FORCE)
set(BOX3D_DISABLE_SIMD OFF CACHE BOOL "" FORCE)
FetchContent_Declare(box3d
    URL https://github.com/erincatto/box3d/archive/refs/tags/v0.1.0.tar.gz
    URL_HASH SHA256=df232c7618c0d0d3927b798044559ee56eabadeb9d8ff9dc526d4b384d7b415d
    SYSTEM
)
FetchContent_MakeAvailable(box3d)
# GCC wrongly reports values in its snapshot and recording readers as maybe uninitialized
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(box3d PRIVATE -Wno-maybe-uninitialized)
endif()
engine_register_dependency(Box3D box3d::box3d)
