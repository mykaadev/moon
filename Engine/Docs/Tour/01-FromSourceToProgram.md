# From source to program

<!-- route {"id": "build", "family": "start"} -->

*From a project folder to two programs.*

The build compiles the modules of a project and writes a main() function for the game and one for the editor.

## Build.sh

<!-- stop {"id": "build-sh", "file": "Engine/Build.sh", "from": "# Configure only the first time", "to": 15, "mark": ["cmake -S", "cmake --build"], "checked": "80834d402fa3"} -->

One script builds a project. CMake configures the project the first time, and later runs only compile what changed.

[`Engine/Build.sh`](../../Build.sh)

## A project's build file

<!-- stop {"id": "build-project", "file": "Engine/Templates/Shared/CMakeLists.txt", "from": "include(\"${ENGINE_DIR}", "to": "engine_project(", "mark": ["engine_project("], "checked": "569aceb4602f"} -->

This call is all that a project needs to build. The engine finds its modules and does the rest.

[`Engine/Templates/Shared/CMakeLists.txt`](../../Templates/Shared/CMakeLists.txt)

## A module's build file

<!-- stop {"id": "build-module", "file": "Engine/Source/Engine/Physics3D/CMakeLists.txt", "from": "engine_module(", "to": 4, "mark": ["PUBLIC_DEPS", "PRIVATE_DEPS"], "checked": "92c55f1633b4"} -->

A module gives its name and the modules that it uses. Public dependencies also reach the code that uses this module, and private ones stay inside.

[`Engine/Source/Engine/Physics3D/CMakeLists.txt`](../../Source/Engine/Physics3D/CMakeLists.txt)

## engine_module

<!-- stop {"id": "engine-module", "file": "Engine/CMake/EngineModule.cmake", "from": "function(engine_module Name)", "to": "set_property(GLOBAL APPEND PROPERTY ENGINE_STARTUP_MODULES", "mark": ["file(GLOB_RECURSE Sources", "add_library(${Name} STATIC", "M${Name}Module.cpp"], "checked": "c503289b756e"} -->

This function makes a library from the source files of a module. It finds the files by folder, so you can add a file and change no list. If the module has a startup file, the build adds it to a list. Shipping builds leave out the files in `Private/Developer/`, and copy the `Content/` folder of the module beside the game. `TYPE Editor` makes a module that only the editor and the command-line program link.

[`Engine/CMake/EngineModule.cmake`](../../CMake/EngineModule.cmake)

## engine_project

<!-- stop {"id": "engine-project", "file": "Engine/CMake/EngineModule.cmake", "from": "function(engine_project Name)", "to": "_engine_add_module_list(${Name}Game)", "mark": ["file(GLOB ModuleFiles", "GameMain.cpp.in", "add_executable(${Name}Game"], "checked": "ebffebd5c82a"} -->

This function finds the modules of a project, makes a main() file from a template, and links the game. The game links only the runtime modules. The editor also links the editor modules.

[`Engine/CMake/EngineModule.cmake`](../../CMake/EngineModule.cmake)

## Generating the list

<!-- stop {"id": "lists", "file": "Engine/CMake/EngineModule.cmake", "from": "function(_engine_write_module_lists)", "to": "endfunction()", "mark": ["_engine_get_linked_modules", "CreateModule${Module}", "file(WRITE"], "checked": "aea4f85652f6"} -->

CMake writes a C++ file for each program, with one line for each module that has startup code. The order puts each module after the modules that it uses. The file also names the `Content/` folder of each module that has one. A program that links the UI module also gets the preset layouts from the `Config/Layouts/` folders of the program and its modules.

[`Engine/CMake/EngineModule.cmake`](../../CMake/EngineModule.cmake)

## The module list

<!-- stop {"id": "linked", "file": "Engine/Source/Engine/Core/Public/Modules/MModule.h", "from": "Makes one of each module", "to": "CreateLinked()", "mark": ["CreateLinked()"], "checked": "64be92fc15cd"} -->

CreateLinked makes one object for each module in the program. The build writes this function, so the list always agrees with the code that is linked.

[`Engine/Source/Engine/Core/Public/Modules/MModule.h`](../../Source/Engine/Core/Public/Modules/MModule.h)

## main() of the editor

<!-- stop {"id": "main-ed", "file": "Engine/CMake/Templates/EditorShellMain.cpp.in", "from": "int main", "to": 4, "mark": ["RunEditorShell"], "checked": "5a6207b99ccf"} -->

The build makes this file from a template and puts in the name of the project. CreateGame makes the project's game, so the editor can run a game that it does not know.

[`Engine/CMake/Templates/EditorShellMain.cpp.in`](../../CMake/Templates/EditorShellMain.cpp.in)
