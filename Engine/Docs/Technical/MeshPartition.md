# Mesh Partition

The engine can cut any large mesh or surface into parts. It then builds, simplifies and shows each part on its own. This keeps large worlds fast: a small change costs a small build, and far ground takes little memory.

Nothing here belongs to [terrain](Terrain.md). Terrain is one user. A cave, a planet, voxels or an imported mesh can use the same parts.

There are two sizes of part:

| Part | Size | Use it for |
| --- | --- | --- |
| **Piece** | Thousands of triangles. Each piece is a mesh | A surface that changes, or that is too large to keep in full detail |
| **Cluster** | Up to 128 triangles. A mesh has many clusters | Data for a graphics card, to skip or simplify small parts of a mesh |

The renderer draws clusters for meshes with [Selene](Selene.md) on. Pieces draw as whole meshes. See [Limits](#limits).

To use it, add `"MeshPartition"` to the `Dependencies` of your module.

## Keep a surface that changes

`MMeshPartition` keeps the pieces of a surface. Give it a key and a place for each piece, and a function that makes the mesh of one piece:

```cpp
#include "Partition/MMeshPartition.h"

MMeshPartition Partition(&Jobs, Loader);

TArray<FMeshPiece> Pieces;
for (int32 Index = 0; Index < Count; ++Index)
{
    FMeshPiece Piece;
    Piece.Key = HashOfWhatThePieceIsMadeFrom(Index);
    Piece.Origin = PlaceOf(Index);
    Pieces.Add(Piece);
}
Partition.SetPieces(Pieces, [Surface](int32 Piece, int32 FirstLevel)
{
    return BuildPiece(*Surface, Piece, FirstLevel);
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

Without a job system, `Update` builds at once. `Finish` waits until all pieces are ready, such as before a level starts.

## Keep only the detail that shows

Tell the partition what looks at the surface. Each piece then leaves out the levels of detail that are too fine for any view:

```cpp
#include "Components/Library/FCameras.h"

// At most 1 pixel of error, in the space of the surface
Partition.SetViews({FCameras::GetDetailView(Camera, 1.0f).ToLocal(SurfaceTransform)});
```

`FirstLevel` in your build function is the number of levels to leave out. When the camera comes near, the piece is built again with more detail. Without views, each piece keeps every level.

Your mesh must set `LodErrors`: how far each level strays from the full mesh, in centimeters. The partition reads them from the first full build of a piece.

## One rule for detail

All of the engine picks detail by the same rule: **a level is fine enough when its error is smaller than some pixels on the screen**. A large, rough shape keeps its detail for longer than a flat one at the same distance.

`FDetailView` holds that rule for one view. It turns pixels into the centimeters that a surface may stray at a distance. `FMeshDetail` picks the level:

```cpp
#include "Meshes/Library/FMeshDetail.h"

const float Allowed = FMeshDetail::GetAllowedError(Views, Center, Radius);
const int32 Level = FMeshDetail::PickLevel(Mesh.LodErrors, Allowed);
```

The renderer uses `FDetailView` for the camera, with the pixels of [`r.LodError`](SettingsAndConsole.md), and gives the result to its shadow views. Clusters use the same rule. See [Clusters with levels](#clusters-with-levels).

These types are in the module `Assets`, so the renderer and tools can use them without `MeshPartition`.

## Split a mesh

`FMeshClusters` cuts a mesh that you have already:

```cpp
#include "Partition/Library/FMeshClusters.h"

const FMeshClusterSet Clusters = FMeshClusters::Split(Mesh);          // Up to 128 triangles in each
const FMeshClusterSet Pieces = FMeshClusters::SplitPieces(Mesh, 4000); // Up to 4000 triangles in each
const FMeshData First = FMeshClusters::MakeMesh(Mesh, Pieces, 0, 4);  // The first piece, with 4 levels of detail
```

- `Split` cuts each section of the mesh apart. A cluster has one material, one part and one level of detail.
- `SplitPieces` cuts the full mesh. A piece can have several materials.
- `MakeMesh` keeps the border of a piece the same in all levels of detail, so two pieces beside each other always fit.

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
FMeshClusters::Cut(Mesh, &Jobs);
```

It works from the full mesh up:

1. It puts about 16 clusters that lie side by side in a **group**.
2. It locks the border of the group, and makes the triangles inside half as many.
3. It cuts the result into new clusters. These take the place of the whole group.
4. It starts again with the new clusters, in other groups, until one cluster is left or nothing gets simpler.

A border that is locked in one round is inside of a group in the next, so no part stays detailed forever.

Each group has one sphere and one error. All its clusters ask the same question about them, so either the whole group shows or its simpler copy does. This is why no gap opens between two levels. `FMeshDetail::IsClusterShown` is that question on the CPU:

```cpp
if (FMeshDetail::IsClusterShown(Mesh, Index, View))
```

`Cut` keeps the triangles of each section in one row, so you can still draw the mesh whole. The simpler triangles come after all sections.

The simplest groups come first in each section, so a far view reads only the first clusters. After those, groups that lie together in space also lie together in the list. `FMeshDetail::GetClusterBlocks` gives the blocks of 64 clusters that follow each other, and `FMeshDetail::MayShowBlock` tells if a view can show any cluster of one.

`Cut` makes no levels for materials with holes. Where two materials meet, the border stays as it is.

## Reference

### MMeshPartition

| Function | Result |
| --- | --- |
| `SetPieces(Pieces, Build)` | Sets the pieces. Only those with a new key are built |
| `SetViews(Views)` | Sets what looks at the pieces |
| `Update()` | Takes the finished meshes. Gives the pieces that have a new mesh |
| `Finish()` | Waits until each piece shows its last key |
| `GetMesh(Piece)` | The mesh to show, as an asset id for a **Static Mesh** |
| `GetFirstLevel(Piece)` | How many of its finest levels a piece leaves out |
| `HasEveryMesh()` | True when each piece has a mesh to show |
| `IsBuilding()` | True while a piece waits for its last mesh |
| `GetBuildCount()` | How many meshes it built so far, for tests and debug |

### FMeshClusters

| Function | Result |
| --- | --- |
| `Split(Mesh, MaxTriangles)` | The clusters of a mesh. At most 512 triangles in each |
| `SplitPieces(Mesh, MaxTriangles)` | The pieces of the full mesh |
| `Cut(Mesh, Jobs)` | Cuts a mesh for drawing, with levels of detail. Keeps the clusters and their groups in the mesh |
| `Update(Set, Mesh, Min, Max)` | Measures the clusters in a box again. Gives those that changed |
| `FindInBox(Set, Min, Max)` | The clusters that touch a box |
| `FacesAway(Cluster, Eye)` | True when a camera at `Eye` sees only the backs of its triangles |
| `MakeMesh(Mesh, Set, Piece, Levels)` | One piece as a mesh with levels of detail |

## Limits

- The renderer draws each piece as a whole mesh. Only a mesh that `Cut` prepared draws in clusters: a cooked one with [Selene](Selene.md) on, or one from your code.
- A piece that changes is built in full first, because its errors are not known before. Then it is built again with less detail if it is far away.
- `Update` of `FMeshClusters` does not follow a mesh that gets or loses triangles.
- The meshes are in memory. The partition does not read them from disk piece by piece.

## Source

| Type | Module | Responsibility |
| --- | --- | --- |
| `FMeshCluster`, `FMeshClusterGroup` | `Assets` | One cluster of a mesh, and clusters that get simpler together |
| `FDetailView`, `FMeshDetail` | `Assets` | The rule that picks detail |
| `FCameras` | `World` | The rule for a camera of the world |
| `FMeshClusters` | `MeshPartition` | Splits a mesh |
| `FClusterLevels` | `MeshPartition` | Makes the simpler clusters |
| `MMeshPartition` | `MeshPartition` | Builds and keeps the pieces of a surface |

The module is in `Engine/Source/Engine/MeshPartition`. It uses only `Core` and `Assets`.
