engine_program(Launcher
    DEPS                  Application Projects Authoring ProjectBuild toml++
    SMOKE_TEST_ARGUMENTS  -ExitAfterFrames=10 -NoSettings
)

# The toolchain card shows what built the launcher
target_compile_definitions(Launcher PRIVATE
    LAUNCHER_CMAKE_VERSION="${CMAKE_VERSION}"
    LAUNCHER_CMAKE_GENERATOR="${CMAKE_GENERATOR}"
    LAUNCHER_HAS_CCACHE=$<BOOL:${ENGINE_CCACHE}>
)
