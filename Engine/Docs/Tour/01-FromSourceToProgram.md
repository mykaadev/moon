# From source to program

<!-- route {"id": "build", "family": "start"} -->

*How a project becomes a game and an editor.*

The build finds a project's modules, compiles them, and writes each program's main().

## Build.sh

<!-- stop {"id": "build-sh", "file": "Engine/Build.sh", "from": "# Configure only the first time", "to": 15, "mark": ["cmake -S", "cmake --build"], "checked": "80834d402fa3"} -->

Builds everything with one command: it finds the project, configures CMake the first time, and builds. With --run it starts the program too.

[`Engine/Build.sh`](../../Build.sh)

## A project's build file

<!-- stop {"id": "build-project", "file": "Engine/Templates/Blank/CMakeLists.txt", "from": "include(\"${ENGINE_DIR}", "to": "engine_project(", "mark": ["engine_project("], "checked": "569aceb4602f"} -->

A project's whole build setup is one call.

[`Engine/Templates/Blank/CMakeLists.txt`](../../Templates/Blank/CMakeLists.txt)

## A module's build file

<!-- stop {"id": "build-module", "file": "Engine/Source/Engine/Physics3D/CMakeLists.txt", "from": "engine_module(", "to": 4, "mark": ["PUBLIC_DEPS", "PRIVATE_DEPS"], "checked": "92c55f1633b4"} -->

Names a module and the modules it depends on.

[`Engine/Source/Engine/Physics3D/CMakeLists.txt`](../../Source/Engine/Physics3D/CMakeLists.txt)

## engine_module

<!-- stop {"id": "engine-module", "file": "Engine/CMake/EngineModule.cmake", "from": "function(engine_module Name)", "to": "set_property(GLOBAL APPEND PROPERTY ENGINE_STARTUP_MODULES", "mark": ["file(GLOB_RECURSE Sources", "add_library(${Name} STATIC", "M${Name}Module.cpp"], "checked": "eadbe85e279d"} -->

Compiles the files of a module into a library and looks for a startup file. Files are found by folder, so adding one needs no change to the build. Files under `Private/Developer/` are left out of Shipping builds, and `KIND Editor` marks a module only editors and command-line tools link.

[`Engine/CMake/EngineModule.cmake`](../../CMake/EngineModule.cmake)

## engine_project

<!-- stop {"id": "engine-project", "file": "Engine/CMake/EngineModule.cmake", "from": "function(engine_project Name)", "to": "_engine_add_module_list(${Name}Game)", "mark": ["file(GLOB ModuleFiles", "GameMain.cpp.in", "add_executable(${Name}Game"], "checked": "be8cce5dd568"} -->

Finds a project's modules, fills in the main() template, and links the game with the runtime ones. The editor is built the same way, from all of them plus the engine's editor modules.

[`Engine/CMake/EngineModule.cmake`](../../CMake/EngineModule.cmake)

## Generating the list

<!-- stop {"id": "lists", "file": "Engine/CMake/EngineModule.cmake", "from": "function(_engine_write_module_lists)", "to": "endfunction()", "mark": ["_engine_order_module", "CreateModule${Module}", "file(WRITE"], "checked": "2dc0f1a948ce"} -->

CMake writes the list. For each program, it walks the linked modules in dependency order and generates one line of C++ for each module with a startup file. It also writes the order to a file, which a test checks: each module comes after every module it links.

[`Engine/CMake/EngineModule.cmake`](../../CMake/EngineModule.cmake)

## The module list

<!-- stop {"id": "linked", "file": "Engine/Source/Engine/Core/Public/Modules/MModule.h", "from": "Makes one of each module", "to": "ShutdownAll(", "mark": ["CreateLinked()"], "checked": "5a32faacfe68"} -->

CreateLinked makes every module of the program, with dependencies first. The build writes its body, so nothing is looked up at run time and no module can be missing. Only modules with startup code are listed.

[`Engine/Source/Engine/Core/Public/Modules/MModule.h`](../../Source/Engine/Core/Public/Modules/MModule.h)

## main() of the editor

<!-- stop {"id": "main-ed", "file": "Engine/CMake/Templates/EditorMain.cpp.in", "from": "int main", "to": 4, "mark": ["RunEditorProgram"], "checked": "b27cd6d9349f"} -->

The build writes main() for each program from a template, with the project's name filled in. The editor's main() hands over to RunEditorProgram, along with the function that makes the project's game.

[`Engine/CMake/Templates/EditorMain.cpp.in`](../../CMake/Templates/EditorMain.cpp.in)
