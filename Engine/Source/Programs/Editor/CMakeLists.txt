engine_module(EditorProgram
    PUBLIC_DEPS  Engine GameProgram
    PRIVATE_DEPS Projects Authoring ProjectBuild
)

# Build & Run calls the engine's build script
target_compile_definitions(EditorProgram PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
