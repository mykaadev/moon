# From source to program

<!-- route {"id": "build", "family": "start"} -->

*From a project folder to three programs.*

A project without C++ code needs no build. With code, the build compiles its modules and writes a main() function for the game, the editor and the command-line tool. It can also run the tests, and make the zip that players get.

## Build.bat

<!-- stop {"id": "build-bat", "file": "Engine/Build.bat", "from": "call :FindCompiler", "to": "set \"Result=%errorlevel%\"", "mark": ["call :FindCompiler", "call :FindDotNet", "\"%DotNet%\" \"%Tool%\" %*"], "checked": "e76af1cb3474"} -->

One command builds everything. It finds the C++ compiler and .NET, or downloads them one time. Then it starts the build tool, which is a C# program of the engine. Beside it, `LaunchMoon.bat` is the door for people: the first time it runs `BuildEngine.bat`, which calls this file, then it opens the Launcher.

[`Engine/Build.bat`](../../Build.bat)

## One engine, many projects

<!-- stop {"id": "build-project", "file": "Engine/Source/Programs/MoonBuild/MoonBuild.cs", "from": "SourceTree Engine = new(EngineFolder", "to": "Solution.Write(Tree);", "mark": ["SourceTree.HasCode(ProjectFolder)", "Tree = new(ProjectFolder, Engine, Chosen)"], "checked": "60bf34753805"} -->

The tool reads the engine first, then the project on top of it. The engine is built one time, in its own folder, and every project uses that. A project without code stops here: the programs of the engine open it.

[`Engine/Source/Programs/MoonBuild/MoonBuild.cs`](../../Source/Programs/MoonBuild/MoonBuild.cs)

## The rule of a module

<!-- stop {"id": "build-module", "file": "Engine/Source/Features/Physics3D/Physics3D.cs", "from": "class Physics3D", "to": null, "mark": ["Dependencies"], "checked": "9f7131b8ed0c"} -->

A module gives its name and the modules that it uses. This is all that one writes for the build.

[`Engine/Source/Features/Physics3D/Physics3D.cs`](../../Source/Features/Physics3D/Physics3D.cs)

## The files of a module

<!-- stop {"id": "build-files", "file": "Engine/Source/Programs/MoonBuild/SourceTree.cs", "from": "void AddModule(", "to": 39, "mark": ["/Private/Developer/", "Unit.Include.Add(", "/Shaders"], "checked": "afc5da878732"} -->

The tool finds the files of a module by their folders, so you can add a file and change no list. A module needs at least one `.cpp` file in `Private/`. Shipping builds leave out the files in `Private/Developer/`.

[`Engine/Source/Programs/MoonBuild/SourceTree.cs`](../../Source/Programs/MoonBuild/SourceTree.cs)

## A missing dependency

<!-- stop {"id": "build-check", "file": "Engine/Source/Programs/MoonBuild/SourceTree.cs", "from": "void CheckIncludes(", "to": 16, "mark": ["GetIncludes(Name)", "Wrong.Add("], "checked": "3bc3634ca7fa"} -->

A file can only include the modules that its rule names. The tool looks before it compiles anything, and tells you the name to add.

[`Engine/Source/Programs/MoonBuild/SourceTree.cs`](../../Source/Programs/MoonBuild/SourceTree.cs)

## Three programs

<!-- stop {"id": "engine-project", "file": "Engine/Source/Programs/MoonBuild/Programs.cs", "from": "static void AddThree(", "to": 19, "mark": ["AddGame(", "RunEditorShell(", "RunCliProgram("], "checked": "c098cacae5df"} -->

A project becomes a game, an editor and a command-line tool. The game links only the runtime modules. The other two also link the editor modules, those of the project and those of the engine, such as the brushes of the terrain. Shipping builds do not make these two.

[`Engine/Source/Programs/MoonBuild/Programs.cs`](../../Source/Programs/MoonBuild/Programs.cs)

