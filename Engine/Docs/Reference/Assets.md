# Assets

An asset is a file in your project's `Content` folder that the game uses: a picture, a sound, a scene, a prefab. Each asset has a `.meta` file beside it with a lasting **asset id**, and everything refers to assets by that id, never by path. So you can rename and move files without breaking what uses them.

```
Content/Sprites/
├─ Ship.png
└─ Ship.png.meta      [Asset]  Id = "4561e99d-…"  Type = "Texture"
```

## Kinds of asset

| Kind | File | Used by |
| --- | --- | --- |
| Texture | `.png` | sprites, game UI images, height fields |
| Mesh | `.gltf`, `.glb` | 3D models ([Rendering in 3D](Rendering3D.md)) |
| Flipbook | `.flipbook` | sprite animation ([Rendering](Rendering.md)) |
| Sound | `.wav`, `.ogg` | [Audio](Audio.md) |
| Font | `.ttf` | game UI styles |
| Input Actions | `.input` | [Input](Input.md) |
| Widget, Style | `.widget`, `.style` | [Game UI](GameUI.md) |
| Scene, Prefab | `.scene`, `.prefab` | [Scenes and prefabs](ScenesAndPrefabs.md) |
| Data | `.toml` | your own values, such as the [game settings](#game-settings) |

## Adding and changing assets

Copy a file into `Content`, or use **Import…** in the Content Browser. The editor gives every new file its `.meta` file when it opens and while it runs; the Launcher does it too when it opens a project. Rename, move, duplicate and delete assets in the Content Browser, so their `.meta` files go with them and their ids stay.

Double-click in the Content Browser opens what you'd expect: a texture or flipbook is placed in the scene as a sprite, a prefab opens in a tab, a scene opens, a sound plays. Drag a texture, flipbook or prefab into the viewport to place it under the mouse. **Show References** lists what uses an asset, and **Delete** asks first when something would break.

When a file changes on disk while the editor or a Debug or Development game runs, they follow:

| What changed | What happens |
| --- | --- |
| a texture | it loads again, and every sprite shows the new picture at once |
| a mesh | it is read again on a worker; the old one draws until the new one is ready, and colliders made after use its new shape |
| a sound | the next time it plays, it is the new one |
| a prefab or scene | prefabs are read again, and the open scene's instances follow |
| a widget or style | the screen reads its files again |

## Referring to an asset

In a component, behavior or settings struct, an asset reference is a property that Details shows as a picker:

```cpp
/** The arrow that points home */
MPROPERTY(EditAnywhere)
TAssetRef<MTexture> Arrow{};

/** The HUD over a run */
MPROPERTY(EditAnywhere, AssetType("Widget"))
FAssetId HudScreen{};
```

`TAssetRef<MTexture>` and `TAssetRef<MSound>` know their kind from the class. For other kinds, use an `FAssetId` with `AssetType("...")`, which names the kind as `.meta` files do. Either way the picker offers only assets of that kind, and the file saves the id.

## Loading

The application's asset manager loads by id, and checks the kind:

```cpp
MAssetManager& Assets = Application.GetAssets();
TResult<TSharedPtr<MTexture>> Arrow = Assets.LoadTexture(View.Arrow.Id);
if (Arrow.IsError()) { FLog::Error(LogGame, "{}", Arrow.GetError().Message); }
```

Each texture and sound loads once and is shared while something holds it. Most of the time you don't load anything yourself: sprites, flipbooks, sound cues and widget screens load what they name.

| Call | Gives |
| --- | --- |
| `LoadTexture(Id)`, `LoadSound(Id)` | the texture or sound |
| `LoadInputActions(Id)` | the contexts and actions of an `.input` file |
| `LoadMesh(Id)` | the mesh, ready to draw |
| `GetLoader()` | the asset loader, which shares the CPU data of meshes and height maps |
| `GetRegistry().GetEntries()` | every asset, sorted by path, for tools |

## Meshes

A mesh is a glTF 2.0 model. Every mesh of the model's default scene comes in as one, placed as its nodes place it, in the engine's axes (X forward, Y right, Z up) and centimeters. Its tree of nodes is kept by name, and names give nodes a role:

| Node name | Becomes |
| --- | --- |
| `COL_Box_…`, `COL_Sphere_…`, `COL_Capsule_…`, `COL_Hull_…` | a collision shape, from the node's corners; never drawn |
| `…_LOD1` to `…_LOD7` | a simpler level of detail, drawn when the mesh is small on screen ([Rendering in 3D](Rendering3D.md#levels-of-detail)) |
| a node with no mesh and no children | a socket: a place to attach things to |
| a node with a point or spot light (`KHR_lights_punctual`) | a lamp of the mesh, lit wherever the mesh is drawn; the node stays a socket |

Names match without regard to case (`_lod1` works too). Nodes under a node keep its role unless their own name gives another: the meshes under an empty `Rock_LOD1` are level 1 (a missing level is warned about, and the levels above it move down to close the gap), and the meshes under `COL_Box_Rock` are part of the collision, never drawn. A collision piece keeps its corners in its node's own space, with the node it hangs on; a Collider 3D of shape `Mesh` places each piece by its node, so pieces stay where the art put them.

Triangles that share a level of detail and a material share one draw. A mirrored node (a negative scale) still faces the right way: its triangles are turned around. Materials keep glTF's full metal-roughness set. When a material has a normal map, every corner gets a tangent: the file's own, or one made the way modeling tools make them, so a baked normal map matches.

| glTF | Becomes |
| --- | --- |
| base color factor and image | `BaseColor`, `BaseColorImage` (alpha is the coverage) |
| metallic-roughness image | `MetalRoughImage`: green scales roughness, blue scales metalness |
| normal image and `scale` | `NormalImage`, `NormalScale` |
| occlusion image and `strength` | `OcclusionImage`, `OcclusionStrength` (red channel) |
| emissive factor, strength and image | `Emissive` in nits, `EmissiveImage` |
| `alphaMode: MASK` and `alphaCutoff` | `AlphaCutoff`; 0 means drawn whole |
| `alphaMode: BLEND` | cut out at 0.5, with a warning: see-through surfaces are not drawn yet |
| `doubleSided` | `bDoubleSided`; meshes made in code are always two-sided |
| `"extras": {"Cells": [4, 2]}` | `CellColumns`, `CellRows`: the images split into 4×2 cells, one drawn per instance |

A lamp keeps its candela, color and range in centimeters, and its cone angles in degrees; a point light is a cone of 180°. It shines along its node's −Z, as glTF lights do. A light with no range ends where it falls to 1 lux. The mesh's `EmissiveScale` multiplies its lamps, and 0 turns them off. A directional light is left out with a warning: a scene's sun is a directional light component.

Images are numbered among the mesh's in the order materials first use them. One image used as both color and data, say a base color that is also the occlusion, is decoded twice: once display-encoded, once linear. An occlusion and a metal-roughness map in one file share one decode.

The game reads a model's data once and shares it. The renderer, the physics and the editor all use the same copy:

```cpp
MAssetLoader& Loader = Application.GetAssets().GetLoader();
TResult<TSharedPtr<const FMeshData>> Rover = Loader.LoadMeshData(RoverId);
if (Rover.IsOk())
{
    const int32 Hitch = FMeshes::FindNode(**Rover, "Hitch");
    const FTransform Place = FMeshes::GetNodeTransform(**Rover, Hitch);
}
```

| Call | Does |
| --- | --- |
| `LoadMeshData(Id)` | the data now, waiting for a read already running |
| `RequestMeshData(Id)`, `FindMeshData(Id)` | starts a read on a worker; the data once it is done, else null |
| `RequestMeshData(Id, true)`, `TakeImages(Id)` | the same read also decodes the images, handed over once |
| `Data->Warnings` | what the read left out or could not do well |
| `AddMeshData(Id, Data)`, `AddHeightMap(Id, Image)` | data made in code; it is never read from a file, and a mesh made in code draws without images. A height map's `Holes` mark cells with no ground |
| `Acquire(Id)`, `Release(Id)`, `TakeRemoved()` | counts the holders of data made in code, so worlds that make the same data share it; the last `Release` forgets it, and the drawn mesh made from it is freed once the frames in flight are done |
| `GetMeshReadCount()` | grows each time a mesh gets new data; a holder that saw the same count knows nothing has a new copy |
| `FMeshes::Raycast(Data, Start, Direction, MaxDistance)` | how far along the line the nearest triangle is |
| `FMeshes::GetFullTriangles(Data)`, `GetFullMeshPoints(Data)` | the full mesh's triangles and corners, without the simpler levels |

Data stays while something holds it. Loading a scene frees what nothing holds, and forgets the models that failed, so they are tried again. A reload makes a new shared copy and leaves the old one with its holders, so a holder that keeps the pointer it made something from, as physics does for hulls and height fields, knows to make it again when the pointer differs. The editor holds none: picking and the wireframe ask the loader each time, so a scene change frees what they used.

What a model leaves out is logged once, as a warning: points and lines, an image without texture coordinates, a see-through material, cells that are not two numbers from 1 to 256, a material feature the engine does not draw (`Material feature ignored: clearcoat.`, also for texture transforms and second texture coordinates), a directional light, a mirrored node, a node turned under uneven scale, a missing level of detail, a collision node without triangles. An image that cannot be decoded, such as one stored as text inside a `.gltf` (export images as files or into a `.glb`) or one that is not found, is logged when the model is read to be drawn, and is left out. The Content Browser shows a model's numbers under its name, and its warnings in the tooltip of the second line:

```
Mesh · 12,480 triangles · 16 draws · 3 images · 6 nodes · 2 sockets
1 collision shape · 2 LODs · 1 warning
```

## Textures

A model's base color and emissive images become sRGB textures, its other images linear ones, each with every smaller size down to 1×1, made by averaging in linear light (data images average their stored values); an odd side weighs three pixels by how much of each lies under the smaller one, so edges are kept. They are filtered between sizes and with 16× anisotropy, so a ground texture stays sharp toward the horizon and does not shimmer in the distance. An image larger than the GPU allows is refused, with a message that gives the limit, and so is one too large to hold in memory with its smaller sizes (about 2 GB). Height-field images keep their 16 bits.

A material made in code names its images as assets instead, such as a terrain's layers: each is decoded on a worker with its smaller sizes, as sRGB when it holds color and linear otherwise, shared by every mesh that names it, and its mesh draws once its images are there.

## Game settings

A game's own settings, such as the prefabs it places and its tuning, are a reflected struct in a data file that the project names:

```cpp
struct MSTRUCT(DisplayName("Ship Game Settings")) FShipGameSettings final
{
    MPROPERTY(EditAnywhere, AssetType("Prefab"))
    FAssetId Ship{};

    MPROPERTY(EditAnywhere, Units("cm/s"))
    float TopSpeed = 900.0f;
};

Types.RegisterStruct<FShipGameSettings>();                                                        // in RegisterComponents
const TResult<FShipGameSettings> Settings = Application.ReadGameSettings<FShipGameSettings>();   // in OnStart
```

```toml
# Content/Settings/Ship.toml, named as GameSettings in Ship.project
[ShipGameSettings]
Ship = "73e5724b-5d18-4e20-877f-1f3a3f102a64"
TopSpeed = 1200.0
```

The file has one table, named after the struct without its `F`. **Project Settings → Maps & Startup** picks the file and edits its values; with none picked, a **Create** button writes one. `ReadGameSettings` reads the file at each call, so Play in the editor sees the last save. It fails when the project names no file or the file holds another struct's table, and warns about keys the struct does not have.

## When something is wrong

The game does not start when two `.meta` files share an id, a `.meta` file cannot be read, or a `.meta` file has no file beside it. The error lists every problem at once, each with the file to fix.

## Next

[Guide 3](../Guides/03-AddingContent.md) adds a picture and a sound and uses them in a scene.
