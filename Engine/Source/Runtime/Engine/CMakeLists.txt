engine_module(Engine
    PUBLIC_DEPS   Core Assets World Physics2D Physics3D UI ImGui
    PRIVATE_DEPS  SDL3 stb_vorbis toml++ Vulkan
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
    "${ENGINE_DIR}/Shaders/Shapes.slang"
    IMPORTS
    "${ENGINE_DIR}/Shaders/DebugViews.slang"
    "${ENGINE_DIR}/Shaders/Instance.slang"
)

# The tests also check the renderer's barrier planner and mesh pages, which are private and written in Vulkan's terms
if(TARGET EngineTests)
    target_include_directories(EngineTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
    target_link_libraries(EngineTests PRIVATE ThirdPartyVulkan)
endif()

# Vulkan's structs are made with only the fields that matter named
file(GLOB VulkanSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/Rendering/Vulkan/*.cpp")
set_source_files_properties(${VulkanSources} PROPERTIES COMPILE_OPTIONS "-Wno-missing-field-initializers")
