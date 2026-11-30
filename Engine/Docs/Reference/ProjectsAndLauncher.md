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

`FProjectDescriptor::Load(Path)` reads and validates it; `Save(Path)` writes it.

### Name rules

The name becomes a folder, a C++ class prefix (`MSandboxGame`), a module and the executable, so it must:

- start with a letter;
- contain only letters, digits and underscores;
- be at most 32 characters;
- not be a name the engine build already uses (`Core`, `Engine`, `Projects`, `GameProgram`, `Launcher`, ...), compared without regard to case.

`FProjectDescriptor::ValidateName(Name)` applies these rules and explains what is wrong.

## Project layout

```text
MyGame/
  MyGame.project
  CMakeLists.txt          includes the engine, then engine_project(MyGame MODULES MyGame)
  CMakePresets.json       Debug / Development / Shipping; ENGINE_DIR points at the engine
  .clangd, .gitignore
  Content/
  Source/MyGame/          gameplay module
  Intermediate/           build files (not in git)
  Binaries/               the built game (not in git)
```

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

Creating a project fails, without leaving files behind, when the name is invalid or the target folder already has content.

### Making a new template

1. Copy `Engine/Templates/Blank` to `Engine/Templates/<YourTemplate>`.
2. Change `Name` and `Description` in its `Template.toml`.
3. Add or change files, using the placeholders above.

The Launcher lists it immediately, and `-Template=<YourTemplate>` selects it from the command line. An engine test checks that the Blank template produces a loadable project with no placeholders left over; consider doing the same for yours.

## The Launcher

The Launcher (`Engine/Binaries/<Configuration>/Launcher`) is the project browser.

![The launcher](../Images/Launcher.png)

### Panels

| Panel | Does |
| --- | --- |
| **Projects** | recent projects, most recent first. **Open** builds and runs the selection (double-click does the same). **Remove from List** forgets it; the files stay. **Open Other...** picks any `.project` file. |
| **New Project** | template, name and folder; **Create Project** makes it and adds it to the list. |
| **Output** | build configuration for Open, status messages, and the live build log. **Cancel Build** stops a running build. |

The panels sit side by side in wide windows and stack vertically in narrow ones.

### Opening a project, step by step

1. Load and validate the `.project` file.
2. Run `Engine/Build.sh <Configuration> --project <folder>` (Windows: `Build.bat`), streaming its output into the log.
3. If the build succeeds, start `<folder>/Binaries/<Configuration>/<Name>` as a separate program, with the project folder as its working directory.
4. The Launcher stays open; you can open another project or rebuild after changing code.

### Settings

The Launcher remembers recent projects, the last folder used for a new project, and the build configuration, in:

```text
~/.local/share/Engine/Launcher.toml       (Linux)
```

On first start with no recent projects, it adds the projects found in the `Projects/` folder next to `Engine/`.

### Command line

| Option | Effect |
| --- | --- |
| `-NewProject=Name` | create a project without opening a window, then exit (exit code 1 on failure) |
| `-Location=Folder` | where `-NewProject` creates it (default: current folder) |
| `-Template=Name` | which template (default: Blank) |
| `-NoSettings` | do not read or write the settings file |
| `-Verbose`, `-ExitAfterFrames=N`, `-Screenshot=File` | as for every application |

## Code map

| Type | Module | Role |
| --- | --- | --- |
| `FProjectDescriptor` | Projects | load, save and validate `.project` files |
| `FProjectTemplate` | Projects | find templates, create projects from them |
| `MLauncher` | Launcher | the UI |
| `FLauncherSettings` | Launcher | the settings file |
| `MOpenProjectTask` | Launcher | build, then launch, one project |
