# Projects and the Launcher

## The `.project` file

Every project has one, named after the project and sitting in the project's root folder:

```toml
# Sandbox.project
[Project]
Name = "Sandbox"
Id = "d477ab66-4a2a-49ed-8311-c837cbdae3e1"
Version = "0.1.0"
Description = "A place to try engine features."
```

| Key | Required | Meaning |
| --- | --- | --- |
| `Name` | yes | must match the file name and follow the name rules below |
| `Id` | no | a GUID that identifies the project even if it is renamed or moved |
| `Version` | no | the game's own version, default `0.1.0` |
| `Description` | no | shown to people |
| `StartupData` | no | the asset id of the data file the game reads at startup; see [Assets](Assets.md#startup-data) |
| `StartupScene` | no | the asset id of the scene the game starts in and the editor opens; see [Scenes](Scenes.md#the-startup-scene). The editor's **File → Set as Startup Scene** writes it |

`FProjectDescriptor` is plain data; the `FProjects` library reads and validates a file into one (`FProjects::LoadDescriptor(Path)`) and writes one back (`FProjects::SaveDescriptor(Descriptor, Path)`). [Guide 2](../Guides/02-CreatingAProject.md) creates a project with one.

### How a game finds its project

A built game is in `<Project>/Binaries/<Configuration>/<Name>`, so it looks for `<Name>.project` two folders up. Its assets are in the `Content/` folder next to that file. When the executable is somewhere else, pass the project file: `MyGame -Project=/path/to/MyGame.project`. Without a project file, the game does not start, and the error says where it looked.

### Name rules

The name becomes a folder, a C++ class prefix (`MSandboxGame`), a module and the executable, so it must:

- start with a letter;
- contain only letters, digits and underscores;
- be at most 32 characters;
- not be a name the engine build already uses (`Core`, `World`, `Engine`, `GameProgram`, `Launcher`, `Box2D`, ...), compared without regard to case.

`FProjects::ValidateName(Name)` applies these rules and explains what is wrong. The reserved names are the [engine's modules](Architecture.md#modules), its programs and the libraries it registers, since the project's gameplay module takes the project's name.

## Project layout

```text
MyGame/
  MyGame.project
  CMakeLists.txt          includes the engine, then engine_project(MyGame MODULES MyGame)
  CMakePresets.json       Debug / Development / Shipping; ENGINE_DIR points at the engine
  .clangd, .gitignore
  Content/                assets: images, fonts, data files, and their .meta files
  Config/                 optional settings files: Project.toml, Platforms/<Platform>.toml
  Source/MyGame/          gameplay module
  Intermediate/           build files (not in git)
  Binaries/               the built game (not in git)
```

[`engine_project`](BuildSystem.md#engine_project) builds the project, the [Assets](Assets.md) reference explains `Content/`, [Settings](Settings.md) explains `Config/`, and [guide 2](../Guides/02-CreatingAProject.md#what-you-get) walks through each file.

## Templates

New projects are copies of a template folder in `Engine/Templates/`. A template folder holds a `Template.toml`:

```toml
[Template]
Name = "Blank"
Description = "An empty game: one gameplay module that opens a window and quits on Escape."
```

Every other file is copied into the new project. While copying:

| In | Text | Becomes |
| --- | --- | --- |
| file and folder names | `__ProjectName__` | the project name |
| file contents | `{{ProjectName}}` | the project name |
| file contents | `{{ProjectId}}` | a new GUID |
| file contents | `{{EngineDirectory}}` | the absolute path of the engine folder |

Creating a project fails when the name is invalid or the target folder already has content. When a file cannot be written, or the template has no `.project` file, it fails and removes what it copied.

### Making a new template

1. Copy `Engine/Templates/Blank` to `Engine/Templates/<YourTemplate>`.
2. Change `Name` and `Description` in its `Template.toml`.
3. Add or change files, using the placeholders above.

The Launcher lists it immediately, and `-Template=<Name>`, the `Name` in its `Template.toml`, selects it from the command line. An engine test checks that the Blank template produces a loadable project with no placeholders left over; consider doing the same for yours.

## The Launcher

The Launcher (`Engine/Binaries/<Configuration>/Launcher`) is the project browser. It is built with the [UI layer](UI.md), following the approved Launcher v2 design.

![The launcher](../Images/Launcher.png)

### Views

The sidebar shows the engine's version and build, switches between the views and opens the documentation. At its bottom, the **TOOLCHAIN** card shows the compiler (and whether C++26 reflection is on), the CMake version and generator, and whether ccache was found, as they were when the Launcher was built, and the engine folder. In narrow windows the sidebar shows icons only.

| View | Does |
| --- | --- |
| **Projects** | the recent projects, most recent first, with a search field; each row shows a status chip (*Built · Development*, *Not built*, *Building…*, *Build failed* or *Folder not found*) and when it was last opened (*Today, 18:52*, *Yesterday*, *3 days ago*). Selecting one shows its details: a picture area, id, version, startup data, folder. The configuration control picks Debug, Development or Shipping. **Build & Run** builds and starts the game (double-clicking a row does the same); for a missing folder, **Locate Folder…** asks for the moved `.project` file and the list follows it. **Open in Editor** builds the project and starts its [editor](Editor.md) instead (from a Development build when Shipping is chosen, since Shipping has no editor). The **⋯** menu has **Show in Folder** and **Remove from List**, which forgets the project after a confirmation; the files stay. **Open Other…** picks any `.project` file. The **Output** panel shows the build state, a progress bar read from the build's `[step/steps]` lines, and the build log, colored by line. |
| **New Project** | template cards with a picture, the name (checked as you type: the name rules, a project of the same name, a folder that already exists), the folder, an optional description, the tree of files it will create, and **Create Project**. A new project shows "Created …" in Output. |
| **Templates** | the available templates; each card's **Use This Template** opens New Project with it. |

Every action shows its command-line twin under "Same as running", with a copy button: the build command for a project, and the `-NewProject` command for a new one. Notifications in the corner report a failed build, an error, or a copied command; a build that succeeds starts its program and closes the Launcher.

The details sit beside the list in wide windows and below it in narrow ones.

### Opening a project, step by step

1. Load and validate the `.project` file.
2. [Import new content](Assets.md#importing-fassetimporter): each new image, font or data file in `Content/` gets a `.meta` file with a new asset id.
3. Run [`Engine/Build.sh`](BuildSystem.md#buildsh) `<Configuration> --project <folder>` (Windows: `Build.bat`), streaming its output into the log.
4. If the build succeeds, start `<folder>/Binaries/<Configuration>/<Name>`, or `<Name>Editor` for **Open in Editor**, as a separate program, with the project folder as its working directory.
5. Once the program has started, the Launcher closes: the project's game or editor runs on its own. If the build fails, the Launcher stays open with the log.

### Settings

The Launcher remembers recent projects and when each was last opened, the last folder used for a new project, and the build configuration, in:

```text
~/.local/share/Engine/Launcher.toml       (Linux)
```

Whenever it starts with no recent projects, it adds each `Projects/<Folder>/<Folder>.project` next to `Engine/`.

### Command line

| Option | Effect |
| --- | --- |
| `-NewProject=Name` | create a project without opening a window, then exit (exit code 1 on failure) |
| `-Location=Folder` | where `-NewProject` creates it (default: current folder) |
| `-Template=Name` | which template (default: Blank) |
| `-ImportContent=File` | give the new content files of the project `File` their `.meta` files, then exit |
| `-NoSettings` | do not read or write the settings file |
| `-Verbose`, `-ExitAfterFrames=N`, `-Screenshot=File` | as for [every application](EngineModule.md#command-line-options-every-application-understands) |

## Code map

| Type | Module | Role |
| --- | --- | --- |
| `FProjectDescriptor` | Projects | the contents of a `.project` file, as plain data |
| `FProjectTemplate` | Projects | a template folder: its name, description and path |
| `FProjects` | Projects | the library over both: load, save and validate `.project` files, find templates, create projects from them |
| `MLauncher` | Launcher | the application client: starts the project browser, runs it each frame, and closes the launcher once a project's program started |
| `FProjectBrowserData` | Launcher | the project browser's state: the settings, the project list, the new-project form and the build that opens a project; the single source of truth, which only `FProjectBrowser` writes |
| `FProjectBrowser` | Launcher | the project browser's work, as static functions: list and select projects, create them from templates, build and open them, and describe the build output and each project's state for drawing |
| `SProjectBrowser` | Launcher | draws the window (sidebar, Projects, New Project, Templates) from the data and hands every click and edit to `FProjectBrowser` |
| `FLauncherSettings` | Launcher | what the launcher remembers between runs: recent projects, when each was opened, the last new-project folder and the build configuration |
| `FLauncherSettingsFile` | Launcher | reads and writes `FLauncherSettings` as a TOML file, and keeps its recent list |
| `MProjectBuildTask` | ProjectBuild | import content, build, then start the game, the editor or nothing; the Launcher's Build & Run and Open in Editor, and the editor's Build & Run, use it |
| [`FAssetImporter`](Assets.md#importing-fassetimporter) | Authoring | create the `.meta` files of new content |

The launcher's own code follows the [tool layout](CodingStandard.md#module-layout): `Private/ProjectBrowser/` holds `Data/`, `Library/` and `UI/`. A program has no `Public/` folder, since nothing links against it.
