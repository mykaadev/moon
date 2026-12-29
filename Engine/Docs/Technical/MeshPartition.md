# Mesh Partition

The engine can cut any large mesh or surface into parts. It then builds, simplifies and shows each part on its own. This keeps large worlds fast: a small change costs a small build, and far ground takes little memory.

Nothing here belongs to [terrain](Terrain.md). Terrain is one user. A cave, a planet, voxels or an imported mesh can use the same parts.

There are two sizes of part:

| Part | Size | Use it for |
| --- | --- | --- |
| **Piece** | Thousands of triangles. Each piece is a mesh | A surface that changes, or that is too large to keep in full detail |
| **Cluster** | Up to 128 triangles. A mesh has many clusters | The parts that the graphics card skips or draws simpler |

[Selene](Selene.md) draws each piece in its clusters, as it draws every mesh. The partition cuts them on the worker that builds the piece.

To use it, add `"MeshPartition"` to the `Dependencies` of your module.

## Keep a surface that changes

`MMeshPartition` keeps the pieces of a surface. Give it a key and a place for each piece, and a function that makes the mesh of one piece:

```cpp
#include "MeshPartition/Partition/Objects/MMeshPartition.h"

MMeshPartition Partition(&Jobs, Loader);

TArray<FMeshPiece> Pieces;
for (int32 Index = 0; Index < Count; ++Index)
{
    FMeshPiece Piece;
    Piece.Key = HashOfWhatThePieceIsMadeFrom(Index);
    Piece.Origin = PlaceOf(Index);
    Pieces.Add(Piece);
}
Partition.SetPieces(Pieces, [Surface](int32 Piece)
{
    return BuildPiece(*Surface, Piece);
});

// Once each frame
for (const int32 Piece : Partition.Update())
{
    ShowMesh(Piece, Partition.GetMesh(Piece));
}
```

A key is a hash of all that the mesh depends on, such as the points and the material. The partition compares it with the last one:

- The key is the same: nothing happens.
- The key is new: a worker builds the mesh. The old mesh stays until the new one is ready, so the surface has no gap.
- The key came before, and its mesh is still kept: the partition shows that mesh again.

The build function runs on a worker thread. Give it its own copy of what it reads, such as a shared pointer to data that never changes. It must not read the world.

Build each piece in full detail. Give two pieces beside each other the same corners along their border. The partition keeps those corners at every distance, so no gap opens between a near piece and a far one.

For pieces that only physics uses, give `EPieceUse::Collide` to the constructor. They are not cut.

Without a job system, `Update` builds at once. `Finish` waits until all pieces are ready, such as before a level starts.

## Show the pieces under an entity

`MPieceChildren` keeps a partition for an entity and shows each piece as a generated child. [Water](Water.md), [blockout meshes](Blockout.md) and [terrain](Terrain.md) use it. Generated children are not saved, and the **Outliner** hides them.

```cpp
#include "MeshPartition/Partition/Objects/MPieceChildren.h"

TUniquePtr<MPieceChildren> Rocks = MakeUnique<MPieceChildren>(Jobs, *Loader, Entity, "Rock");

// When the entity changed
Rocks->Choose(Layout).SetPieces(Pieces, Build);
Rocks->ShowAll();

// Once each frame
Rocks->Update();
```

`Layout` is a number that stands for what all pieces share, such as how many there are along each side:

- While it stays the same, each piece changes as soon as its own mesh is ready.
- With another one, the old pieces stay until all the new ones are ready. Then they change places together.

Set `Material` of a piece to draw it with that material. When a child needs more, such as a collider, give `Update` and `ShowAll` a function. It gets each child that shows a piece, and the number of the piece:

```cpp
Rocks->Update([](FEntity Child, int32 Piece)
{
    Child.FindOrAddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Mesh;
});
```

Destroy the `MPieceChildren` when the entity goes, as it holds the meshes.

## Keep only the detail that shows

Tell the partition what looks at the surface. Each piece then leaves out of memory the clusters that are too fine for any view:

