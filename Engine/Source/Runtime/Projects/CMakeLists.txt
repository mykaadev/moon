engine_module(Projects
    PUBLIC_DEPS   Core Assets
    PRIVATE_DEPS  toml++
)

# The template tests read the engine's own templates, wherever the build runs them from
if(TARGET ProjectsTests)
    target_compile_definitions(ProjectsTests PRIVATE ENGINE_TEMPLATES_DIRECTORY="${ENGINE_DIR}/Templates")
endif()
