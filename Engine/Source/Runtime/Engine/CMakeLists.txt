engine_module(Engine
    PUBLIC_DEPS   Core Assets World Physics2D UI ImGui
    PRIVATE_DEPS  SDL3 stb_vorbis toml++ Vulkan
)
engine_shaders(Engine "${ENGINE_DIR}/Shaders/Sprite.slang")

# Vulkan's structs are made with only the fields that matter named
file(GLOB VulkanSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/Rendering/Vulkan/*.cpp")
set_source_files_properties(${VulkanSources} PROPERTIES COMPILE_OPTIONS "-Wno-missing-field-initializers")
