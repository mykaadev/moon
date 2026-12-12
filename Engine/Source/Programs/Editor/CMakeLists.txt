engine_module(EditorShell TYPE Editor
    PUBLIC_DEPS  Application GameProgram Authoring EditorFramework
    PRIVATE_DEPS Projects ProjectBuild Physics2D Physics3D Terrain
    TEST_DEPS    Physics2D Physics3D Terrain
)

# Build & Run calls the engine's build script
target_compile_definitions(EditorShell PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
