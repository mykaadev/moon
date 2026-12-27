# Build System

**Most projects need no build.** A new project has no C++, so the editor opens it at once. You build when you add C++ code, or when you change the engine.

One command does all of it, `Engine\Build.bat`. There is nothing to install: the first build gets the C++ compiler and .NET by itself, and keeps them in `Engine\Intermediate\Toolchain`.

## Build and run

1. Go to the folder that contains `Engine`.
2. Open the Launcher with `Engine\LaunchMoon.bat`. When nothing is built yet, it runs `Engine\BuildEngine.bat` first, which is `Engine\Build.bat` for the engine and the Launcher.

3. Build a project and run its game:

   ```bat
   Engine\Build.bat --project Projects\Sandbox --run
   ```

The engine is built once, and all projects use it. A project can be in any folder of your computer.

## Options

| Option | What it does |
| --- | --- |
| `Debug`, `Development` or `Shipping` | Selects the configuration. The default is `Development`. |
| `--project <path>` | Builds the project in this folder |
| `--run` | Starts the game after the build. Without `--project`, this is the Launcher. |
| `--share` | Makes a zip of the game for a friend, in `Binaries/Share` of the project |
| `--test` | Runs the tests after the build |
| `--list` | Writes the names of the tests, and builds nothing |
| `--only <text>` | Runs only the tests with this text in their name. Put a comma between several |
| `--target <name>` | Builds only this program, such as `SandboxEditor` |
| `--clean` | Deletes the old output first |
| `--files` | Only writes the files for code editors |

For example, this builds and tests a project in `Debug`:

```bat
Engine\Build.bat Debug --project Projects\Sandbox --test
```

## Configurations

| Configuration | Use it to | Speed | Checks | Editor |
| --- | --- | --- | --- | --- |
| `Debug` | See the value of each variable in a debugger | Slow | Yes | Yes |
| `Development` | Work each day | Fast | Yes | Yes |
| `Shipping` | Give the game to players | Fastest | No | No |

A `Shipping` build also has no console and no developer panels.

If some code must not be in the released game, put it between these lines:

```cpp
#if !ENGINE_BUILD_SHIPPING
    DrawDebugLines();
#endif
```

`ENGINE_BUILD_DEBUG` and `ENGINE_BUILD_DEVELOPMENT` work the same way.

The compiler is Clang with its linker, LLD. `Debug` and `Development` write a `.pdb` file beside each program, for debuggers.

These two also compile `CoreMinimal.h` once for all files of the engine or a project, which makes the build faster. So a file that forgets to include it still builds there. `Shipping` and the code editor go without, and show the mistake.

## Open the code

Each build writes a solution, so your code editor knows the code:

| You use | Open |
| --- | --- |
| Rider or Visual Studio | `Sandbox.sln` in the folder of the project, or `Engine\Moon.sln` for the engine |
| Visual Studio Code | The folder of the project, or `Engine` for the engine. `Ctrl Shift B` builds it, and `F5` starts the editor of the game, or the Launcher, in a debugger. |

Select `Development`, then one of these, and press the Run button:

| Solution | Select | It starts |
| --- | --- | --- |
| `Moon.sln` | `Launcher` | The Launcher, which opens your projects |
| `Moon.sln` | `Insights` | The [profiler](Profiling.md) |
| `Moon.sln` | `Engine` | Builds the whole engine, then starts the Launcher. It holds the code of every module. |
| `Sandbox.sln` | `SandboxEditor` | The editor, with the project open. It holds the code of the project. |
| `Sandbox.sln` | `SandboxGame` | The game |
| `Sandbox.sln` | `Engine` | Builds the editor, then starts it with the project open. It holds the code of every engine module and program, so you can read it and stop in it. |

`Shipping` has no editor. There, each target of `Sandbox.sln` builds only the game.

To open the code with one click, select **Development > Open Code in IDE** in the editor, or **More (…) > Open Code in IDE** in the Launcher. It writes the solution and opens it in the code editor of **Settings > Editor > Code Editor**:

| Code Editor | Opens |
| --- | --- |
| Automatic | The solution in your program for `.sln` files. Without one, the folder in Visual Studio Code. |
| Rider or Visual Studio | The solution |
| VS Code | The folder of the project |
| Command | Your own command line, from **Code Editor Command**. `{File}` stands for the solution, `{Line}` for a line. |