```cpp
#include "World/Libraries/LCamerasLibrary.h"

// At most 1 pixel of error, in the space of the surface
Partition.SetViews({LCamerasLibrary::GetView(Camera).GetDetailView(1.0f, MWorldViews::Lines).ToLocal(SurfaceTransform)});
```

When the camera comes near, the piece is built again with more detail. When it goes away, the partition takes the clusters to keep from the mesh that it has. Without views, each piece keeps all of them.

## One rule for detail

All of the engine picks detail by the same rule: **a level is fine enough when its error is smaller than some pixels on the screen**. A large, rough shape keeps its detail for longer than a flat one at the same distance.

`FDetailView` holds that rule for one view. It turns pixels into the centimeters that a surface may stray at a distance. `LMeshDetailLibrary` picks the level:

```cpp
#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"

const float Allowed = LMeshDetailLibrary::GetAllowedError(Views, Center, Radius);
const TArray<float> Errors = LMeshClustersLibrary::GetLevelErrors(Mesh);
const int32 Level = LMeshDetailLibrary::PickLevel(Errors, Allowed);
```

The renderer uses `FDetailView` for the camera, with the pixels of [`r.DetailError`](SettingsAndConsole.md). Shadows measure in the points of the shadow map in place of pixels. Clusters use the same rule. See [Clusters with levels](#clusters-with-levels).

These types are in the module `Assets`, so the renderer and tools can use them without `MeshPartition`.

## Split a mesh

`LMeshClustersLibrary` cuts a mesh that you have already:

```cpp
#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"

const FMeshClusterSet Clusters = LMeshClustersLibrary::Split(Mesh);          // Up to 128 triangles in each
const FMeshClusterSet Pieces = LMeshClustersLibrary::SplitPieces(Mesh, 4000); // Up to 4000 triangles in each
const FMeshData First = LMeshClustersLibrary::MakeMesh(Mesh, Pieces, 0);      // The first piece
```

- `Split` cuts each section of the mesh apart. A cluster has one material and one part.
- `SplitPieces` cuts the full mesh. A piece can have several materials.
- `MakeMesh` makes a piece a mesh of its own, with only the corners that it uses.

The same mesh always gives the same clusters.

A cluster has:

| Value | Use |
| --- | --- |
| `Center`, `Radius` | The sphere around it, to skip clusters out of view and to measure the distance |
| `BoundsMin`, `BoundsMax` | The box around it |
| `ConeAxis`, `ConeCutoff` | Where its triangles face. `FacesAway` tells if a camera sees only their backs |
| `Error` | How far it strays from the full mesh, in centimeters |
| `Level` | How many times its triangles were made simpler. 0 in the full mesh |
| `Group`, `Parent` | The groups it was made from, and is in. See [Clusters with levels](#clusters-with-levels) |
| `Section` | The section of the mesh that it comes from, or -1 for a piece |
| `Key` | A hash of its triangles, to give to `MMeshPartition` |

After you move points of the mesh, call `Update` with the box around the change. It measures the clusters there again, and gives the ones that changed. For a mesh with other triangles than before, split it again.

## Clusters with levels

`Cut` prepares a mesh to be drawn in clusters. It also makes simpler clusters for the parts that are far away:

```cpp
LMeshClustersLibrary::Cut(Mesh, &Jobs);
```

You only need this to choose when the work happens. A mesh that is not cut when it is drawn for the first time is cut then, on the main thread, which can take longer than a frame for a large mesh.

It works from the full mesh up:

1. It puts about 16 clusters that lie side by side in a **group**.
2. It locks the border of the group, and makes the triangles inside half as many.
3. It cuts the result into new clusters. These take the place of the whole group.
4. It starts again with the new clusters, in other groups, until one cluster is left or nothing gets simpler.

A border that is locked in one round is inside of a group in the next, so no part stays detailed forever.

Each group has one sphere and one error. All its clusters ask the same question about them, so either the whole group shows or its simpler copy does. This is why no gap opens between two levels. `LMeshDetailLibrary::IsClusterShown` is that question on the CPU:

```cpp
if (LMeshDetailLibrary::IsClusterShown(Mesh, Index, View))
```

`Cut` keeps the full triangles of each section in one row. The simpler triangles come after all sections.

The simplest groups come first in each section, so a far view reads only the first clusters. After those, groups that lie together in space also lie together in the list. `LMeshDetailLibrary::GetClusterBlocks` gives the blocks of 64 clusters that follow each other, and `LMeshDetailLibrary::MayShowBlock` tells if a view can show any cluster of one.

Where two materials meet, the border stays as it is. An open edge, such as the side of a flat ground, gets simpler too. Set `bKeepBorder` when another mesh must fit there.

`Trim` leaves out the clusters that are finer than some error, to save memory. `GetLevelErrors` tells which errors make a difference.

## Reference

### MMeshPartition

| Function | Result |
| --- | --- |
| `SetPieces(Pieces, Build)` | Sets the pieces. Only those with a new key are built |
| `SetMaterials(Materials, Key)` | Gives all pieces these materials, from the next `SetPieces` on. When only the materials change, give another `Key`: the pieces keep their shape and are not built again |
| `SetViews(Views)` | Sets what looks at the pieces |
| `Update()` | Takes the finished meshes. Gives the pieces that have a new mesh |
| `Finish()` | Waits until each piece shows its last key |
| `GetMesh(Piece)` | The mesh to show, as an asset id for a **Static Mesh** |
| `GetFirstLevel(Piece)` | How many times the triangles that a piece keeps are halved at least. 0 for full detail |
| `HasEveryMesh()` | True when each piece has a mesh to show |
| `IsBuilding()` | True while a piece waits for its last mesh |
| `GetBuildCount()` | How many meshes it built so far. Meshes that only got other materials do not count |

### LMeshClustersLibrary

| Function | Result |
| --- | --- |
| `Split(Mesh, MaxTriangles)` | The clusters of a mesh. At most 512 triangles in each |
| `SplitPieces(Mesh, MaxTriangles)` | The pieces of the full mesh |
| `Cut(Mesh, Jobs, bKeepBorder)` | Cuts a mesh for drawing, with simpler clusters. Keeps the clusters and their groups in the mesh |
| `GetLevelErrors(Mesh)` | How far the clusters of each level stray from the full mesh, in centimeters |
| `Trim(Mesh, Error)` | Leaves out the clusters that are finer than a view with this error shows |
| `Update(Set, Mesh, Min, Max)` | Measures the clusters in a box again. Gives those that changed |
| `FindInBox(Set, Min, Max)` | The clusters that touch a box |
| `FacesAway(Cluster, Eye)` | True when a camera at `Eye` sees only the backs of its triangles |
| `MakeMesh(Mesh, Set, Piece)` | One piece as a mesh |

## Limits

- A piece never has fewer triangles than its border needs. A far surface of many small pieces draws more than one of a few large pieces.
- A piece that changes is built in full first, because its errors are not known before. Then it is built again with less detail if it is far away.
- `Update` of `LMeshClustersLibrary` does not follow a mesh that gets or loses triangles.
- The meshes are in memory. The partition does not read them from disk piece by piece.

## Source

| Type | Module | Responsibility |
| --- | --- | --- |
| `FMeshCluster`, `FMeshClusterGroup` | `Assets` | One cluster of a mesh, and clusters that get simpler together |
| `FDetailView`, `LMeshDetailLibrary` | `Assets` | The rule that picks detail |
| `LCamerasLibrary`, `FWorldView` | `World` | The rule for a camera of the world |
| `LMeshClustersLibrary` | `Assets` | Splits, cuts and trims a mesh |
| `LClusterLevelsLibrary` | `Assets` | Makes the simpler clusters |
| `MMeshPartition` | `MeshPartition` | Builds and keeps the pieces of a surface |

The module is in `Engine/Source/Features/MeshPartition`. It uses only `Core` and `Assets`.
