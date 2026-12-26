#pragma once

#include "Assets/Meshes/Types/FMeshBone.h"
#include "Assets/Meshes/Types/FMeshClip.h"
#include "Assets/Meshes/Types/FMeshCluster.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Core/CoreMinimal.h"

// A 3D model as the CPU holds it: triangles, materials, nodes, lamps and collision shapes
struct FMeshData final
{
    /** The corners of every triangle */
    TArray<FMeshVertex> Vertices;

    /** Three per triangle, each naming a corner */
    TArray<uint32> Indices;

    /** One per corner, or none when no material has a normal map */
    TArray<FMeshTangent> Tangents;

    /** One per corner, or none when nothing moves the corners. Those of a part stay */
    TArray<FMeshWeights> Weights;

    /** The runs of triangles, one for each part and material */
    TArray<FMeshSection> Sections;

    /** The clusters it is drawn in, each a run of its triangles and those of a section in a row; none before it is cut */
    TArray<FMeshCluster> Clusters;

    /** The groups of clusters with simpler copies, those of a section in a row, the one that strays most first */
    TArray<FMeshClusterGroup> ClusterGroups;

    /** The materials */
    TArray<FMeshMaterial> Materials;

    /** The images the materials name by their place here, each once for each way it is decoded */
    TArray<FMeshImage> Images;

    /** The nodes, each after its parent */
    TArray<FMeshNode> Nodes;

    /** The bones that Weights names. While the nodes are at rest, a corner can still lie elsewhere than in Vertices */
    TArray<FMeshBone> Bones;

    /** The movements of the nodes, in the order of the file */
    TArray<FMeshClip> Clips;

    /** The pieces that move on their own, each after the part it hangs from */
    TArray<FMeshPart> Parts;

    /** The lamps inside it */
    TArray<FMeshLight> Lights;

    /** The shapes the art gives for collision */
    TArray<FMeshCollision> Collision;

    /** The lowest corner of the box around the full mesh's body, its parts left out */
    FVector BoundsMin;

    /** The highest corner of the box around the full mesh's body, its parts left out */
    FVector BoundsMax;

    /** How far from BoundsMin a material's grid starts */
    FVector GridOffset;

    /** The tree of boxes around the triangles of the full mesh's body, its root first */
    TArray<FMeshBvhNode> BvhNodes;

    /** The triangles that the tree's leaves hold, by their place among the triangles */
    TArray<int32> BvhTriangles;

    /** What reading it left out or could not do well, as sentences, each once */
    TArray<FString> Warnings;
};
