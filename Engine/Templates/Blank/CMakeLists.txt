cmake_minimum_required(VERSION 3.30)
project({{ProjectName}} LANGUAGES C CXX)

if(NOT ENGINE_DIR)
    message(FATAL_ERROR "ENGINE_DIR is not set. Build with Engine/Build.sh --project, or use a preset from CMakePresets.json.")
endif()
include("${ENGINE_DIR}/CMake/EngineProject.cmake")

engine_project({{ProjectName}}
    MODULES  {{ProjectName}}
)