The same setting opens a line of code from the [UI inspector](ToolUI.md).

Each build writes the solution again, so do not change it and do not add it to git. The files for Visual Studio Code are yours after the first build.

## Debug the code

1. Select `Debug`. `Development` stops on lines too, but does not show the values of variables.
2. Start `<Name>Editor` with the debugger: **Debug** in Rider, `F5` in Visual Studio and in Visual Studio Code. It builds first, so the program is never older than the code.

Visual Studio Code needs the extension **C/C++** of Microsoft, and asks to install it when you open the folder. To debug a program that already runs, attach to it. In Visual Studio Code, that is **Attach to a running program**.

When a [check](CoreTypes.md#checks) fails, the debugger stops on its line.

The `.pdb` file beside each program holds what a debugger needs: the lines, the variables, and how to show the types of the engine. A `TArray` shows its elements, an `FString` its text. To show a type of your own module in the same way, put a `.natvis` file beside the `.cs` file of the module. [Core.natvis](../../Source/Engine/Core/Core.natvis) is an example.

## The files of a project

To make a project, click **New Project** in the Launcher. It contains these files:

| File | Use |
| --- | --- |
| `Sandbox.project` | The name of the game and its first scene. A double click opens the editor. |
| `Content/` | Scenes, prefabs, pictures, sounds |
| `Config/` | The [settings](SettingsAndConsole.md) of the project, if it changes any |
| `Source/` | The [modules](Modules.md) of the game, if it has C++ code |

To add C++ code, select **Development > Add C++ Code and Restart** in the editor. It makes the first module and opens the editor again. After that, the same place says **Open Code in IDE**.

The build adds two folders. You can delete them:

| Folder | Content |
| --- | --- |
| `Binaries/<Configuration>` | The programs |
| `Intermediate` | Files of the build |

For a project `Sandbox`, the build makes these programs:

| Target | Program | Use |
| --- | --- | --- |
| `SandboxGame` | `Sandbox.exe` | The game |
| `SandboxEditor` | `SandboxEditor.exe` | The [editor](Editor.md) |
| `SandboxCLI` | `SandboxCLI.exe` | The [command-line tool](CommandLine.md) |
| `SandboxTests` | `SandboxTests.exe` | The tests of the module `Sandbox`, if it has any |

A project with no C++ code uses `MoonGame.exe`, `MoonEditor.exe` and `MoonCLI.exe` of the engine. Only a `Shipping` build gives it a program of its own, for the players.

### The files that a player gets

`--share` builds the game in `Shipping`, puts it in one folder, starts that copy to see that it works, and makes the zip. In the editor, this is [Zip Project](Editor.md#zip-your-project).

```
Moon Walk/
├─ Moon Walk.exe            with the icon, the name and the version
├─ Sandbox.project
├─ Packs/
│  ├─ Base.pack             the content of the project and of the engine, and Config
│  └─ Forest.pack           one for each chunk, if the project has any
└─ ThirdPartyNotices.txt
```

[Packed Files](PackedFiles.md) shows what is in them. With `Packed = false`, the folders `Content`, `Config`, `Modules` and `Intermediate/Cooked` are there instead.

The `.project` file says what goes in:

| Key | Use |
| --- | --- |
| `Title` | The name that players see. Without it, the name of the project |
| `Icon` | The id of a PNG or JPG picture. The build makes every size that Windows needs |
| `Version` | Goes in the name of the zip and in the properties of the program |
| `Scenes` | The ids of the scenes that go in. The first scene of the game always goes in. Without this key, every scene |
| `Packed` | `false` leaves the files as they are. Without this key, they go into packed files |
| `Encrypted` | `true` encrypts `Base.pack` |

A scene that stays out takes along what only it uses. An asset that no file uses stays in, because your code can load it by name.

The file `ThirdPartyNotices.txt` is next to the programs. It holds the licenses of the libraries. Always give it to players with the game.

## Rules

Each module has one small file with its name and the parts that it uses, in C#:

```csharp
class Weather : Module
{
    string[] Dependencies = ["Core", "World"];
}
```

A module that calls a library of Windows also names it, without `.lib`: `string[] System = ["bcrypt"];`. There is nothing else to set. The build finds the source files, shaders, tests and content by their folders.

If a file includes a module that the list does not have, the build stops and tells you the line to add:

```text
BRainBehavior.cpp includes "Audio/Subsystems/SSoundPlayerSubsystem.h" of Audio. Add "Audio" to the Dependencies of Weather.
```

| The class is | What it is |
| --- | --- |
| `Game` | The gameplay module of a project |
| `Module` | A part of the engine or of a game |
| `EditorModule` | A part that only the editor and the command-line tool have |
| `Program` | A program of the engine, such as the Launcher |
| `Library` | Code from other authors |

[Modules](Modules.md) shows how to make one.

## Common tasks

### Add a source file

Put the file in `Public` or `Private` of a module and build. The build finds it.

### Add a shader

Shaders are in the Slang language, in the folder `Shaders` of a module.

1. Add the file, for example `Engine/Source/Engine/Rendering/Shaders/Snow.slang`.
2. Build. In the code of the module, include `Shaders/Snow.spv.h`. The compiled shader is the array `SnowSpirv`.

A build after a change of the shader, or of a shader that it imports, also compiles the code that includes it.

When you change a shader while the game or the editor runs, the program compiles it again and shows the result. This does not work in `Shipping`.

### Add a library

Use only a library with one of these licenses: MIT, BSD, zlib, ISC, Boost, Apache 2.0, or public domain. Other licenses can force you to publish your code.

1. Add a class to `Engine/ThirdParty/Libraries.cs`:

   ```csharp
   class Box2D : Library
   {
       string Address = "https://github.com/erincatto/box2d/archive/refs/tags/v3.2.0.tar.gz";
       string Hash = "ffec747b27a2267016f8d0240d658c82d187fb2271fa0f69fcbe53fbc067180d";
       string[] Sources = ["src/*.c"];
       string[] Include = ["include"];
   }
   ```

   `Hash` is the SHA-256 hash of the file. The build stops if a download does not agree with it. `Settings`, at the top of `Engine/Source/Programs/MoonBuild/Libraries.cs`, lists all that a library can set.

2. Put the text of its license in `Engine/ThirdParty/Licenses/<Library>-LICENSE.txt`. The build adds it to `ThirdPartyNotices.txt`.

3. Add the name of the class to the `Dependencies` of the module that uses the library.

## Common build problems

| Message or problem | What to do |
| --- | --- |
| `Could not get` or `Could not download` | Make sure that the network works, then build again |
| `the engine's folder is ... letters long` | Move moon to a folder with a short path, such as `C:\moon`. The path can have 70 letters at most |
| `There must be one .project file in` | Give `--project` the folder of one project |
| `has no .cpp file in` | Add a `.cpp` file to `Private` of the module |
| `which does not exist. Did you mean` | Correct the name in the `Dependencies` of the module |
| `Add "Audio" to the Dependencies of` | Do what the message says |
| `Waiting for another build to end` | Another build runs. This one starts when it is done. |
| `MPROPERTY and MSTRUCT work in headers only` | Move the type to a `.h` file beside the `.cpp` |
| `undefined symbol: LReflectionLibrary::DescribeMembers<...>` | Give the type `MSTRUCT()`, or a property |
| `missing and no known rule to make it`, for a project in a folder with letters such as `é` | A Ninja on your `PATH` cannot read such names. Get [Ninja](https://github.com/ninja-build/ninja/releases) from its authors, or take yours off `PATH` so that the build gets its own |
| You get errors that make no sense | Build with `--clean` |

## Source

| File | Responsibility |
| --- | --- |
| `Engine/Build.bat` | Finds or gets the compiler and .NET, then starts the build tool |
| `Engine/BuildEngine.bat` | Builds the engine and the Launcher, and waits on an error so it can be read |
| `Engine/LaunchMoon.bat` | Opens the Launcher, after `BuildEngine.bat` when nothing is built yet |
| `Engine/Source/Programs/MoonBuild` | The build tool, a C# program |
| `Engine/ThirdParty/Libraries.cs` | The libraries |
