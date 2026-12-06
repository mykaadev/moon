# The engine. Builds on its own (engine libraries, the Launcher and the engine tests),
# and is also included by game projects, which then build only what they use

cmake_minimum_required(VERSION 3.30)
project(Engine VERSION 0.1.0 LANGUAGES C CXX)

include(CMake/EngineSettings.cmake)
include(CMake/EngineModule.cmake)

option(ENGINE_BUILD_TESTS "Build the engine's own tests" ${PROJECT_IS_TOP_LEVEL})
if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
endif()

include(ThirdParty/ThirdParty.cmake)

add_subdirectory(Source/Engine/Core)
add_subdirectory(Source/Engine/Assets)
add_subdirectory(Source/Engine/World)
add_subdirectory(Source/Engine/Physics2D)
add_subdirectory(Source/Engine/Physics3D)
add_subdirectory(Source/Engine/Terrain)
add_subdirectory(Source/Engine/UI)
add_subdirectory(Source/Engine/Projects)
add_subdirectory(Source/Engine/Platform)
add_subdirectory(Source/Engine/Input)
add_subdirectory(Source/Engine/Audio)
add_subdirectory(Source/Engine/Rendering)
add_subdirectory(Source/Engine/GameUI)
add_subdirectory(Source/Engine/Application)
add_subdirectory(Source/Engine/Authoring)
add_subdirectory(Source/Engine/ProjectBuild)
add_subdirectory(Source/Programs/Game)
add_subdirectory(Source/Programs/Editor)
add_subdirectory(Source/Programs/CLI)

# Fails when the static libraries are not thin archives, which keep rebuilds short
if(ENGINE_BUILD_TESTS)
    _engine_add_test(Engine.BuildCheck COMMAND "${CMAKE_COMMAND}" "-DLibrary=$<TARGET_FILE:Core>" -P "${ENGINE_CMAKE_DIR}/CheckBuild.cmake")
    set_tests_properties(Engine.BuildCheck PROPERTIES SKIP_RETURN_CODE 77)
endif()

if(PROJECT_IS_TOP_LEVEL)
    add_subdirectory(Source/Programs/Launcher)
    # The profiler's viewer reads what Debug and Development builds record; Shipping builds record nothing
    get_property(EngineMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(EngineMultiConfig OR NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
        add_subdirectory(Source/Programs/Insights)
    endif()
endif()
