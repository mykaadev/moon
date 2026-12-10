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

Copy a file into `Content`, or use **Import…** in the Content Browser. The editor gives every new file its `.meta` file when it opens and while it runs; the Launcher does it too when it opens a project. Rename, move, duplicate and delete assets in the Content Browser, so their `.meta` files go with them and their ids stay; a duplicate is a new asset with an id of its own, and the browser selects it. Tiles, menus, tabs and fields show an asset by its name, without the extension; a tile's tooltip is one line with its name, kind and path in Content without the extension, such as `Crate · Mesh · Content/Meshes/Crate`, and pickers and a prefab's tab use the same line. That path is the one path format of tooltips, menus and messages; a scene or prefab named after its folder shows as the folder, such as `Content/Prefabs/Rover`. Picker and menu entries show the path as their tooltip, so two assets of one name can be told apart; names wrap to two lines, and the kind under the name is drawn in its color. The search matches names with spaces ignored, so `chasecam` finds Chase Camera, or an id. The funnel beside it shows only the kinds you check, ⋯ sets the tile size, and a folder's tooltip counts its assets. The palette's **Copy Asset Id** (`asset.copyid`) copies the selected asset's id.

Double-click or Enter in the Content Browser opens the asset: a scene opens, a prefab opens in a tab, anything else opens in the Asset Viewer. Drag a texture, flipbook, mesh or prefab into the viewport to place it under the mouse, or pick **Place in Scene**. **Show References** lists what uses an asset, and **Delete** asks first when something would break.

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

Each kind of asset is loaded by the module that uses it, by id, from the application's asset registry; each checks the kind:

```cpp
MRenderAssets& Assets = Application.GetRenderAssets();
TResult<TSharedPtr<MTexture>> Arrow = Assets.LoadTexture(View.Arrow.Id);
if (Arrow.IsError()) { FLog::Error(LogGame, "{}", Arrow.GetError().Message); }
```

Each texture and sound loads once and is shared while something holds it. Most of the time you don't load anything yourself: sprites, flipbooks, sound cues and widget screens load what they name.

| Call | Gives |
| --- | --- |
| `GetRenderAssets().LoadTexture(Id)`, `LoadMesh(Id)` | the texture, or the mesh ready to draw |
| `GetAudio().LoadSound(GetAssetRegistry(), Id)` | the sound |
| `GetFlipbooks().Find(Id)` | the flipbook |
| `FInputActionFile::Load(GetAssetRegistry(), Id)` | the contexts and actions of an `.input` file |
| `GetAssetRegistry().LoadText(Id, Type)` | the text of a text asset, such as a widget file |
| `GetRenderAssets().GetLoader()` | the asset loader, which shares the CPU data of meshes and height maps |
| `GetAssetRegistry().GetEntries()` | every asset, sorted by path, for tools |

The registry also watches the content folder. Once a frame the application calls `PollChanges`; then `GetChangedFiles()` and `GetChangedAssets()` list what changed, and each cache drops those assets so they load fresh.

## Meshes

A mesh is a glTF 2.0 model. Every mesh of the model's default scene comes in as one, placed as its nodes place it, in the engine's axes (X forward, Y right, Z up) and centimeters. Its tree of nodes is kept by name, and names give nodes a role:

