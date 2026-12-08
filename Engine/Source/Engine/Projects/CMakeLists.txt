engine_module(Projects
    PUBLIC_DEPS   Core Assets
)
engine_reserved_names(Projects)

# The tests find the engine's Templates folder by the engine's own path: a shared compile cache
# makes source paths, and so __FILE__, relative to the build folder
if(TARGET ProjectsTests)
    target_compile_definitions(ProjectsTests PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
endif()
