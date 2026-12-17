// The code of others that the engine uses, each with its version and the hash of its files, so every computer gets the
// same. The build gets them once, into Intermediate/Libraries. To take a newer one, change its address and its hashes

// The window, input, sound and files of the system. Our own settings file says which parts of it Windows gets
class SDL3 : Library
{
    string Address = "https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz";
    string Hash = "f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f";
    string[] Sources =
    [
        "src/*.c", "src/atomic/*.c", "src/audio/*.c", "src/audio/directsound/*.c", "src/audio/disk/*.c", "src/audio/dummy/*.c", "src/audio/wasapi/*.c",
        "src/camera/*.c", "src/camera/dummy/*.c", "src/camera/mediafoundation/*.c", "src/core/*.c", "src/core/windows/*.c*", "src/cpuinfo/*.c",
        "src/dialog/*.c", "src/dialog/windows/*.c", "src/dynapi/*.c", "src/events/*.c", "src/filesystem/*.c", "src/filesystem/windows/*.c",
        "src/gpu/*.c", "src/gpu/d3d12/*.c", "src/gpu/vulkan/*.c", "src/haptic/*.c", "src/haptic/hidapi/*.c", "src/haptic/windows/*.c", "src/hidapi/*.c",
        "src/io/*.c", "src/io/generic/*.c", "src/io/windows/*.c", "src/joystick/*.c", "src/joystick/hidapi/*.c", "src/joystick/virtual/*.c",
        "src/joystick/windows/*.c*", "src/libm/*.c", "src/loadso/windows/*.c", "src/locale/*.c", "src/locale/windows/*.c", "src/main/*.c",
        "src/main/generic/*.c", "src/main/windows/*.c", "src/misc/*.c", "src/misc/windows/*.c", "src/power/*.c", "src/power/windows/*.c",
        "src/process/*.c", "src/process/windows/*.c", "src/render/*.c", "src/render/direct3d/*.c", "src/render/direct3d11/*.c",
        "src/render/direct3d12/SDL_render_d3d12.c", "src/render/direct3d12/SDL_shaders_d3d12.c", "src/render/gpu/*.c", "src/render/opengl/*.c",
        "src/render/opengles2/*.c", "src/render/software/*.c", "src/render/vulkan/*.c", "src/sensor/*.c", "src/sensor/windows/*.c", "src/stdlib/*.c",
        "src/storage/*.c", "src/storage/generic/*.c", "src/storage/steam/*.c", "src/thread/*.c", "src/thread/generic/SDL_syscond.c",
        "src/thread/generic/SDL_sysrwlock.c", "src/thread/windows/*.c", "src/time/*.c", "src/time/windows/*.c", "src/timer/*.c", "src/timer/windows/*.c",
        "src/tray/*.c", "src/tray/windows/*.c", "src/video/*.c", "src/video/dummy/*.c", "src/video/offscreen/*.c", "src/video/windows/*.c*",
        "src/video/yuv2rgb/*.c",
    ];
    string[] Include = ["include"];
    string[] PrivateInclude = ["../../../ThirdParty/SDL3", "src"];
    string[] PrivateDefines =
    [
        "SDL_BUILD_MAJOR_VERSION=3", "SDL_BUILD_MINOR_VERSION=4", "SDL_BUILD_MICRO_VERSION=20", "SDL_STATIC_LIB", "USING_GENERATED_CONFIG_H",
    ];
    string[] Flags = ["-fno-strict-aliasing", "-idirafter", "{Folder}/src/video/khronos"];
    string[] System =
    [
        "m", "kernel32", "user32", "gdi32", "winmm", "imm32", "ole32", "oleaut32", "version", "uuid", "advapi32", "setupapi", "shell32", "dinput8",
        "comdlg32",
    ];
}

