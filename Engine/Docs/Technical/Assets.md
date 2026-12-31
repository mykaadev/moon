# Assets

An asset is a `.asset` file in the `Content` folder of your project, such as an image, a sound or a 3D model. It holds the asset's id and a copy of the file you imported. Scenes and code refer to that id, so you can rename or move the asset and nothing breaks.

## Add an asset

1. Copy the file into the `Content` folder, for example `Content/Meshes/Crate.glb`.
2. Open the project in the editor.

The asset appears in the **Content Browser**. The editor turns the file into `Crate.asset`, which starts with the id, then holds the model:

```toml
[Asset]
Id = "81cb7ff6-a93d-4d3b-968f-9e3f1ea39577"
Type = "Mesh"
#~ data
```

The id and the asset are in one file, so the id can never be lost or split from its asset. An asset that you import with **Import…** also keeps the path of its file, as `Source`. After you change that file, the command `asset.reimport` imports it again. An asset made from a file in `Content` has no `Source`.

A module can bring assets too. They are in a folder with the name of the module, and you can use them but not change them. Refer to [Modules](Modules.md#give-a-module-its-own-assets).

## Use an asset in code

Give your behavior or component a property. The engine then shows a list in **Details**, with only the assets of that type.

```cpp
#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"

MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
FAssetId CrateMesh;
```

To show the mesh, give its id to a component. The engine loads the file for you.

```cpp
if (CrateMesh.IsValid())
{
    Entity.AddComponent<CStaticMeshComponent>().Mesh = CrateMesh;
}
```

An id is all that most code needs. The next table shows how to load each type.

| To get | Use |
| --- | --- |
| A mesh or a sprite on an entity | Set the id in its component |
| A prefab in the world | `Application.GetSubsystem<SPrefabLibrarySubsystem>().Instantiate(World, Id)` |
| A different scene | `Application.LoadScene(Id)` |
| Input actions | Name the file in the project settings. See [Input](Input.md) |
| A sound to play | An `FSoundCue` property. See [Audio](Audio.md) |
| A screen of game UI | `MWidgetScreen::Load`. See [Game UI](GameUI.md) |
| A texture for your own drawing | `Application.GetSubsystem<SRenderAssetsSubsystem>().LoadTexture(Id)` |
| The text of a data file | `Application.GetSubsystem<MAssetRegistry>().LoadText(Id, FAssetsAssetTypes::Data)` |

Most of these functions return a `TResult`, because the file can be missing or incorrect. Check it before you use the value:

```cpp
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

const TResult<FEntity> Crate = Application.GetSubsystem<SPrefabLibrarySubsystem>().Instantiate(World, CratePrefab);
if (Crate.IsError())
{
    LLogLibrary::Error(LogGame, "No crate: {}", Crate.GetError().Message);
}
```

## Types of asset

| Type | Imported from | What it is |
| --- | --- | --- |
| `Texture` | `.png` | An image. See [2D Rendering](Rendering.md#cut-a-texture-into-pieces) to cut it into sprites |
| `Mesh` | `.glb`, `.gltf` | A 3D model with its materials. A `.gltf` must hold all its data itself; if other files hold a part of it, export one `.glb` |
| `Material` | `.material` | The look of a surface. See [3D Rendering](Rendering3D.md#give-a-mesh-another-material) |
| `MaterialGraph` | made in the editor | The look of a surface, made from nodes. See [3D Rendering](Rendering3D.md#make-a-material-from-nodes) |
| `Sound` | `.wav`, `.ogg` | A sound or music |
| `Font` | `.ttf` | A font |
| `Chunk` | made in the editor | A part of the game with a file of its own. See [Packing a Game](../Toolkit/PackingAGame.md) |
| `Scene` | made in the editor | A place in your game. See [Scenes and Prefabs](ScenesAndPrefabs.md) |
| `Prefab` | made in the editor | A group of entities to place many times |
| `InputActions` | `.input` | The keys of your game |
| `Widget` | `.widget` | A screen of game UI |
| `Style` | `.style` | The fonts and colors of game UI |
| `Language` | `.language` | The words of a game in one language. See [Localization](Localization.md) |
| `Flipbook` | `.flipbook` | A sprite animation. See [2D Rendering](Rendering.md#play-an-animation) |
| `AnimationSet` | `.asset` | All that a character can play. See [Animation](Animation.md) |
| `TerrainSculpt` | made in the editor | What the brushes changed on a [terrain](Terrain.md) |
| `Data` | `.toml` | Your own data |
| `DataTable` | made in the editor | Many data assets in one file, a row for each. See [Data Files](../Toolkit/DataFiles.md) |

Each type belongs to the module that loads it. The module registers the type in `MAssetTypeRegistry` and keeps its name as a constant, such as `FAudioAssetTypes::Sound` or `FAssetsAssetTypes::Texture`. Code and the `AssetType` marker use the constant, so a misspelled type does not compile. Include the header of the constant, such as `Audio/Types/FAudioAssetTypes.h`.

A module that loads a new type registers it in the `Register` of its `F<Module>AssetTypes`, which the module's `Register` calls:

```cpp
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Audio/Types/FAudioAssetTypes.h"

FAssetTypeDesc SoundDesc;
SoundDesc.Name = FAudioAssetTypes::Sound;
SoundDesc.Extensions = {"wav", "ogg"};
SoundDesc.Icon = EUIIcon::Music;
SoundDesc.Hue = EUIHue::Violet;
SoundDesc.Tone = EUITone::Accent;
SoundDesc.Order = 4;
AssetTypes.Register(SoundDesc);
```

The extensions tell the import which files are assets of the type. `bTextReferences` marks TOML text that can name other assets by id, so the reference search reads it. Set it for each type that you read with `LoadText`.

The search for texts that languages translate reads the same files. It looks at the properties that are marked `Localized` in the registered structs. If your text has other tables, set `GetTables` to a function that returns each table with its struct.

The icon, hue, tone and summary are how the **Content Browser** and the tab of an open asset show it. `NewText` is the text of a new file: set it, and the type is in the **New** menu. Two types cannot have the same name or extension, and each `AssetType` marker of a registered component must name a registered type. The engine checks this at startup.

When each file of your type holds one struct, let the engine do all of this. Such a type gets its own place in the **New** menu, and a tab with its values beside a table of all files like it:

```cpp
#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"

FAssetTypeDesc Look;
Look.Icon = EUIIcon::Star;
LDataAssetTypesLibrary::Register<FQuest>(Registries.GetRegistry<MAssetTypeRegistry>(), Look);
```

The type is called `Quest`, after its struct. Your game reads a file with `SDataLibrarySubsystem::Find<FQuest>`, as for a [data type](#make-your-own-data-type).

Any open asset shows a preview and its facts. For more, an editor module gives the type an editor of its own. If the asset is one text file, make the class from `MFileAssetEditor`, and write only what is special about your type:

```cpp
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"
#include "EditorFramework/AssetEditors/Types/FOpenAssetFile.h"

// Asset, Problem, bChanged and Title come from FOpenAssetFile
struct FQuestEditorData final : FOpenAssetFile
{
    FQuest Quest;
};

class MQuestEditor final : public MFileAssetEditor
{
public: // Functions
    MQuestEditor(IEditorContext& Editor, FAssetId Asset)
        : MFileAssetEditor(Editor, Data, Asset, FQuestAssetTypes::Quest)
    {
        Read();
    }

private: // Functions
    TResult<void> ReadText(const FString& Text) override;
    TResult<FString> WriteText(const FString& Before) override;
    void DrawFile(FVector2 Size) override;
    void DrawFileFields(WAssetFieldsWidget& Fields) override;

private: // Variables
    FQuestEditorData Data;
};
```

`ReadText` takes in what the file says, and `WriteText` gives the text with the changes. `DrawFile` draws the asset, and `DrawFileFields` draws the fields beside it. When something changes, set `Data.bChanged`. The class then saves the file for undo in this tab, shows what is wrong with a file that it cannot read, and offers a copy of an asset that comes with the engine.

Register the class in `MAssetEditorRegistry`:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"

FAssetEditorDesc Desc;
Desc.Type = FQuestAssetTypes::Quest;
Desc.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
{
    return MakeUnique<MQuestEditor>(Editor, Asset);
};
Registries.GetRegistry<MAssetEditorRegistry>().Register(MoveTemp(Desc));
```

The tab saves a change when the field is let go. For an asset that is not one text file, make the class from `MAssetEditor` in place of `MFileAssetEditor`, and write all of its functions: `Read`, `HasChange`, `Save`, `DrawView` and `DrawFields`.

Any asset editor can have more:

| Function | Use |
| --- | --- |
| `AddFacts` | Sections in the column on the right, such as the length of a sound or the triangles of a model |
| `DrawBar` | Buttons in the bar over the view, after the name of the asset |
| `HasShowMenu`, `DrawShowMenu` | A **Show** menu in the bar, to choose what the view draws |
| `Play` | What the command `asset.play` does while the tab is in front |
| `Update` | Runs in each frame while the tab shows |
| `Render` | Draws the 3D pictures that the view shows |

To show a model, put an `MPreviewScene` in your class. Call its `ShowMesh`, its `Draw` from `DrawView`, and its `Render` from `Render`. It moves with the mouse and fits the model.

The other functions of `FAssetEditorDesc` say how the editor treats the type elsewhere. Set only those that you need:

| Function | Use |
| --- | --- |
| `GetPlaced` | What an asset puts into a scene when you drag it there: the components, their values and the children |
| `Describe` | Changes the picture of an asset in lists. Set `PictureOf` to show the picture of a texture or a mesh |
| `GetSummary` | One line about an asset, such as its size, for when it is selected in the **Content Browser** |

The asset types of the engine use the same functions. See `LBuiltInAssetsLibrary` for examples.

To let people change many assets of the type at once in **Shared Properties**, tell the editor how to read and write their values. Register this in `MAssetValuesRegistry`:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MAssetValuesRegistry.h"

FAssetValuesDesc Desc;
Desc.Type = FQuestAssetTypes::Quest;
Desc.Read = &FQuestValues::Read;         // The values of one asset, as a reflected struct
Desc.MakeEdit = &FQuestValues::MakeEdit; // The new text of its file; it writes nothing
Registries.GetRegistry<MAssetValuesRegistry>().Register(MoveTemp(Desc));
```

`Show` and `OnSaved` are optional. `Show` runs while a value is dragged, so that the viewport can follow. `OnSaved` runs once the files are written.

A new file in `Content` becomes a `.asset` file in the programs that link the project's modules: the editor, and `<Project>CLI` when it starts. The game never imports, so a build that starts the game first runs `<Project>CLI` with no command.

## Common tasks

### Make a new asset

1. Open a folder in the **Content Browser**.
2. Right-click the empty ground and select **New**, then a type, such as **Material**.
3. Type its name and press `Enter`. Double-click it to open it.

`Ctrl Z` takes it away again. A command file uses `asset.create Steel --type=Material --folder=Content/Materials`.

### Make your own data type

Use this for the values of your game, such as items and enemies. Each file holds one of them, or a table holds them all.

1. Write a struct with [properties](Reflection.md), such as `FItem`, and register it in `Register` of your module: `Types.RegisterStruct<FItem>();`
2. Build the project and open the editor.
3. Make a new **Data Table**, open it, and select **Item**. For a single file, make a **Data** asset.

When each item needs values of its own kind, such as effects, give the struct a list of `TAnyOf`. Refer to [Properties](Reflection.md#hold-a-value-of-any-type-of-a-kind).

The tab shows a table of all your items, and the values of the chosen one beside it. You can change both. [Data Files](../Toolkit/DataFiles.md) shows all that the table can do.

A row of a table is an asset like any other. It has its own id, so your code reads it in the same way as a file, and it can move out of the table and back while everything that uses it keeps working. In the table's file, each row starts with a line `#~ asset` and its name, then comes the text that a file of its own would have:

```toml
[Asset]
Id = "0d2f8a52-5a0c-4a7e-9d9c-3a1f7a1b6c11"
Type = "DataTable"
#~ data
#~ asset Iron
[Asset]
Id = "7eaca766-22ad-420e-8109-690bde84d0af"
Type = "Data"
#~ data
[Item]
Title = "Iron"
```

When your module has a type of its own whose files hold one struct, set `bInTables` in its `FAssetTypeDesc`, and tables take it too. `LDataAssetTypesLibrary` does this for you.

Your game reads a file through `SDataLibrarySubsystem`:

```cpp
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"

// In a behavior, with MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Data)) FAssetId Item;
if (const FItem* const Values = GetWorld().FindSubsystem<SDataLibrarySubsystem>()->Find<FItem>(Item))
{
    Price = Values->Price;
}
```

Ask the library each time that you need the values, and do not keep the pointer. The library reads the file again when it changes, so you see a change while the game runs.

### Import files

1. Open a folder in the **Content Browser**.
2. Drop the files on the editor's window, or click **Import…**.
3. Check the size and the settings in the **Import** window, then press `Enter`.

Sounds, data and new versions of a file have nothing to choose, so they come in at once. The window warns you about a model with a wrong size, and one button fixes it.

The editor copies the files into the folder. Undo with `Ctrl Z` takes them all away again.

| To do this | Do this |
| --- | --- |
| Use a new version of a file | Drop it again in the same folder, or right-click the asset and select **Replace File…** |
| Change how it is imported | Double-click it, then change the **Import** section of its tab |

A new version keeps the id and the settings, so everything that uses the asset shows the new one at once. A new file starts with the settings of the other files of its type in the folder, when those are all the same.

### Change how a file is imported

You can do this at any time after the import, in the **Import** section of the asset's tab:

| Type | Setting | Use it for |
| --- | --- | --- |
| Mesh | **Scale** | A model with the wrong size. `0.01` is right for a model made in centimeters |
| Mesh | **Softness** | A plant that bends in the wind and gives way. See [Wind](../Toolkit/Wind.md#make-a-plant-soft) |
| Texture | **Sharp Pixels** | Pixel art: each pixel stays a sharp square |

The change shows in the open scenes at once, and `Ctrl Z` takes it back. The tab asks about a mesh longer than 100 m or smaller than 2 cm, with one button that fixes it.

The settings are in the head of the `.asset` file, only when they differ from the defaults:

```toml
[Import]
Scale = 0.01
```

### Change several assets at once

1. Select the assets in the **Content Browser**. Hold `Ctrl` or `Shift` to select more than one.
2. Right-click them and select **Edit Together**. The small **Shared Properties** window opens.
3. Change a value. All of the assets get it, and what else differs between them stays.

It works on meshes, textures, materials and data files. Assets of different types each get a section of their own, such as **Material · 5**.

- **Multiple Values** shows where the assets differ. Click it to give all of them one value.
- The arrow beside a value gives each asset its own default back. For a material that is based on another one, that is the value of the other one.
- `Ctrl Z` takes the change back in all of the assets.
- If one file cannot be written, no file changes.

The window keeps its assets when you select others, so you can drag an asset from the **Content Browser** onto a field.

### Rename, move or delete an asset

These work in the **Content Browser**. You can move, copy and delete several assets at once, and rename one at a time. A folder can be renamed, dragged onto a different folder, and deleted:

| To do this | Do this |
| --- | --- |
| Rename | Press `F2`, type the name, press `Enter` |
| Move | Drag it onto a folder, or use `Ctrl X`, then `Ctrl V` in the other folder |
| Copy | `Ctrl D` copies it here, or use `Ctrl C` and `Ctrl V` |
| Delete | `Del` |
| Make a folder | `Ctrl Shift N` |

To take a change back, press `Ctrl Z` in the **Content Browser**. References stay correct after a rename or a move.

The editor asks before a delete only if something uses the asset, and shows what uses it. Changes that you did not save count too. If a file cannot be read, the editor shows it and asks, because the file can use the asset. The files go to the `Saved/Deleted` folder of the project.

CAUTION: Do not copy a `.asset` file outside the editor. Two assets with the same id prevent the project from opening. To copy an asset, use **Duplicate**, which gives the copy a new id.

**Duplicate** on a scene or prefab also copies its entity files. Refer to [Scenes and Prefabs](ScenesAndPrefabs.md#files).

### Find what uses an asset

Right-click the asset and select **Show References**.

### Make a 3D model

Export a `.glb` file from your 3D program. The engine converts its axes and units. The names of objects in the file can have a special purpose:

| Name | Purpose |
| --- | --- |
| `COL_Box_`, `COL_Sphere_`, `COL_Capsule_` or `COL_Hull_` at the start | A shape for collision. See [3D Physics](Physics3D.md) |
| `_LOD1` to `_LOD9` at the end | A simpler copy for far away. The engine leaves it out, because it makes simpler copies itself |
| `PART_` at the start | A part that moves separately, such as a wheel |

### Load without a pause

`LoadTexture` waits until the file is loaded, which can stop the game for a moment. To load in the background, request the texture first:

```cpp
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"

SRenderAssetsSubsystem& Assets = Application.GetSubsystem<SRenderAssetsSubsystem>();
Assets.RequestTexture(Id);

// In a later frame:
const TSharedPtr<ATextureAsset> Texture = Assets.FindTexture(Id);
```

`FindTexture` returns null until the texture is ready. Meshes have the same functions, `RequestMesh` and `FindMesh`. Ask in each frame in which you need the asset, or keep the pointer that `FindTexture` or `FindMesh` gives. When another scene opens, the engine frees what nobody asked for since then and nobody keeps.

### Make an image in code

A game can paint its own images while it runs, such as a map that shows where the player has been. Give the pixels an id, and use the id like that of any other image:

```cpp
#include "Assets/Objects/MAssetLoader.h"
#include "Terrain/Components/CTerrainComponent.h"

MAssetLoader& Loader = *GetWorld().FindSubsystem<MAssetLoader>();

FImage Map;
Map.Width = 1024;
Map.Height = 1024;
Map.Pixels = MoveTemp(Pixels); // Red, green, blue and alpha of each pixel, one byte each

const FAssetId MapId = FAssetId::New();
Loader.Acquire(MapId);
ENGINE_RETURN_IF_ERROR(Loader.AddImage(MapId, MoveTemp(Map)));
GetEntity().EditComponent<CTerrainComponent>().ColorMap = MapId;
```

`ENGINE_RETURN_IF_ERROR` needs a function that returns a `TResult`. In a function that returns nothing, such as `OnStart`, check `IsError()`. See [errors](CoreTypes.md#an-operation-that-can-fail).

To change a part of it later, give the new pixels and the place of their top left corner. Pixels outside the image are left out, so a brush can reach past the border:

```cpp
ENGINE_RETURN_IF_ERROR(Loader.ChangeImage(MapId, Brush, X, Y));
```

| Function | What it does |
| --- | --- |
| `AddImage` | Makes the image. Call it again to replace all pixels |
| `ChangeImage` | Replaces a rectangle of pixels |
| `FindImage` | The pixels as they are now, such as to paint over them |
| `Acquire`, `Release` | Count who uses the image. The last `Release` removes it |

- Sprites, game UI, terrains and meshes made in code show the image in the next frame. A change does not make any of them again, unless the image gets another size.
- The property that names the image decides how its values are read, as for a file. **Color Map** and **Base Color** read colors, and **Layer Weights** reads plain numbers.
- Set `bSharpPixels` of the image to show its pixels as sharp squares.
- `AddImage` and `ChangeImage` are for the main thread only.

The scene `Terrain/PaintedMap` in the Sandbox project shows an example.

### Make models load faster

The editor cooks each mesh the first time that it reads it: it stores the mesh in a form that loads faster, with its [clusters](Selene.md), in `Intermediate/Cooked`. Your game uses the stored data while it matches the model, and the original file after the model changes.

Type `asset.cook` in the command bar to cook every mesh of the project at once. Your game also runs without cooked data, but it loads slower, because it cuts each mesh again.

### Keep what you made from an asset

When your system makes something from an asset, such as a route from a file, keep it in a `TAssetStore`. The store forgets by itself what came from a file that changed, so your system makes it again:

```cpp
#include "Assets/Types/TAssetStore.h"

// A member of the system: TAssetStore<FRoute> Routes;
const FRoute& SRoutesSubsystem::GetRoute(const MAssetRegistry& Assets, FAssetId Id)
{
    const FRoute* const Kept = Routes.Find(Assets, Id);
    return Kept != nullptr ? *Kept : Routes.Add(Id, ReadRoute(Assets, Id));
}
```

Keep a file that cannot be read too, such as with a `TOptional`. Then your system does not read it again in each frame.

### Give a whole game its assets

A game needs some assets that belong to no entity, such as its first menu. Put these ids in a struct in the settings of the project. [Settings and Console](SettingsAndConsole.md) tells you how.

## How it works

1. At startup, each module registers its types of asset. Then `MAssetRegistry` reads the head of each `.asset` file in `Content`, many at the same time. Later it reads only the files that are new or changed.
2. It keeps a list of ids with the path of each file.
3. When something uses an id, the engine finds the path, loads the file and keeps the result in memory.
   When `LoadScene` opens another scene, the meshes, materials and textures that only the scene before used are freed, a short time after the new scene has loaded.
4. When a file changes on disk, the engine loads it again. The system tells the engine about each change, so this costs almost no time. A drive that cannot do this, such as some network drives, is compared once a second. Shipping builds do not reload.

## Limits

- If the head of one `.asset` file is incorrect, the project does not start. The message lists each problem.
- An `.asset` file whose type no linked module registers keeps its asset under that raw type name, with one warning per type. The asset is listed and found, and `asset.*` commands save its file back unchanged.
- You cannot rename, move or delete the scene that is open. For a scene or prefab that is open in a tab of its own, close the tab first.

## Source

| Type | Responsibility |
| --- | --- |
| `FAssetId` | The id of an asset |
| `MAssetTypeRegistry` | The types of asset, with `FAssetTypeDesc` for each |
| `MAssetRegistry` | Finds the file of an id |
| `TAssetRef` | A reference to one type of asset, such as `TAssetRef<ASoundAsset>` |
| `SRenderAssetsSubsystem` | A session subsystem that loads textures and meshes, keeps them, and reloads changed ones before each frame draws |
| `TAssetStore` | Keeps what a system made from assets, until their files change |
| `SDataLibrarySubsystem` | Reads data files into your structs, and reads them again when they change |
| `MAssetLoader` | Reads the CPU data of meshes and height maps, and keeps meshes, height maps and images made in code. Find it with `Application.GetSubsystem<MAssetLoader>()` |
| `LCookLibrary` | Cooks models |

The module is in `Engine/Source/Engine/Assets`.
