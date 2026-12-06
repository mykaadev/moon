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

add_subdirectory(Source/Runtime/Core)
add_subdirectory(Source/Runtime/Assets)
add_subdirectory(Source/Runtime/World)
add_subdirectory(Source/Runtime/Physics2D)
add_subdirectory(Source/Runtime/Physics3D)
add_subdirectory(Source/Runtime/Terrain)
add_subdirectory(Source/Runtime/UI)
add_subdirectory(Source/Runtime/Engine)
add_subdirectory(Source/Runtime/Projects)
add_subdirectory(Source/Developer/Authoring)
add_subdirectory(Source/Developer/ProjectBuild)
add_subdirectory(Source/Programs/Game)
add_subdirectory(Source/Programs/Editor)
add_subdirectory(Source/Programs/CLI)

# A check of the finished build that keeps rebuilds short: every module's library is a thin
# archive, and every module's Tests/ folder is looked for again at each build
if(ENGINE_BUILD_TESTS)
    get_property(EngineModules GLOBAL PROPERTY ENGINE_MODULES)
    set(ModuleLibraries "")
    set(ModuleFolders "")
    foreach(Module IN LISTS EngineModules)
        string(APPEND ModuleLibraries "$<TARGET_FILE:${Module}>|")
        string(APPEND ModuleFolders "$<TARGET_PROPERTY:${Module},SOURCE_DIR>|")
    endforeach()
    _engine_add_test(Engine.BuildCheck COMMAND "${CMAKE_COMMAND}" "-DLibraries=${ModuleLibraries}" "-DFolders=${ModuleFolders}" "-DBuildDirectory=${CMAKE_BINARY_DIR}" -P "${ENGINE_CMAKE_DIR}/CheckBuild.cmake")
endif()

if(PROJECT_IS_TOP_LEVEL)
    add_subdirectory(Source/Programs/Launcher)
    # The profiler's viewer reads what Debug and Development builds record; Shipping builds record nothing
    get_property(EngineMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(EngineMultiConfig OR NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
        add_subdirectory(Source/Programs/Insights)
    endif()
endif()