// The widgets of the editor and of the developer tools, in the version with docking
class ImGui : Library
{
    string Address = "https://raw.githubusercontent.com/ocornut/imgui/v1.93.1-docking";
    string[] Files =
    [
        "imgui.cpp 44d21743583bb6d1d17c229aff843bbae776b0efa6d0c4b543ed75e73cc5a080",
        "imgui.h 6a35ad31270ba4f7421ab8b21d9fcf73ecca2c4b0057fa9332520ec50ca0fbb3",
        "imgui_internal.h fcb89f6a62ce499f9b6566c14336f339e40bb6e2a78194679112d32ad21adf16",
        "imconfig.h fa91f606da783669ffd485f3f9e0cd0d92cddeac459efce4c2b9327cce7a3233",
        "imgui_draw.cpp 1429b84cf7543a8b4665b348d9584689d486301845bb74fbc5861957b0d2527b",
        "imgui_tables.cpp 21dee187d607398542836721836271ddd94622a49318a272f278caa85db92634",
        "imgui_widgets.cpp 06520cff5ef43f090e2e297891e39ad452added3c6980c5b934fa66d7b340199",
        "imgui_demo.cpp 4da9182616e53030908a6b6d01d4140ced49a03314cc6848d41de06c01fe890f",
        "imstb_rectpack.h c2fd035bb5579aaaaf8481501ade939020234426474717c02841729b43fa88ff",
        "imstb_textedit.h 1596ceb3f28e83dbfe690e4bf525e2a77abde8002fae2eb15508c37a8583fca7",
        "imstb_truetype.h e5d9abe6e4b99ac827d4830330014d766d0cdd85c5b206284a9920ebe7132f8f",
        "backends/imgui_impl_sdl3.cpp 72b35ebcc44e985fe86aa4331510bf8daa3b54a59fb23437126e93c592ce66b7",
        "backends/imgui_impl_sdl3.h a7716305e9312d32d7ffb7806555d3ba518c6df6dbf26077d5f6a6e022c6efe5",
        "backends/imgui_impl_vulkan.cpp feefb894b569438c1a542307fc7f8701d8be5c382ca04594d6c074cc3246a29a",
        "backends/imgui_impl_vulkan.h 59c6bf3293db5d10fd26f0abe9c6f8653149f3718cef0fbd76a9034a43adb573",
    ];
    string[] Sources = ["*.cpp", "backends/*.cpp"];
    string[] Include = [".", "backends"];
    string[] Defines = ["IMGUI_IMPL_VULKAN_USE_VOLK"];
    string[] Dependencies = ["SDL3", "Vulkan"];
}

// The graphics card: its headers (MIT), volk, which finds the functions while the program runs, and the allocator of its
// memory, whose code goes in one file
class Vulkan : Library
{
    string Address = "https://raw.githubusercontent.com";
    string[] Files =
    [
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vulkan/vulkan.h 096f50152d0b298d8df84a561a37d8190c8a60af34dff0e2cc8328b24491a640",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vulkan/vulkan_core.h 2f64fd6c7c3f342b0e44f039f1c359b7f0e6cfcb71a7dca1cc5156282faa3b51",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vulkan/vk_platform.h a2cd9085c66776845d2524c3b0e73ccf4827ba046aa6f676c4b8ddbed47d6552",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_av1std_decode.h 7e3a1ce177c12546d410f3179ce1b81f2da7a8eba4f525b29cd563ab4099c0e5",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_av1std_encode.h 8d166b4543260a38347860443b1a59c7a5e86cdb0d0facaf4c704f667de030e3",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_av1std.h c75c1d324b97d247aef0008024bc7f3adb98c741ab7f66c882ec38fdacc7ee33",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_h264std_decode.h 37b970c3d80536ad1ac074cfe19b58ee03c3075378e02179e1dc5e4351266821",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_h264std_encode.h 227e092b53c4e7ca1a948ed021704511c1ed16040cd6188ff6703e5ae66db64d",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_h264std.h fded484cef9f90fbbd089e0647268f36e5f4292179fbc5428a2c9e8d7709bbe9",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_h265std_decode.h 879a0dd370a1b1ad184638906c52bdfe7d80d639fbc5a5baa8b02d7c5b60b147",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_h265std_encode.h abb3e72af22e4e0a3dbe5dff7be1b275949388809fb3987830341e8f495ea1c7",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_h265std.h 0b81f8986ada015ef2e127449eff9d9634899bb59a0a9277a4054e9ec4416c12",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codecs_common.h d2e7caa396c521d03d491a269572b1d31b925b5127d22fda14199951ebae89f8",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_vp9std_decode.h 1ceb1a8d0e3370e508cf688a6e57dc314cd82186b60f3cef420ea4b1b483865d",
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include/vk_video/vulkan_video_codec_vp9std.h 0a47125865376a3fe7014b69ff6db9d04e30ebf8c4d15664f1d894649ad5c09d",
        "zeux/volk/vulkan-sdk-1.4.363.0/volk.c 64159146b843e1b3d9f5dc14035b2716e16868b9e5ec4d7aef8f57f6b674a875",
        "zeux/volk/vulkan-sdk-1.4.363.0/volk.h 458079eb76ba20ec5cb97bb696e82e94c6662b67dbbc5150cb13e691aeab7e06",
        "GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/v3.5.0/include/vk_mem_alloc.h 41a5897caee36a46d636873a1f6a2518371d4d419cd299d40457e63bde64ecea",
    ];
    string[] Sources = ["zeux/volk/vulkan-sdk-1.4.363.0/volk.c"];
    string[] Code = ["Allocator.cpp", "#include <volk.h>", "#define VMA_IMPLEMENTATION", "#include <vk_mem_alloc.h>"];
    string[] Include =
    [
        "KhronosGroup/Vulkan-Headers/vulkan-sdk-1.4.363.0/include",
        "zeux/volk/vulkan-sdk-1.4.363.0",
        "GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/v3.5.0/include",
    ];
    string[] Defines = ["VK_NO_PROTOTYPES", "VMA_STATIC_VULKAN_FUNCTIONS=0", "VMA_DYNAMIC_VULKAN_FUNCTIONS=1"];
}

