# The engine. Builds on its own (engine libraries, the Launcher and the engine tests),
# and is also included by game projects, which then build only what they use

cmake_minimum_required(VERSION 3.30)
project(Engine VERSION 0.1.0 LANGUAGES C CXX)

include(CMake/EngineSettings.cmake)
include(CMake/EngineModule.cmake)
include(CMake/EngineTemplates.cmake)

option(ENGINE_BUILD_TESTS "Build the engine's own tests" ${PROJECT_IS_TOP_LEVEL})
if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
endif()

include(ThirdParty/ThirdParty.cmake)

# Every folder of Source/<Group>/ that holds a CMakeLists.txt is a module or a program: adding
# the folder adds it, and its own engine_module or engine_program line names what it depends on
file(GLOB EngineFolders CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Source/*/*/CMakeLists.txt")
foreach(FolderFile IN LISTS EngineFolders)
    cmake_path(GET FolderFile PARENT_PATH Folder)
    add_subdirectory("${Folder}")
endforeach()

# Fails when the static libraries are not thin archives, which keep rebuilds short
if(ENGINE_BUILD_TESTS)
    _engine_add_test(Engine.BuildCheck COMMAND "${CMAKE_COMMAND}" "-DLibrary=$<TARGET_FILE:Core>" -P "${ENGINE_CMAKE_DIR}/CheckBuild.cmake")
    set_tests_properties(Engine.BuildCheck PROPERTIES SKIP_RETURN_CODE 77)
    engine_compile_templates()
    engine_test_templates()
endif()
