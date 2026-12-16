engine_module(Rendering
    PUBLIC_DEPS   Core Assets World UI Platform
    PRIVATE_DEPS  Vulkan SDL3 ImGui toml++
)
engine_shaders(Rendering
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Sprite.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Mesh.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Tonemap.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Exposure.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Cull.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Hzb.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Shadow.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Bloom.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Probe.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Shapes.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/OutlineMask.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Outline.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Grid.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/SkyTables.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/SkyLight.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Sky.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Stars.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/MilkyWay.slang"
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Fog.slang"
)

# The tests also check the renderer's barrier planner and mesh pages, which are private and written in Vulkan's terms
if(TARGET RenderingTests)
    target_include_directories(RenderingTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
    target_link_libraries(RenderingTests PRIVATE ThirdPartyVulkan)
endif()

# Vulkan's structs are made with only the fields that matter named
file(GLOB_RECURSE VulkanSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/Rendering/Vulkan/*.cpp")
set_source_files_properties(${VulkanSources} PROPERTIES COMPILE_OPTIONS "-Wno-missing-field-initializers")