// The shader compiler. Only the build uses it; nothing of it goes into a program
class Slang : Library
{
    string Address = "https://github.com/shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-windows-x86_64.tar.gz";
    string Hash = "76382805ade1a6569d86f75c37b1460d938967fa741ea5820e54152058ab06e5";
}

// Reads glTF models (MIT)
class Cgltf : Library
{
    string Address = "https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.15";
    string[] Files =
    [
        "cgltf.h e378a21c084bf1f288bb799de827bb26906efb024255f1ecf1705ea13f11c6ec",
    ];
    string[] Code = ["Cgltf.c", "#define CGLTF_IMPLEMENTATION", "#include <cgltf.h>"];
    string[] Include = ["."];
}

// Reads TOML files, without exceptions
class TomlPlusPlus : Library
{
    string Address = "https://raw.githubusercontent.com/marzer/tomlplusplus/v3.5.1";
    string[] Files =
    [
        "toml.hpp 5825db469880415c1698c6f4fa3197b68cd0d14aafcc73abc3703fb5dfe7091a",
    ];
    string[] Include = ["."];
    string[] Defines = ["TOML_EXCEPTIONS=0"];
}

// Keeps the entities and components of a world, without exceptions
class EnTT : Library
{
    string Address = "https://raw.githubusercontent.com/skypjack/entt/v4.0.0/single_include";
    string[] Files =
    [
        "entt/entt.hpp eedcb83fedffe640334ef69a0647625a186cf1daeb333b21b0a1445f01e89b6c",
    ];
    string[] Include = ["."];
    string[] Defines = ["ENTT_NO_EXCEPTION", "ENTT_NO_ETO"];
}

// Reads Ogg Vorbis sounds. The engine includes it with STB_VORBIS_HEADER_ONLY
class StbVorbis : Library
{
    string Address = "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799";
    string[] Files =
    [
        "stb_vorbis.c 97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764",
    ];
    string[] Sources = ["stb_vorbis.c"];
    string[] Include = ["."];
}

// Reads PNG and JPEG pictures and writes PNG ones, from memory only
class StbImage : Library
{
    string Address = "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799";
    string[] Files =
    [
        "stb_image.h dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020",
        "stb_image_write.h 5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b",
    ];
    string[] Code =
    [
        "StbImage.c",
        "#define STB_IMAGE_IMPLEMENTATION", "#include \"stb_image.h\"",
        "#define STB_IMAGE_WRITE_IMPLEMENTATION", "#include \"stb_image_write.h\"",
    ];
    string[] Include = ["."];
    string[] Defines = ["STBI_ONLY_PNG", "STBI_ONLY_JPEG", "STBI_NO_STDIO", "STBI_NO_LINEAR", "STBI_NO_HDR", "STBI_WRITE_NO_STDIO"];
}

