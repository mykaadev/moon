engine_module(EditorShell KIND Editor
    PUBLIC_DEPS  Application GameProgram Authoring EditorFramework
    PRIVATE_DEPS Projects ProjectBuild
)

# Build & Run calls the engine's build script
target_compile_definitions(EditorShell PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
