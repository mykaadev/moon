engine_module(EditorProgram
    PUBLIC_DEPS  Application GameProgram Authoring
    PRIVATE_DEPS Projects ProjectBuild
)

# Build & Run calls the engine's build script
target_compile_definitions(EditorProgram PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
