#pragma once

#include "CoreMinimal.h"
#include "Meshes/MeshesTypes.h"

// A 3D model as the CPU holds it: its triangles in the mesh's space, a part's in its own, its materials, its tree of
// named nodes, its lamps, the shapes it gives for collision, and a tree of boxes for finding triangles
struct FMeshData final
{
    /** The corners of every drawn triangle, at every level of detail, in centimeters; the full mesh's corners first */
    TArray<FMeshVertex> Vertices{};

    /** Three per triangle, each naming a corner */
    TArray<uint32> Indices{};

    /** One per corner, or none when no material has a normal map */
    TArray<FMeshTangent> Tangents{};

    /** The runs of triangles: one per level of detail, part and material, in order of level, so the full mesh's come
     *  first */
    TArray<FMeshSection> Sections{};

    /** How far each level of detail's surface strays from the full mesh's at most, in centimeters, one per level, so 0
     *  first; empty when not known */
    TArray<float> LodErrors{};

    /** The materials */
    TArray<FMeshMaterial> Materials{};

    /** The images the materials name by their place here, each once for each way it is decoded */
    TArray<FMeshImage> Images{};

    /** The nodes, each after its parent */
    TArray<FMeshNode> Nodes{};

    /** The pieces that move on their own, each after the part it hangs from */
    TArray<FMeshPart> Parts{};

    /** The lamps inside it */
    TArray<FMeshLight> Lights{};

    /** The shapes the art gives for collision */
    TArray<FMeshCollision> Collision{};

    /** The lowest corner of the box around the full mesh's body, its parts left out */
    FVector BoundsMin{};

    /** The highest corner of the box around the full mesh's body, its parts left out */
    FVector BoundsMax{};

    /** How far from BoundsMin the grid of a material starts. Meshes that join, such as the chunks of a terrain, share one
     *  grid this way */
    FVector GridOffset{};

    /** The tree of boxes around the triangles of the full mesh's body, its root first */
    TArray<FMeshBvhNode> BvhNodes{};

    /** The triangles that the tree's leaves hold, by their place among the triangles */
    TArray<int32> BvhTriangles{};

    /** What reading it left out or could not do well, as sentences, each once */
    TArray<FString> Warnings{};
};
