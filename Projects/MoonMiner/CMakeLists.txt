cmake_minimum_required(VERSION 3.30)
project(MoonMiner LANGUAGES C CXX)

if(NOT ENGINE_DIR)
    message(FATAL_ERROR "ENGINE_DIR is not set. Build with Engine/Build.sh --project, or use a preset from CMakePresets.json.")
endif()
include("${ENGINE_DIR}/CMake/EngineProject.cmake")

engine_project(MoonMiner)

# The game links only the modules its module names: a 2D game without terrain registers no
# Terrain module
add_test(NAME MoonMinerGame.NamedModules COMMAND MoonMinerGame -ExitAfterFrames=1)
set_tests_properties(MoonMinerGame.NamedModules PROPERTIES
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;MOON_COOKED_DATA="
    PASS_REGULAR_EXPRESSION "Registered the modules:[^\n]*Physics2D"
    FAIL_REGULAR_EXPRESSION "Registered the modules:[^\n]*Terrain")
