engine_module(Engine
    PUBLIC_DEPS   Core Assets World Physics2D Physics3D UI ImGui
    PRIVATE_DEPS  SDL3 stb_vorbis stb_image toml++ Vulkan cgltf
)
engine_shaders(Engine
    "${ENGINE_DIR}/Shaders/Sprite.slang"
    "${ENGINE_DIR}/Shaders/Mesh.slang"
    "${ENGINE_DIR}/Shaders/Tonemap.slang"
    "${ENGINE_DIR}/Shaders/Exposure.slang"
    "${ENGINE_DIR}/Shaders/Cull.slang"
    "${ENGINE_DIR}/Shaders/Shadow.slang"
    "${ENGINE_DIR}/Shaders/Bloom.slang"
    "${ENGINE_DIR}/Shaders/Probe.slang"
)

# Vulkan's structs are made with only the fields that matter named
file(GLOB VulkanSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/Rendering/Vulkan/*.cpp")
set_source_files_properties(${VulkanSources} PROPERTIES COMPILE_OPTIONS "-Wno-missing-field-initializers")
