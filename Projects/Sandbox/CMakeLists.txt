cmake_minimum_required(VERSION 3.30)
project(Sandbox LANGUAGES C CXX)

if(NOT ENGINE_DIR)
    message(FATAL_ERROR "ENGINE_DIR is not set. Build with Engine/Build.sh --project, or use a preset from CMakePresets.json.")
endif()
include("${ENGINE_DIR}/CMake/EngineProject.cmake")

engine_project(Sandbox)

# The scene benchmarks' smoke test: the square's scene measured for a second in a program of its
# own, and the report written
add_test(NAME SandboxGame.BenchmarkScenes COMMAND SandboxGame -BenchmarkScenes=1 -Only=Input/Square)
set_tests_properties(SandboxGame.BenchmarkScenes PROPERTIES
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;MOON_COOKED_DATA="
    PASS_REGULAR_EXPRESSION "1 scenes measured, 0 failed")
