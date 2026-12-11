# Modules

How the engine is cut into modules, what each module owns, and the one way a module adds something to the engine. Every engine module, every editor module, every program and every game module follows this page. For the build calls, read [Build System](BuildSystem.md); for the folders inside a module, [Coding Standard](CodingStandard.md#module-layout).

**One class, one hook, descs into registries got by type. A key is a type or an exported constant, never a literal.**

```cpp
// Engine/Source/Engine/Audio/Private/MAudioModule.cpp
class MAudioModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.Get<MAssetKinds>().Register({.Kind = FAudioNames::Sound, .Extensions = {"wav", "ogg"}, .Noun = "sound",
                                                .Icon = EUIIcon::Waveform, .Hue = EUIHue::Teal});
        Registries.Get<MSettings>().Register<FAudioSettings>({.Prefix = FAudioNames::Settings, .Section = FAudioNames::Settings});
        Registries.Get<MComponentRegistry>().Register<FSoundComponent>({.Icon = EUIIcon::Speaker, .Hue = EUIHue::Teal});
        Registries.Get<MComponentRegistry>().RegisterSubsystem<MAudio>({.Scope = ESubsystemScope::Session, .Phase = EFramePhase::AfterWorld});
        Registries.Get<MComponentRegistry>().RegisterSubsystem<MSoundPlayer>({.Scope = ESubsystemScope::World, .Group = ETickGroup::PostPhysics});
        Registries.Get<MDebugDraw>().Register({.Name = FAudioNames::ShowSounds, .Group = FDebugGroups::World});
        FAudioDeveloper::Register(Registries); // the Audio Mixer panel; empty in Shipping
    }
};

IMPLEMENT_MODULE(MAudioModule)
```

```cpp
// Engine/Source/Editor/AudioEditor/Private/MAudioEditorModule.cpp
class MAudioEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.Get<MAssetEditors>().Register({.Kind = FAudioNames::Sound, .Describe = &FSoundFacts::Describe,
                                                  .MakeThumbnail = &FSoundFacts::MakeThumbnail, .CreateDocument = &SSoundEditor::Create});
        Registries.Get<MComponentEditors>().Register<FSoundComponent>({.DrawSelected = &FSoundFacts::DrawRange,
                                                                       .PlaceEntries = {{.Label = "Sound", .Group = FPlaceGroups::Audio}}});
    }
};

IMPLEMENT_MODULE(MAudioEditorModule)
```

That is the whole pattern. A module has **one** class in **one** file with **one** hook, `Register`. In it, the module calls `Register(desc)` on registries it gets by type. No other code names the module, its kinds or its panels. Titles and labels are plain text; every key (`.Kind`, `.Prefix`, `.Name`, `.Group`, panel and menu ids) is a constant the owner exports.

## What a module owns

A module owns a feature from end to end. Everything below lives in the module that owns the data, never in a program or in a lower module.

| It owns | Example (Audio) | Registered into |
| --- | --- | --- |
| its types: components, behaviors, data structs, scene settings | `FSoundComponent` | `MComponentRegistry` |
| its subsystems, world and session | `MSoundPlayer` (world), `MAudio` (session) | `MComponentRegistry` |
| its asset kinds, with icon and hue | `Sound` | `MAssetKinds` |
| its settings, as one reflected struct | `FAudioSettings` (`audio.Volume`, the bus volumes) | `MSettings` |
| its commands (console, palette, CLI, menus) | `audio.play`, `audio.mute` | `MCommands` |
| its views and debug drawing | `show sounds` | `MDebugDraw`, `MRenderViews` |
| its runtime panels (games and editor) | the Audio Mixer | `MUIPanelRegistry`, from `Developer/` |
| its tools parts: import settings, new-asset text, cook, content checks | a sound file that does not decode | `MAssetTools`, `MContentChecks`, from `AudioEditor` |
| its editor parts | Sound Editor, waveform thumbnail, placed-sound range | the editor registries, from `AudioEditor` |

## The hook

`Register(MRegistries&)` runs once per program, the CLI and tests too, in dependency order: a module runs after every module its `engine_module` line names. It only adds descs. It creates nothing and calls no service.

What used to need a second hook is a subsystem now:

- **Services are session subsystems.** `MAudio`, `MInput`, `MRenderAssets` and the asset loader are registered like world subsystems, with `.Scope = ESubsystemScope::Session`. The session makes them; anyone finds them with `Session.Get<MAudio>()`. There is no second lookup and no second publish.
- **Startup work is the subsystem's `Initialize(MSession&)`**, and shutdown work its `Deinitialize()`. Session subsystems initialize in module dependency order and deinitialize in reverse.
- **A subsystem runs in a world tick group or a host frame phase, never both.** `.Group = ETickGroup::{PrePhysics, Physics, PostPhysics, Late}` runs inside world steps, in game time. `.Phase = EFramePhase::{BeginFrame, AfterWorld, BeforeRender}` runs once per host frame, in real time, whether or not a world runs: input, audio, asset reloads. So the editor plays a sound with no world running, and input ignores `slomo`.

### Startup order

Every program that runs a session (the Game, the Editor, a `<Project>Editor`) starts in this order. The CLI and tests stop after step 3.

1. `MModule::CreateLinked()` makes one of each linked module.
2. `MModule::RegisterAll(Modules, Registries)` calls every `Register`, then `Registries.Validate()`: every `AssetType(...)` marker, `Options(...)` provider and `Requires` names something registered. Then every registry **freezes**: a later `Register` is a check failure, so a desc pointer kept by a hot path never moves and job workers read registries without locks.
3. The settings files load into `MSettings`, which already knows every setting.
4. The host makes its objects and puts them into the session: `MWindow`, `MRenderer`, `MJobSystem`, `MSettings`, `MUIContext` and `MAssetRegistry`, made with `MAssetRegistry::Create(Registries.Get<MAssetKinds>(), ...)`. A subsystem gets these with `Session.Get<T>()`.
5. The session makes and initializes every session subsystem.
6. Worlds load and make their world subsystems.

### Settings

A module's settings are one reflected struct. Its fields are marked `MPROPERTY(Setting, ...)`; the name of each setting is the prefix plus the field name (`audio.Volume`).

```cpp
struct FAudioSettings final
{
    MPROPERTY(Setting, Range(0, 1), Description("The volume of every sound"))
    float Volume = 1.0f;
};
```

- The subsystem reads `Settings.Get<FAudioSettings>()` in `Initialize`, so a saved value applies from the first frame. It gets `OnSettingsChanged()` when a value changes after that.
- The Settings window draws each struct with the property grid, in its `Section`.
- `TSetting<T>` stays for console-only values that belong to no section.

### Asset changes

A subsystem that caches decoded assets overrides `OnAssetsChanged(TSpan<const FAssetId> Changed)`. The session calls it once per frame with the assets that changed on disk. Each subsystem keeps the ids of its own kinds. Nothing polls by kind name.

### Debug drawing

A debug category is a desc in `MDebugDraw` with a `Group` (for the View menu, the Show menu and `show`). Shapes come from one place: `MSubsystem::AddDebugShapes(Debug, Alpha, Out)`. In Shipping `MDebugDraw` exists but is empty, and no shapes are drawn. So `Get<MDebugDraw>()` works in every build.

## Keys

| A thing is keyed by | When | Example |
| --- | --- | --- |
| its reflected type | a C++ type exists | `FSoundComponent`, `MAudio`, `FAudioSettings` |
| an `FName` constant its owner exports | everything else: asset kinds, panels, commands, menus, setting prefixes, debug categories, gatherers, place groups | `FAudioNames::Sound`, `FAudioNames::MixerPanel` |

```cpp
// Audio/Public/Audio/AudioNames.h
struct FAudioNames final
{
    /** The asset kind of a sound file */
    static constexpr FName Sound{"Sound"};

    /** The Audio Mixer panel; saved in layouts, so it never changes */
    static constexpr FName MixerPanel{"Audio.Mixer"};
};
```

- An `FName` is a name and the hash of its lowercase form, made at compile time. Comparing two of them compares two integers; a name read from a file is looked up with `FName::FromRuntime`, so `"mesh"` finds `Mesh`.
- A registration with a key that is already registered is a check failure that names both modules, in every build but Shipping. Registration compares the strings too, so a hash collision is caught.
- A literal as a key does not pass `Engine.Registrations`, which greps for it.
- Ids saved in files (asset kinds in `.meta`, panel ids in layouts) keep their spelling forever. Moving a panel to another module keeps its id.
- An asset kind that no linked module registered is a plain file: it loads with the default icon, opens in the Asset Viewer and saves back unchanged.
- `GetAll()` order is not part of the contract. A registry that feeds a menu or a list sorts by `MenuOrder`, then by name.

## The registries

Every registry has the same shape: `Register(F<X>Desc)`, `Find(Key)`, `GetAll()`. A desc is a plain struct with designated fields; an empty field means "not supported" or "use the default". A registry lives in the lowest module that needs it, and every program that links that module makes it, the CLI included. So `Registries.Get<T>()` always works.

**Runtime registries** (in games):

- `MSettings` (Core): settings structs, with `Prefix` and `Section`.
- `MCommands` (Core): commands, with `Availability` (Runtime, Tools), `bCheat`, `Menus`.
- `MAssetKinds` (Assets): asset kinds: `Kind`, `Extensions`, `Noun`, `bFolderAsset`, `Icon`, `Hue`, `Read`, `FindReferences`.
- `MUIPanelRegistry` (UI): panels and tool windows: `Id`, `Title`, `Group`, `MenuOrder`, `bListed`, `ToggleCommand`, `TabMenu`, `Create`.
- `MComponentRegistry` (World): components, behaviors, data structs, scene settings, subsystems; `Requires`, `Icon`, `Hue`.
- `MDebugDraw` (World): debug categories and their groups.
- `MRenderViews` (Rendering): view modes the GPU draws.
- `MRenderGatherers` (Rendering): what puts a module's things into the frame.

**Tools registries** (editors and the CLI; in Authoring):

- `MAssetTools`: per kind, `ImportSettings` (a reflected struct kept in the `.meta` file), `CreateDefault`, `Cook`. Cook code never ships in a game.
- `MContentChecks`: checks for the Problems panel, `check` and tests.

**Editor registries** (in EditorFramework):

- `MAssetEditors`: per kind, `Describe`, `Facts`, `MakeThumbnail`, `Preview`, `Place`, `CreateDocument` (empty: opens in the Asset Viewer).
- `MComponentEditors`: per component type, `OutlinerOrder`, `Badge`, `Bounds`, `DrawSelected`, `PlaceEntries`, `CustomizeDetails`.
- `MPropertyOptions`: named choice providers for `Options(...)` markers, such as a mesh's parts.

Layout presets are not registered: they are files in `Config/Layouts/`, found by scanning the folder.

There are no other ways to add something. A closed enum with a switch, a table of kinds in a program, a host that calls a module by name and a function that takes the editor are all bugs.

## Editor modules

A runtime module gets an editor module beside it when it gets its first tools-only part: a window, a document, a thumbnail, a cook, a content check or an editor command. An icon and a hue alone do not need one; they are fields on the runtime desc.

```text
Engine/Source/Engine/Audio/          the runtime module: in every game
Engine/Source/Editor/AudioEditor/    its tools parts: only in editors and the CLI
    CMakeLists.txt                   engine_module(AudioEditor KIND Editor PUBLIC_DEPS Audio EditorFramework)
    Private/MAudioEditorModule.cpp   the one module class
    Public/SoundEditor/  Private/SoundEditor/{UI,Library}   one area per tool
```

| Rule | |
| --- | --- |
| name | `<Module>Editor`, in `Engine/Source/Editor/`; a game's is `<Project>/Source/<Project>Editor/` |
| kind | `KIND Editor`: linked into the `Editor` program, every `<Project>Editor` and every CLI; never into a game or a Shipping build |
| depends on | its runtime module and `EditorFramework`, plus other editor modules below it |
| owns | the asset editors, documents, tool windows, thumbnails, placement, component editors, Details customizations, tools parts and editor-only commands of its runtime module |

**EditorFramework** (`Engine/Source/Editor/EditorFramework`) holds what every editor module builds on: the editor registries, `MEditorContext` (selection, documents, the shown world, transactions), the document host, and the shared widgets `SEditorPanel`, `SPropertyGrid`, `SMenuList` and `SAssetThumbnail`. It depends on Application and Authoring. One area per part:

| Area | Holds |
| --- | --- |
| `EditorRegistries/` | `MAssetEditors`, `MComponentEditors`, `MPropertyOptions`; their descs in `EditorRegistriesTypes.h` |
| `EditorContext/` | `MEditorContext`, what a tool asks of the editor: commands, undo, selection, documents, the shown world, play |
| `Documents/` | `MEditorDocument`, the document host: one scene or prefab with its world and undo history |
| `Menus/` | `FMenus`, `FMenuItem`, `SMenuList`, the menu types in `MenusTypes.h`, and `FEditorMenus`: the Window menu groups and the extension points |
| `Panels/` | `SEditorPanel`, the base of every editor panel, and `FEditorPanels`: the editor's panel ids |
| `Properties/` | `SPropertyGrid` and `FProperties`, the reflected property grid; its types in `PropertiesTypes.h` |
| `Thumbnails/` | `SAssetThumbnail`, and `FAssetKinds`: a kind's color, background, icon, name and drag type; the types in `ThumbnailsTypes.h` |

**The Editor program** (`Engine/Source/Programs/Editor`) is a shell: the main window, docking, document tabs, the toolbar and the command palette. It names no asset kind and no component. It opens an asset with its `CreateDocument`, else in the Asset Viewer, and makes every panel the panel registry holds. Its module is `EditorShell`, and its core tools register through a module class like any other:

```cpp
// Engine/Source/Programs/Editor/Private/MEditorShellModule.cpp
void MEditorShellModule::Register(MRegistries& Registries)
{
    MUIPanelRegistry& Panels = Registries.Get<MUIPanelRegistry>();
    Panels.Register({.Id = FEditorPanels::Viewport, .Title = "Viewport", .Group = FEditorMenus::Scene, .Create = &SViewportPanel::Create});
    Panels.Register({.Id = FEditorPanels::Outliner, .Title = "Outliner", .Group = FEditorMenus::Scene, .Create = &SOutlinerPanel::Create});
    // Details, Content Browser, History, Problems, Project Settings
}
```

### Developer panels

A panel that games show too (Stats, Output Log, Insights, the Input Monitor, the UI Inspector, the Audio Mixer) lives in its owner's runtime module, under `Private/Developer/<Tool>/`. The build leaves `Developer/` folders out of Shipping per configuration (`$<$<NOT:$<CONFIG:Shipping>>:...>`). The module class calls one function for them:

```cpp
// Audio/Private/Developer/FAudioDeveloper.h
struct FAudioDeveloper final
{
#if ENGINE_BUILD_SHIPPING
    static void Register(MRegistries&) {}
#else
    /** Registers the Audio Mixer panel and the developer commands */
    static void Register(MRegistries& Registries);
#endif
};
```

Tools-only and cheat commands are registered from there or from an editor module, so their code is not in a Shipping game. `Engine.Registrations` checks that a Shipping registry holds no `Tools` command.

## Game projects

A game module is a module like any other, with the same class, hook and registries:

```text
Projects/Outpost/Source/Outpost/          engine_module(Outpost PUBLIC_DEPS World Rendering Physics3D Terrain)
    Private/MOutpostModule.cpp            its components, kinds, settings, commands, subsystems, developer panels
Projects/Outpost/Source/OutpostEditor/    engine_module(OutpostEditor KIND Editor PUBLIC_DEPS Outpost EditorFramework)
    Private/MOutpostEditorModule.cpp      its asset editors, documents, component editors
```

A game module registers after the engine modules it names. Its kinds, components and panels show in the editor with no engine change.

## The order of modules

A module uses only the modules above it in this list. A cycle is a bug.

| Module | Owns | Uses |
| --- | --- | --- |
| Core | containers, math, files, jobs, reflection, settings, commands, logging, `MModule`, `MRegistries`, `FName`, icon and hue names | — |
| Platform | the window and its event listeners, file dialogs, processes, paths | Core |
| Assets | the asset registry, asset kinds, the loader, the image and mesh source formats and their typed reads (height maps too); Data, Texture, Mesh kinds | Core |
| UI | the tool and game UI: theme, hues, icons, widgets, docking, panels, layout preset files | Core · Platform |
| Projects | `.project` files, the project list, content and binary paths | Assets |
| World | entities, components, behaviors, subsystems, the session, tick groups and frame phases, the camera, scenes, prefabs, tweens, debug drawing; Scene and Prefab kinds | Core · Assets |
| Input | devices, input actions, the free camera; InputActions kind | World · Platform |
| Audio | sounds, the sound player, placed sounds; Sound kind | World |
| Physics2D, Physics3D | the physics worlds and their colliders | World |
| Rendering | the renderer, frames and gatherers, view modes, meshes, lights, post-process, GPU assets, shaders and materials; Material, Shader kinds | World · UI · Platform |
| Sprites | sprites, flipbooks, tilemaps and their sort, tile colliders; Sprite, Flipbook, Tilemap, Tileset kinds | World · Rendering · Physics2D |
| Terrain | height-map terrain, layers, areas, scatter | Physics3D · Rendering |
| GameUI | widget files, their layout and screens; Widget, Style, Font kinds | UI · Input · Rendering |
| Application | the host: frame loop, window, renderer bootstrap, console front end, saves, benchmarks | Core · Platform · Assets · UI · World · Rendering |
| Authoring | editing commands, undo, import, cooking, `MAssetTools`, `MContentChecks` (tools only) | World · Assets |
| ProjectBuild | building, testing and shipping a project (tools only) | Platform · Projects · Authoring |
| EditorFramework | editor registries, documents, selection, shared editor widgets (editor only) | Application · Authoring |
| `<Module>Editor` | the tools parts of one runtime module (editor only) | its module · EditorFramework |

Application is the host, not a hub: it links what it hosts, and each program or game names the feature modules it uses (`Physics2D`, `Audio`, `Terrain`). A game that does not use Terrain does not link it.

Every engine module that registers something has its module class in `Private/M<Module>Module.cpp`: Assets, World, Physics2D, Physics3D, Terrain, UI, Input, Audio, Rendering, GameUI, EditorFramework and the editor's EditorShell. The Assets, Rendering, GameUI and EditorShell classes are empty until their kinds, descs and panels move into registries.

## Cost and checks

| When | Cost |
| --- | --- |
| startup | each registration is one insert into a hash map; the whole engine registers a few hundred descs, well under a millisecond |
| per frame | nothing for the registries. The frame calls subsystems by group and phase and gatherers from a list, one indirect call each, as many as before |
| a lookup | one integer hash made at compile time; registries are frozen, so a hot path keeps the desc pointer it found once |
| Shipping | editor modules and `Developer/` folders are not linked; `MDebugDraw` is empty |

- The build writes `Generated/<Target>Modules.cpp` for every program that links Core. It makes one of each linked module that has a module class. Nothing lists modules by hand.
- A test makes registries with `FTestRegistries::MakeWithLinkedModules()`. No window or GPU is needed. Every registry has `GetAll()`, so a test checks what a module added: `CHECK(Registries.Get<MAssetKinds>().Find(FAudioNames::Sound))`.
- `Engine.Registrations` runs in `AllModulesTests`, which links every engine and project module. It checks: no duplicate keys or extensions; no literal keys; every marker names something registered; every `MAssetEditors` and `MAssetTools` entry names a registered kind; every panel id in the shipped layout presets is registered; no editor registry is filled by a runtime module; the CLI and the editor link every module that registers a kind.
- `Engine.ModuleOrder` checks that every program, the Game, Editor, CLI and test programs too, registers each module after every module it links, directly or through others.
- The command `registry.list <Registry>` prints every entry with the module that added it, in the editor, the CLI and dev builds of games.