| Node name | Becomes |
| --- | --- |
| `COL_Box_…`, `COL_Sphere_…`, `COL_Capsule_…`, `COL_Hull_…` | a collision shape, from the node's corners; never drawn |
| `…_LOD1` to `…_LOD7` | a simpler level of detail, drawn when the mesh is small on screen ([Inside the Renderer](Renderer.md#levels-of-detail)) |
| `PART_…` | a part: a piece that moves on its own, such as a turning dish |
| a node with no mesh and no children | a socket: a place to attach things to |
| a node with a point or spot light (`KHR_lights_punctual`) | a lamp of the mesh, lit wherever the mesh is drawn; the node stays a socket |

Names match without regard to case (`_lod1` works too). Nodes under a node keep its role unless their own name gives another: the meshes under an empty `Rock_LOD1` are level 1 (a missing level is warned about, and the levels above it move down to close the gap), and the meshes under `COL_Box_Rock` are part of the collision, never drawn. A collision piece keeps its corners in its node's own space, with the node it hangs on; a Collider 3D of shape `Mesh` places each piece by its node, so pieces stay where the art put them.

A mesh's import settings go in its `.meta` file under `[Import]`, written only when they differ from the defaults. The Asset Viewer's **Import** section edits them:

```toml
[Asset]
Id = "f256abee-6782-4fcc-9404-10eaddb24792"
Type = "Mesh"

[Import]
bSelene = true
```

**Selene** (off by default) marks a dense, still, opaque mesh for clusters with levels of detail the GPU picks per cluster. It is saved today, and the import reads it from Selene's first step on. A duplicate keeps the settings; a changed setting changes the cook key. A value that does not read, or a key with no setting of that name, keeps the asset with the default settings and logs a warning.

### Parts

A part is a piece of a model that moves on its own, without a skeleton. An entity draws one part when its Static Mesh's `Part` names it; with `Part` empty it draws the body, everything outside the parts:

```
Comms Dish      Static Mesh: CommsDish.glb             the base and the mast
└─ Mount        Static Mesh: CommsDish.glb, PART_Mount turns about the mast
   └─ Dish      Static Mesh: CommsDish.glb, PART_Dish  tilts on the mount
```

A part's corners are stored in its node's own space, so it draws at its entity's transform and moving the entity moves the piece. A part's origin is the point it turns about: put the node's origin there in the modeling tool. At the place the model gives it, the part sits where it is in the model. `mesh.addparts` gives a body's entity one child per part at that place, with `Mesh` and `Part` set; in the Details panel, `Part` lists the mesh's parts.

- A part under a part is a child of that part's entity, as the dish is of the mount.
- A part's name has no level-of-detail ending: `PART_Dish_LOD1` is level 1 of `PART_Dish`.
- `FMeshes::FindPart(Data, Name)` finds a part, without regard to case.
- A model placed alone draws only its body; the import line in the Content Browser lists its parts.
- Collision under a part moves with it: a part entity with a Collider 3D of shape `Mesh` collides on the `COL_` pieces under its `PART_` node, else on its own triangles or hull, all in the part's space. The body's pieces, triangles and hull leave its parts out.
- A part is for a piece the model has once. A piece repeated, such as six wheels, is a model of its own, so its copies draw together.

The `parts` view (`show parts`) boxes each drawn part in a color of its own, a name the mesh has no part for in red, and a part that no entity under its body draws in orange where it rests.

Triangles that share a level of detail, a part and a material share one draw. A mirrored node (a negative scale) still faces the right way: its triangles are turned around. Materials keep glTF's full metal-roughness set. When a material has a normal map, every corner gets a tangent: the file's own, or one made the way modeling tools make them, so a baked normal map matches.

| glTF | Becomes |
| --- | --- |
| base color factor and image | `BaseColor`, `BaseColorImage` (alpha is the coverage) |
| metallic-roughness image | `MetalRoughImage`: green scales roughness, blue scales metalness |
| normal image and `scale` | `NormalImage`, `NormalScale` |
| occlusion image and `strength` | `OcclusionImage`, `OcclusionStrength` (red channel) |
| emissive factor, strength and image | `Emissive` in nits, `EmissiveImage` |
| `alphaMode: MASK` and `alphaCutoff` | `AlphaCutoff`; 0 means drawn whole. The base color image's smaller sizes keep the share of pixels the cutoff keeps, so leaves and fences stay as full at a distance; an image two cut-outs share with different cutoffs is stored once for each |
| `alphaMode: BLEND` | cut out at 0.5, with a warning: see-through surfaces are not drawn yet |
| `doubleSided` | `bDoubleSided`; meshes made in code are always two-sided |
| `"extras": {"Cells": [4, 2]}` | `CellColumns`, `CellRows`: the images split into 4×2 cells, one drawn per instance |

A lamp keeps its candela, color and range in centimeters, and its cone angles in degrees; a point light is a cone of 180°. It shines along its node's −Z, as glTF lights do. A light with no range ends where it falls to 1 lux. The mesh's `EmissiveScale` leaves them at their own candela, and 0 turns them off. A directional light is left out with a warning: a scene's sun is a directional light component.

Images are numbered among the mesh's in the order materials first use them. One image used as both color and data, say a base color that is also the occlusion, is decoded twice: once display-encoded, once linear. An occlusion and a metal-roughness map in one file share one decode.

The game reads a model's data once and shares it. The renderer, the physics and the editor all use the same copy:

```cpp
MAssetLoader& Loader = Application.GetRenderAssets().GetLoader();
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

A model's base color and emissive images become sRGB textures, its other images linear ones, each with every smaller size down to 1×1, made by averaging in linear light (data images average their stored values, and a cut-out's alpha keeps its coverage); an odd side weighs three pixels by how much of each lies under the smaller one, so edges are kept. They are filtered between sizes and with 16× anisotropy, so a ground texture stays sharp toward the horizon and does not shimmer in the distance. An image larger than the GPU allows is refused, with a message that gives the limit, and so is one too large to hold in memory with its smaller sizes (about 2 GB). Height-field images keep their 16 bits.

A material made in code names its images as assets instead, such as a terrain's layers: each is decoded on a worker with its smaller sizes, as sRGB when it holds color and linear otherwise, shared by every mesh that names it, and its mesh draws once its images are there.

An image is stored as `Rgba8` (4 bytes a pixel) or `Bc7` (16 bytes for each block of 4×4 pixels, a quarter of the size, read by the GPU as it is):

```cpp
FImages::GetByteCount(1024, 1024, 1, EImageFormat::Bc7); // 1 MB; RGBA8 takes 4 MB
```

Cooked models bring their images as `Bc7` (see Cooking); images read from a source stay `Rgba8`. Every GPU the engine runs on reads BC formats. Work on pixels, such as `FImages::MakeMips`, `FImageFile::SavePng` and golden-image comparisons, takes only `Rgba8` and returns an error for blocks.

`show textures` lists the textures in GPU memory, largest first, with their format, size, sizes held and megabytes, under a total for each format. `Render.TextureMemory` counts their megabytes.

### Smaller sizes, made in linear light

`FImages::MakeMips` adds each smaller size after the pixels of the one above, down to 1×1:

```
1024×1024 ─▶ 512×512 ─▶ 256×256 ─▶ … ─▶ 1×1        all of them together: a third more memory
each pixel below:  stored value ─▶ light ─▶ average of 2×2 ─▶ light ─▶ stored value
```

Averaging stored sRGB values would darken: a black and white checker would come out as stored 128, which is about 22% of the light instead of 50%. So each color value is turned into light first, averaged, and turned back, through tables instead of a power per channel. Data images average their stored values. An odd side of 2n+1 pixels spreads 3 pixels over n by how much of each lies under the new pixel, so no edge row is lost.

A cut-out's alpha would thin as it averages: sparse leaves fade under the cutoff and vanish in the distance. So for a material with an alpha cutoff, each smaller size scales its alpha until the share of pixels at or above the cutoff is the full size's again:

```
full size   30% of pixels at or above the cutoff
8×8         averaged: 8%   ─▶  alpha scaled up until 30% reach the cutoff again
```

On the GPU the texture's sRGB format decodes before filtering, and the sampler blends between the two nearest sizes and takes up to 16 samples along a slanted pixel's footprint (anisotropy), so far ground reads a small size and stays sharp.

| Gives | Costs |
| --- | --- |
| no shimmer at a distance, no decode in the shader, fewer memory reads; cut-outs keep their fill far away | a third more texture memory; the sizes are made on the CPU at each load, on a worker, unless cooked |

`show mips` colors each surface by the size its base color image reads: red for full size, then orange, yellow, green, cyan, blue, violet, and purple for the eighth size and smaller. Ground usually reads the larger sizes near the camera and smaller ones with distance; red far away means a texture too fine for where it is used. The `Images.MakeMips` zone times the work on the workers.

### Block compression

A cooked image is stored as BC7: each 4×4 block of pixels becomes 16 bytes, a few end colors and, for each pixel, a step between them. The GPU reads the blocks as they are, so the image is a quarter of the size in memory and in every read.

```
4×4 pixels as RGBA8: 64 bytes  ─▶  one BC7 block: 16 bytes (end colors + a small index per pixel)
```

Cooking makes the smaller sizes first, in RGBA, then encodes every size of every image of the model with the pinned single-file encoder `bc7enc`, rows of blocks spread over the workers. Color images put the error where the eye notices it least; data images (normals, roughness and metalness, occlusion) weigh every channel the same.

| Gives | Costs |
| --- | --- |
| 4× less texture memory and bandwidth, with no visible change | an encode at cook time; a small loss in quality; images read from a source, standalone textures, UI and pixel art stay RGBA8 |

`show textures` names each texture's format, so cooked images show as BC7 and the total per format shows the saving; `Render.TextureMemory` counts the megabytes, and the `Cook.EncodeBc7` zone times the encode.

## Cooking

Cooking reads each `.glb` model once, as a load would, compresses its images into BC7 blocks, and stores the result where loads look first:

```
> asset.cook                       # every model of the project; asset.cook --asset=Rover.glb for one
Cooked 21 of 21 models (0 up to date), 30.23 MB to 48.84 MB, in 4.4 s
> asset.cook
Cooked 0 of 21 models (21 up to date), 0.00 MB to 0.00 MB, in 0.0 s
```

A model is up to date when both its files are there and read back whole; a damaged one is cooked again. A model that cannot be cooked does not stop the others: the command cooks the rest, then fails with every model it could not cook.

Run it in `<Project>CLI` or the editor console. Builds and checks never cook. A load uses the cooked files when they match the model ([how](#cooked-data-keyed-by-a-content-hash)) and reads the source otherwise, so a game with no cooked data still runs, only slower to load, and an edited model reads its source until it is cooked again. Only `.glb` models are cooked; `.gltf` models always load from their source.

Cooked files go to `Intermediate/Cooked/` beside `Content`, or to the folder `MOON_COOKED_DATA` names, which worktrees and checkouts can share. Deleting the folder only means loading from source until the next cook. `-NoCooked` reads every model from its source; golden-image tests and benchmarks always do, and tests ignore `MOON_COOKED_DATA`, so their pixels and numbers never depend on what a machine has cooked. Every image of a model is cooked as [BC7](#block-compression), at `FCookedFile::Bc7Level` (0, the fastest).

```cpp
const uint64 Key = FCookedFile::ReadKey("Content/Rover.glb").GetValue();
const FString File = FCookedFile::GetPath(FCookedFile::GetDirectory(ContentDirectory), Key, "mesh");
TResult<FMeshData> Cooked = FCookedFile::ReadMesh(FileBytes, Key); // an error for a stale or damaged file
```

### Cooked data keyed by a content hash

A cooked file is the loader's own data, written out by Core's `FBinary`: member by member through reflection, with runs of plain numbers copied as they are in memory. A read copies them back, so a hit skips parsing, decoding, making the smaller sizes, the tangents and the [tree of boxes](#a-tree-of-boxes-per-mesh). The files are named by a key that hashes what shapes the data:

```
load Rover.glb ─▶ hash Rover.glb + Rover.glb.meta + FBinary::HashLayout + Bc7Level + ImportVersion = key
              ─▶ <key>.mesh and <key>.images there, whole, for this key?  yes ─▶ copy back   (Assets.CookedHits)
                                                                         no  ─▶ read Rover.glb (Assets.CookedMisses)
```

A changed model, setting or engine type gives a new key, so a stale file is never found and a folder shared by worktrees never mixes them up; there is no list of what was cooked to keep in step. Only the `.glb` and its `.meta` are hashed: a `.glb` whose images or buffers are outside files keeps its key when those files change, so cook it again or load with `-NoCooked`. A file starts with what it holds, its key and a hash of the rest; reading checks all three, every length, and that every index (vertices, sections, nodes, parts, box tree) names something the mesh has, so a damaged file is read from source instead of reaching the renderer. Raise `FCookedFile::ImportVersion` whenever the file format, reading models, making smaller sizes or the pinned encoder makes other data; two golden tests, one over a model's mesh and one over its cooked images, fail until it is raised.

| Gives | Costs |
| --- | --- |
| faster starts; a load of a model's data alone never reads its images; a cook of models already cooked does almost nothing | disk space, as BC7 is larger than PNG on disk; every load still reads and hashes its source, and a hit also hashes each cooked file; a 64-bit key could collide (very unlikely); outside images and buffers are not in the key; a change to reading models needs an `ImportVersion` bump |

`Assets.CookedHits` and `Assets.CookedMisses` count the reads served by cooked files and those that went to the source; the `Assets.ReadCooked` zone times the lookup and copy on the workers. `show textures` shows the BC7 images a hit gave.

## Inside the loader

The render assets (`MRenderAssets`, `Application.GetRenderAssets()`) own what the game draws: GPU textures and GPU meshes. Below them, the asset loader (`MAssetLoader`) owns only CPU data (meshes, height maps), so the physics and tools use it without a renderer. Each frame, for a mesh nothing has drawn yet:

```
game thread                                         a worker
───────────                                         ────────
world renderer meets a Static Mesh with no GPU mesh
  holds the instance aside, RequestMesh(Id)
    └─ RequestMeshData(Id, true) ──────────────────▶ cooked files for the key?  copy them back
                                                    else FGltfFile::Load: nodes, sections, tangents,
                                                         FMeshes::Finish: box, tree of boxes, LOD errors
                                                         FGltfFile::LoadImages: decode, smaller sizes
                                                    writes only its own result
MRenderAssets::Update, once a frame
  Loader.Update()  ◀── takes each finished result into its entry, logs its warnings once
  FinishMeshes()   ─── once the image assets its materials name are decoded:
                       TakeImages + FindMeshData ─▶ Renderer.CreateMesh ─▶ the instance draws
```

A job writes only into its own result, and the game thread takes it at one known point, so nothing is locked. Data, once made, never changes (`const`), so the renderer, the physics and the editor read the same copy from any thread; a reload makes a new copy instead of changing the old. The physics asks for the data alone (`RequestMeshData(Id)`), for every new collider side by side, and waits when a step needs them; `MRenderAssets::LoadMesh` waits the same way for a mesh a tool needs at once.

### Loading on workers

A mesh starts loading the first time something asks for it, and one job reads its data and its images, so a model is opened once and has one place where it fails. Until the job is done, the instance waits outside the GPU scene and draws nothing; then it appears.

| Gives | Costs |
| --- | --- |
| no hitch when something new appears; one read and one error path per model | it draws a few frames later; the physics waits for a mesh that nothing asked for before |

No view shows the meshes still loading yet; a mesh that loads late simply pops in. Insights shows the work on the workers' rows as the `Gltf.Load`, `Gltf.LoadImages`, `Images.MakeMips` and `Meshes.Finish` zones, and `MRenderAssets::LoadMesh` waiting for the image assets a material names as `Assets.WaitMeshImages`.

### One CPU copy of each mesh

The loader hands out shared pointers to one `const FMeshData`. Whoever builds something from it, such as the physics building a hull, keeps the pointer; a reload swaps in a new copy, and the holder sees the pointer differ and builds again:

```
loader:  Rover ─▶ FMeshData #2           physics: Rover's hull, built from #2
Rover.glb changes, reload
loader:  Rover ─▶ FMeshData #3           physics: #3 ≠ #2, so it builds the hull again; #2 goes when it lets go
```

`GetMeshReadCount()` grows with every new copy, so a holder that saw the same count skips the per-mesh compare. Loading a scene calls `ReleaseUnused()`, which forgets every entry only the loader holds. The editor holds nothing: picking and the wireframe ask the loader each time.

| Gives | Costs |
| --- | --- |
| no second read for collision or picking; a changed file reaches hulls and picking with no callbacks | the copy stays until a scene loads |

The Content Browser's import line gives a model's triangles, draws and nodes; no counter shows the memory held yet.

### A tree of boxes per mesh

`FMeshes::Finish` builds a tree of boxes over the full mesh's body (level 0, parts left out). The root box holds every triangle; a box is split in two at the middle triangle along the longest side of its triangles' centers, until a box holds 4 triangles or fewer. Nodes sit in one array, a node's two children side by side:

```
root: every triangle
├─ the half whose centers lie left along the longest side
│  ├─ …
│  └─ leaf: up to 4 triangles
└─ the other half
   └─ …
```

`FMeshes::Raycast` walks the tree with a small stack, skips every box the ray misses or meets farther than the nearest hit so far, and tests triangles only in the leaves it reaches. The same tree measures each level of detail's error against the full mesh.

| Gives | Costs |
| --- | --- |
| a ray into a large mesh tests a few boxes and triangles instead of all of them | built on the worker at each load unless cooked, and nearly doubles the CPU copy |

The `Meshes.Finish` zone times the build; the editor's rays show as `Editor.TraceMeshes`.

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

Types.RegisterStruct<FShipGameSettings>();                                                        // in RegisterTypes
const TResult<FShipGameSettings> Settings = Application.ReadGameSettings<FShipGameSettings>();   // in OnStart
```

```toml
# Content/Settings/Ship.toml, named as GameSettings in Ship.project
[ShipGameSettings]
Ship = "73e5724b-5d18-4e20-877f-1f3a3f102a64"
TopSpeed = 1200.0
```

The file has one table, named after the struct without its `F`. `ReadGameSettings` reads the file at each call, so Play in the editor sees the last save. It fails when the project names no file or the file holds another struct's table, and warns about keys the struct does not have. A tool that knows the struct only while it runs names the file: `FindGameSettingsStruct(File)` says which registered struct it holds (or why it cannot read), `ReadGameSettings(File, Struct, Values)` reads it, and `WriteGameSettings(File, Struct, Values)` writes the table back with the values that differ from the defaults.

**Settings → Scenes & Startup** picks the file and edits its values through those two calls; with none picked, a **Create** button runs `asset.create`, which makes a data asset from text:

```
> asset.create --name=Ship --folder=Settings --text="[ShipGameSettings]"
Created Ship.
```

## When something is wrong

The game does not start when two `.meta` files share an id, a `.meta` file cannot be read, or a `.meta` file has no file beside it. The error lists every problem at once, each with the file to fix.

## Next

[Guide 3](../Guides/03-AddingContent.md) adds a picture and a sound and uses them in a scene.
