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

# The occlusion wall hides most of the crate field from the camera; a culling that keeps a mesh
# counted as seen once it was seen, such as by never clearing what it saw, hides none. Shipping
# traces no counters, so the test runs in the other builds
if(NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
    add_test(NAME SandboxGame.OcclusionHides
        COMMAND "${CMAKE_COMMAND}" "-DGame=$<TARGET_FILE:SandboxGame>" -DScene=CullingAndLod/OcclusionWall
            -DKey=Render.Occluded -DMinimum=10000 "-DOutput=${CMAKE_CURRENT_BINARY_DIR}/OcclusionHides"
            -P "${ENGINE_DIR}/CMake/CheckBenchmarkReport.cmake")
    set_tests_properties(SandboxGame.OcclusionHides PROPERTIES
        ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen;MOON_COOKED_DATA="
        LABELS "Gpu" TIMEOUT "120")
endif()
