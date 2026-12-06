engine_module(Projects
    PUBLIC_DEPS   Core Assets
    PRIVATE_DEPS  toml++
)

# The template tests read the engine's own Templates folder
if(TARGET ProjectsTests)
    target_compile_definitions(ProjectsTests PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
endif()
