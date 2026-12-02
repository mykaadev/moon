# Assets

An **asset** is a file in a project's `Content/` folder that the game loads: an image, a font, or a data file. This page explains how the engine names assets, finds them, and loads them. [Guide 4](../Guides/04-AddingContent.md) does it step by step.

## The short version

```text
Content/Sprites/Ship.png         the file you made
Content/Sprites/Ship.png.meta    its identity: an asset id and a type
Content/GameData.toml            a data file: names the ship by its asset id
MyGame.project                   StartupData = the asset id of GameData.toml
```

```cpp
const MDataAsset* Data = Application.GetStartupData();
TResult<FAssetId> ShipId = Data->GetAssetId("Sprites.Ship");
TResult<TSharedPtr<MTexture>> Ship = Application.GetAssets().LoadTexture(ShipId.GetValue());
```

Code never contains a content path or an asset id. It reads ids from the data file, by key.

### Why ids, not paths

Everything that points at an asset (a sprite's texture, a scene's prefab, the project's startup scene) holds its id, and the registry turns the id into a path when the asset loads.

| Gives | Because |
| --- | --- |
| **Rename and move freely** | the id lives in the asset's `.meta` file, which goes with it, so nothing that points at it breaks |
| **One place to change content** | code asks the data file for "Sprites.Ship"; pointing that key at another image changes the game without a build |
| **Unambiguous references** | two assets may share a file name in different folders; they never share an id |

| Costs | So |
| --- | --- |
| **The `.meta` file is the identity** | an asset moved without its `.meta` file gets a new id when it is imported again, and everything that pointed at the old id points at nothing |
| **Ids are not readable** | a saved file shows `8cf913e2-…`, not `Ship.png`; the editor shows names, and the Content Browser's **Show References** lists what points at an asset |
| **Deleting can leave ids behind** | [`asset.delete`](Commands.md#the-asset-commands) refuses while something points at the asset, but a file deleted outside the editor leaves what pointed at it holding an id that finds nothing |

## Asset ids: `FAssetId`

An asset id is a [GUID](CoreUtilities.md#guids-fguid), for example `8cf913e2-72b4-4c3a-9218-093f128ead01`. It never changes, so you can rename or move a file and every reference to it still works. Paths are for people; ids are for the engine.

| Call | Does |
| --- | --- |
| `FAssetId::New()` | a new, unique id |
| `FAssetId::Parse(Text)` | reads the text form; empty `TOptional` when the text is not a GUID |
| `IsValid()` | false for the all-zero default id |
| `ToString()` | the text form |

`FAssetId` can be a `TMap` key and can appear in format strings: `FString::Format("{}", Id)`.

## `.meta` files: `FAssetMeta`

Each asset has a `.meta` file next to it, with the same name plus `.meta`:

```toml
# Ship.png.meta
[Asset]
Id = "8cf913e2-72b4-4c3a-9218-093f128ead01"
Type = "Texture"
```

- **Keep the two files together.** Move or rename both, and the asset keeps its id.
- **Never copy a `.meta` file to a new asset.** Two files with the same id are an error. Delete the copy and let the import make a new one.
- Commit `.meta` files to version control, next to their assets.

`FAssetMeta` is plain data (an id and a type). `FAssetMetaFile` reads one (`Load`), writes one (`Save(Meta, Path)`), and finds the `.meta` file of a source file (`GetMetaPath`).

## Asset types: `EAssetType`

| Type | Files | Loaded as |
| --- | --- | --- |
| `Texture` | `.png` | `MTexture` |
| `Font` | `.ttf` | `MFont` |
| `Data` | `.toml` | `MDataAsset` |
| `InputActions` | `.input` | `FInputActionSet` ([Input](Input.md#the-input-file)) |
| `Scene` | `.scene` | the entities of its `Objects` folder, with `Application.LoadScene` ([Scenes](Scenes.md)) |
| `Prefab` | `.prefab` | the entities of its `Objects` folder, placed as instances with `Application.GetPrefabs().Instantiate` ([Prefabs](Prefabs.md)) |
| `Sound` | `.wav`, `.ogg` | `MSound` ([Audio](Audio.md)) |
| `Widget` | `.widget` | `FWidgetTree`, drawn by `MWidgetScreen` ([Game UI](GameUI.md)) |
| `Flipbook` | `.flipbook` | `FFlipbook` ([Flipbooks](Flipbooks.md)) |
| `Style` | `.style` | `FWidgetStyleSet` ([Game UI](GameUI.md#style-files)) |

Other files in `Content/` (such as a `README.md` or a license text) are not assets and are ignored. `FAssetTypes` converts between types, their names and file extensions.

## Importing: `FAssetImporter`

The importer gives each new asset file its `.meta` file, with a new id. Files that already have one keep it. A scene's object files are part of the scene and get none. It is in the Authoring module, which tools use; games never link it.

It runs:

- in the Launcher, each time you [open a project](ProjectsAndLauncher.md#opening-a-project-step-by-step), before the build;
- in the editor, when it opens and when it saves a new scene;
- from a terminal: `Engine/Binaries/Debug/Launcher -ImportContent=Projects/MyGame/MyGame.project` ([Launcher command line](ProjectsAndLauncher.md#command-line));
- in the editor, after **Import…** in the Content Browser and the other [asset commands](Commands.md#the-asset-commands), which also rename, duplicate, move and delete assets while keeping their ids.

## The registry: `MAssetRegistry`

The registry scans `Content/` for `.meta` files and builds an index from asset id to file. It is rebuilt each time the game starts, so it is never out of date.

It fails, and the game does not start, when:

- two `.meta` files have the same id;
- a `.meta` file is not valid TOML, or has a bad id or type;
- a `.meta` file has no source file next to it (the file was deleted or renamed without it).

The error lists **every** problem at once, each with the file to fix.

## Data files: `MDataAsset`

A data file is [TOML](https://toml.io). Keys of nested tables join with dots:

```toml
Title = "Moon Miner"

[Sprites]
Ship = "4561e99d-4884-42d2-90c2-7254b49b691e"

[Tuning]
Speed = 900
Drag = 0.6
Debug = true
```

| Call | Reads | Example key |
| --- | --- | --- |
| `GetAssetId(Key)` | an asset id written as text | `"Sprites.Ship"` |
| `GetString(Key)` | text | `"Title"` |
| `GetNumber(Key)` | a number, whole or not, as `double` | `"Tuning.Drag"` |
| `GetBool(Key)` | `true` or `false` | `"Tuning.Debug"` |
| `Contains(Key)` | whether any value is there | |

Each getter returns a [`TResult`](CoreTypes.md#results-tresultt). A missing key or a wrong value gives an error that names the file and the key, for example `'Content/GameData.toml' has no text value named Sprites.Rock. Add it to the file.`

## Startup data

A project names one data asset as its **startup data**, in the [`.project` file](ProjectsAndLauncher.md#the-project-file):

```toml
[Project]
Name = "MoonMiner"
StartupData = "de245228-a8db-406f-9003-0ca62022bbd8"
```

An `FAssetId` can be a [reflected property](Reflection.md#what-a-property-may-hold); the editor shows the asset's name and a menu to pick another.

Tools list every asset with `Registry.GetEntries()`, sorted by source path, as the editor's [Content Browser](Editor.md#the-content-browser) does.

The application reads it while it is created, before the game's `OnStart`; the game program only passes its id. [`Application.GetStartupData()`](EngineModule.md#while-running) returns its values, or null when the project has none. A startup data id that does not exist stops the game with an error.

## Loading: `MAssetManager`

See [Engine Module](EngineModule.md#massetmanager). In short: `LoadTexture`, `LoadFont` and `LoadData` take an asset id, check that the asset exists and has the right type, and load it. Textures and fonts are loaded once and shared while something holds them.

### Files changed while the program runs

Outside Shipping builds, the asset manager watches the content folder with an [`MFileWatcher`](CoreUtilities.md#mfilewatcher-changes-on-the-disk) and follows what other programs do there, once a frame in `Update`:

| What changed | What happens |
| --- | --- |
| a file appeared, moved or went, or a `.meta` file changed | the registry scans the folder again |
| a texture's file | the texture decodes again on a worker, then takes the new image in place (`MTexture::SwapImage`), so every sprite that shows it changes at once |
| a sound's or a font's file | it loads fresh the next time something loads it; what holds the old one keeps it |
| a prefab's or a scene's object files | the application's prefab library reads them again for the next instance |

`GetChangedFiles()` lists the changes of the frame, for the program to follow too: the editor turns new files into assets, reopens its documents that changed, and lets the scene's instances follow changed prefabs ([Editor](Editor.md#files-changed-outside-the-editor)).

## Where the code is

| Type | Module | Header |
| --- | --- | --- |
| `FAssetId` | Assets | `Assets/FAssetId.h` |
| `EAssetType`, `FAssetEntry` | Assets | `Assets/AssetsTypes.h` |
| `FAssetTypes` | Assets | `Assets/Library/FAssetTypes.h` |
| `FAssetMeta` | Assets | `Assets/Data/FAssetMeta.h` |
| `FAssetMetaFile` | Assets | `Assets/Library/FAssetMetaFile.h` |
| `MAssetRegistry` | Assets | `Assets/MAssetRegistry.h` |
| `MDataAsset` | Assets | `Assets/MDataAsset.h` |
| `FAssetImporter` | Authoring | `Assets/Library/FAssetImporter.h` |
| `FAssetCommands`, `FAssetReference` | Authoring | `Commands/Library/FAssetCommands.h` |
| `MAssetManager` | Engine | `Assets/MAssetManager.h` |
| `MFileWatcher`, `FFileChange` | Core | `FileSystem/MFileWatcher.h`, `FileSystem/FileSystemTypes.h` |

The Assets module has no window or GPU code, so tools and tests can use it without opening a window. [Architecture: Modules](Architecture.md#modules) shows where it sits.

## What comes later

- More asset types (sounds, scenes) as the engine gets the systems that use them.
- Typed asset references in reflected structs, so data files are checked when they load ([roadmap step 3](../Design/EngineGuide.md#14-roadmap)).
- Cooking: converting assets into fast-loading files for a shipped game.
