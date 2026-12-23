# From source to program

<!-- route {"id": "build", "family": "start"} -->

*From a project folder to three programs.*

A project without C++ code needs no build. With code, the build compiles its modules and writes a main() function for the game, the editor and the command-line tool. It can also run the tests, and make the zip that players get.

## Build.bat

<!-- stop {"id": "build-bat", "file": "Engine/Build.bat", "from": "call :FindCompiler", "to": "set \"Result=%errorlevel%\"", "mark": ["call :FindCompiler", "call :FindDotNet", "\"%DotNet%\" \"%Tool%\" %*"], "checked": "e76af1cb3474"} -->

One command builds everything. It finds the C++ compiler and .NET, or downloads them one time. Then it starts the build tool, which is a C# program of the engine. Beside it, `LaunchMoon.bat` is the door for people: the first time it runs `BuildEngine.bat`, which calls this file, then it opens the Launcher.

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

<!-- stop {"id": "lists", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "public static void AddModuleList(", "to": null, "mark": ["CreateModule{Each.Name}", "GetContentFolders()", "WriteLayouts("], "checked": "672e89cde1b6"} -->

The tool writes a C++ file for each program, with one line for each module that has startup code or components and behaviors to register. The order puts each module after the modules that it uses. The file also names the `Content/` folder of each module that has one. A program that links the UI module also gets the preset layouts of its modules.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)

## The module list

<!-- stop {"id": "linked", "file": "Engine/Source/Engine/Core/Public/Modules/MModule.h", "from": "Makes one of each linked module", "to": "CreateLinked()", "mark": ["CreateLinked()"], "checked": "30b17da873de"} -->

CreateLinked makes one object for each module in the program that has something to register. The build writes this function, so the list always agrees with the code that is linked.

[`Engine/Source/Engine/Core/Public/Modules/MModule.h`](../../Source/Engine/Core/Public/Modules/MModule.h)

## main() of the editor

<!-- stop {"id": "main-ed", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "public static string WriteMain(", "to": null, "mark": ["int main("], "checked": "8b0fe0a1cabe"} -->

The tool writes this file too. Its one call gets the name of the project and the function that makes its game. So the editor can run a game that it does not know.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)

## Running the tests

<!-- stop {"id": "build-tests", "file": "Engine/Source/Programs/MoonBuild/TestList.cs", "from": "public static bool Run(SourceTree Tree, string Filter)", "to": null, "mark": ["Choose(GetNames(Tree, All), Filter)", "RunOne(Each.Name, Each.Run)", "Parallel.ForEach("], "checked": "e39691078cbe"} -->

Each test is a program that ends with a good or a bad result. Those that open no window run at the same time, and the others one by one. The tool prints one line for each, and the Tests panel of the editor reads these lines.

[`Engine/Source/Programs/MoonBuild/TestList.cs`](../../Source/Programs/MoonBuild/TestList.cs)

## The zip for a friend

<!-- stop {"id": "build-share", "file": "Engine/Source/Programs/MoonBuild/Shared.cs", "from": "public static void Make(", "to": null, "mark": ["Content.FindLeftOut(", "ProgramStamp.Write(", "Trial.Run()", "ZipFile.CreateFromDirectory("], "checked": "edf1c05c1964"} -->

A shared game is the Shipping program with its content in one folder. The tool leaves out the scenes that you did not pick, and writes the icon and the name into the program. Then it starts the game from that folder. Only a game that starts becomes a zip.

[`Engine/Source/Programs/MoonBuild/Shared.cs`](../../Source/Programs/MoonBuild/Shared.cs)

## Opening the code

<!-- stop {"id": "open-code", "file": "Engine/Source/Engine/Platform/Private/Platform/Library/FCodeEditor.cpp", "from": "TResult<FString> FCodeEditor::OpenSolution(", "to": null, "mark": ["FPlatformShell::HasProgramFor(\"sln\")", "FindProgram(Chosen)"], "checked": "40fab17d999b"} -->

Open Code in IDE, in the editor and the Launcher, first writes the solution with the build tool. Then it opens it in the code editor picked in the settings. Automatic asks Windows which program opens `.sln` files; with none, it opens the folder in Visual Studio Code.

[`Engine/Source/Engine/Platform/Private/Platform/Library/FCodeEditor.cpp`](../../Source/Engine/Platform/Private/Platform/Library/FCodeEditor.cpp)