## Generating the list

<!-- stop {"id": "lists", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "public static void AddModuleList(", "to": 45, "mark": ["CreateModule{Each.Name}", "GetContentFolders()", "WriteLayouts("], "checked": "7d1211726769"} -->

The tool writes a C++ file for each program, with one line for each module that has startup code or components and behaviors to register. The order puts each module after the modules that it uses. The file also names the `Content/` folder of each module that has one. A program that links the UI module also gets the preset layouts of its modules.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)

## The module list

<!-- stop {"id": "linked", "file": "Engine/Source/Engine/Core/Public/Core/Modules/Objects/MModule.h", "from": "Makes one of each linked module", "to": "CreateLinked()", "mark": ["CreateLinked()"], "checked": "30b17da873de"} -->

CreateLinked makes one object for each module in the program that has something to register. The build writes this function, so the list always agrees with the code that is linked.

[`Engine/Source/Engine/Core/Public/Core/Modules/Objects/MModule.h`](../../Source/Engine/Core/Public/Core/Modules/Objects/MModule.h)

## main() of the editor

<!-- stop {"id": "main-ed", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "public static string WriteMain(", "to": 6, "mark": ["int main("], "checked": "8613f73b0144"} -->

The tool writes this file too. Its one call gets the name of the project and the function that makes its game. So the editor can run a game that it does not know.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)

## Running the tests

<!-- stop {"id": "build-tests", "file": "Engine/Source/Programs/MoonBuild/TestList.cs", "from": "public static bool Run(SourceTree Tree, string Filter)", "to": 40, "mark": ["Choose(GetNames(Tree, All), Filter)", "RunOne(Each.Name, Each.Run)", "Parallel.ForEach("], "checked": "07f04173604c"} -->

The checks of the code and of the build run first. Each test after them is a program that ends with a good or a bad result. Those that open no window run at the same time, and the others one by one. The tool prints one line for each, and the Tests panel of the editor reads these lines.

[`Engine/Source/Programs/MoonBuild/TestList.cs`](../../Source/Programs/MoonBuild/TestList.cs)

## The zip for a friend

<!-- stop {"id": "build-share", "file": "Engine/Source/Programs/MoonBuild/Shared.cs", "from": "BeginStep(\"Pack\");", "to": "Ready to share", "mark": ["Content.FindLeftOut(", "ProgramStamp.Write(", "Trial.Run()", "ZipFile.CreateFromDirectory("], "checked": "05b66afc21ea"} -->

A shared game is the Shipping program with its content in one folder. The tool leaves out the scenes that you did not pick, and writes the icon and the name into the program. It also adds the cooked files of the meshes, so the game does not have to cut the meshes when it loads them, and the shaders of materials made of nodes. All of this goes into [packed files](../Technical/PackedFiles.md), and the key into the program when they are encrypted. Then it starts the game from that folder. Only a game that starts becomes a zip.

[`Engine/Source/Programs/MoonBuild/Shared.cs`](../../Source/Programs/MoonBuild/Shared.cs)

## Opening the code

<!-- stop {"id": "open-code", "file": "Engine/Source/Engine/Platform/Private/Platform/Libraries/LCodeEditorLibrary.cpp", "from": "TResult<FString> LCodeEditorLibrary::OpenSolution(", "to": null, "mark": ["LPlatformShellLibrary::HasProgramFor(\"sln\")", "FindProgram(Chosen)"], "checked": "da9080ca66e4"} -->

Open Code in IDE, in the editor and the Launcher, first writes the solution with the build tool. Then it opens it in the code editor picked in the settings. Automatic asks Windows which program opens `.sln` files; with none, it opens the folder in Visual Studio Code.

[`Engine/Source/Engine/Platform/Private/Platform/Libraries/LCodeEditorLibrary.cpp`](../../Source/Engine/Platform/Private/Platform/Libraries/LCodeEditorLibrary.cpp)