// Makes the tangents that normal maps need, as modeling tools do
class MikkTSpace : Library
{
    string Address = "https://raw.githubusercontent.com/mmikk/MikkTSpace/3e895b49d05ea07e4c2133156cfa94369e19e409";
    string[] Files =
    [
        "mikktspace.c de87e74107df766ce68108801262bd8d53899414236b59810509a8fc2a51e288",
        "mikktspace.h 17fc433894f24c73753d548086cc4d8c5c0379f4a6edfb98b5da243e4f0bc3d0",
    ];
    string[] Sources = ["mikktspace.c"];
    string[] Include = ["."];
}

// Packs pictures for the graphics card (MIT). Only the cook uses it
class Bc7enc : Library
{
    string Address = "https://raw.githubusercontent.com/richgel999/bc7enc_rdo/b9438627eef73a1157e84201b6fa6eb2ffd6d9f0";
    string[] Files =
    [
        "bc7enc.cpp b90444a091530a13c61fa6375583fcc9bc9ca47e474fd71f818876de68c1b581",
        "bc7enc.h f40f4a956ed6a8845b7909e83831de09512424408b32ca29551bf49aee2fecf6",
    ];
    string[] Sources = ["bc7enc.cpp"];
    string[] Include = ["."];
}

// Cuts meshes into clusters and makes simpler ones. Only the cook uses it
class Meshoptimizer : Library
{
    string Address = "https://raw.githubusercontent.com/zeux/meshoptimizer/9e1f07b159d3cb777f1c67ed31fc11fd117986f4/src";
    string[] Files =
    [
        "meshoptimizer.h e3688ef553f603391747895a5c221ef1528574cc7f8173782417a96cb531f61b",
        "allocator.cpp d2cc48691fe2f4c6d097bf7a766389cfb7f83ca14a5f747e3944332656d02254",
        "clusterizer.cpp a2775edf77d86a9a5f0ca82f4635ce6ce741bbda79fd9a652ffc8c5dd61d3b0e",
        "partition.cpp cf34f00dd7a550c7b18b31c35d683ac2efb9e1d711bcec411649d311477d4b2d",
        "simplifier.cpp 719303b6970398631e30724e8eebc6cd2e7e08b67fe8ab7cbf7eecafdaa08616",
    ];
    string[] Sources = ["*.cpp"];
    string[] Include = ["."];
}

// Runs the tests. It brings their main function
class Doctest : Library
{
    string Address = "https://raw.githubusercontent.com/doctest/doctest/v2.5.3";
    string[] Files =
    [
        "doctest/doctest.h cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421",
    ];
    string[] Code = ["DoctestMain.cpp", "#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN", "#include <doctest/doctest.h>"];
    string[] Include = ["."];
}

// Physics in 2D
class Box2D : Library
{
    string Address = "https://github.com/erincatto/box2d/archive/refs/tags/v3.2.0.tar.gz";
    string Hash = "ffec747b27a2267016f8d0240d658c82d187fb2271fa0f69fcbe53fbc067180d";
    string[] Sources = ["src/*.c"];
    string[] Include = ["include"];
    string[] PrivateInclude = ["src"];
    string[] Flags = ["-std=gnu17", "-fvisibility=hidden", "-ffp-contract=off"];
}

// Physics in 3D, with exact places far from the middle of the world
class Box3D : Library
{
    string Address = "https://github.com/erincatto/box3d/archive/refs/tags/v0.1.0.tar.gz";
    string Hash = "df232c7618c0d0d3927b798044559ee56eabadeb9d8ff9dc526d4b384d7b415d";
    string[] Sources = ["src/*.c"];
    string[] Include = ["include"];
    string[] PrivateInclude = ["src"];
    string[] Defines = ["BOX3D_DOUBLE_PRECISION"];
    string[] Flags = ["-std=gnu17", "-fvisibility=hidden", "-ffp-contract=off"];
}
