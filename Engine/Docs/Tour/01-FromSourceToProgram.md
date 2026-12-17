# From source to program

<!-- route {"id": "build", "family": "start"} -->

*From a project folder to two programs.*

A project without C++ code needs no build. With code, the build compiles its modules and writes a main() function for the game and one for the editor.

## Build.bat

<!-- stop {"id": "build-bat", "file": "Engine/Build.bat", "from": "call :FindCompiler", "to": "set \"Result=%errorlevel%\"", "mark": ["call :FindCompiler", "call :FindDotNet", "\"%DotNet%\" \"%Tool%\" %*"], "checked": "e76af1cb3474"} -->

One command builds everything. It finds the C++ compiler and .NET, or downloads them one time. Then it starts the build tool, which is a C# program of the engine.

[`Engine/Build.bat`](../../Build.bat)

## One engine, many projects

<!-- stop {"id": "build-project", "file": "Engine/Source/Programs/MoonBuild/MoonBuild.cs", "from": "SourceTree Engine = new(EngineFolder", "to": "Solution.Write(Tree);", "mark": ["SourceTree.HasCode(ProjectFolder)", "Tree = new(ProjectFolder, Engine, Chosen)"], "checked": "6cdfcb7eeef6"} -->

The tool reads the engine first, then the project on top of it. The engine is built one time, in its own folder, and every project uses that. A project without code stops here: the programs of the engine open it.

[`Engine/Source/Programs/MoonBuild/MoonBuild.cs`](../../Source/Programs/MoonBuild/MoonBuild.cs)

## The rule of a module

<!-- stop {"id": "build-module", "file": "Engine/Source/Engine/Physics3D/Physics3D.cs", "from": "class Physics3D", "to": null, "mark": ["Dependencies"], "checked": "9f7131b8ed0c"} -->

A module gives its name and the modules that it uses. This is all that one writes for the build.

[`Engine/Source/Engine/Physics3D/Physics3D.cs`](../../Source/Engine/Physics3D/Physics3D.cs)

## The files of a module

<!-- stop {"id": "build-files", "file": "Engine/Source/Programs/MoonBuild/SourceTree.cs", "from": "void AddModule(", "to": null, "mark": ["/Private/Developer/", "Unit.Include.Add(", "/Shaders"], "checked": "ef0bc2db0c80"} -->

The tool finds the files of a module by their folders, so you can add a file and change no list. Shipping builds leave out the files in `Private/Developer/`.

[`Engine/Source/Programs/MoonBuild/SourceTree.cs`](../../Source/Programs/MoonBuild/SourceTree.cs)

## A missing dependency

<!-- stop {"id": "build-check", "file": "Engine/Source/Programs/MoonBuild/SourceTree.cs", "from": "void CheckIncludes(", "to": null, "mark": ["GetIncludes(Name)", "Wrong.Add("], "checked": "eaf4c72e356e"} -->

A file can only include the modules that its rule names. The tool looks before it compiles anything, and tells you the name to add.

[`Engine/Source/Programs/MoonBuild/SourceTree.cs`](../../Source/Programs/MoonBuild/SourceTree.cs)

## Three programs

<!-- stop {"id": "engine-project", "file": "Engine/Source/Programs/MoonBuild/Programs.cs", "from": "static void AddThree(", "to": null, "mark": ["AddGame(", "RunEditorShell(", "RunCliProgram("], "checked": "2fdbfecd1b4d"} -->

A project becomes a game, an editor and a command-line tool. The game links only the runtime modules. The other two also link the editor modules, and Shipping builds do not make them.

[`Engine/Source/Programs/MoonBuild/Programs.cs`](../../Source/Programs/MoonBuild/Programs.cs)

## Generating the list

<!-- stop {"id": "lists", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "public static void AddModuleList(", "to": null, "mark": ["CreateModule{Each.Name}", "GetContentFolders()", "WriteLayouts("], "checked": "e9cf8768eafc"} -->

The tool writes a C++ file for each program, with one line for each module that has startup code. The order puts each module after the modules that it uses. The file also names the `Content/` folder of each module that has one. A program that links the UI module also gets the preset layouts of its modules.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)

## The module list

<!-- stop {"id": "linked", "file": "Engine/Source/Engine/Core/Public/Modules/MModule.h", "from": "Makes one of each linked module", "to": "CreateLinked()", "mark": ["CreateLinked()"], "checked": "51a3e3f3142e"} -->

CreateLinked makes one object for each module in the program. The build writes this function, so the list always agrees with the code that is linked.

[`Engine/Source/Engine/Core/Public/Modules/MModule.h`](../../Source/Engine/Core/Public/Modules/MModule.h)

## main() of the editor

<!-- stop {"id": "main-ed", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "public static string WriteMain(", "to": null, "mark": ["int main("], "checked": "eafd70362dea"} -->

The tool writes this file too. Its one call gets the name of the project and the function that makes its game, so the editor can run a game that it does not know.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)
