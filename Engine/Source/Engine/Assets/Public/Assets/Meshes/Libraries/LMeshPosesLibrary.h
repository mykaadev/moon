#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Meshes/Types/FMeshPose.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FMatrix44.h"

// Where the nodes and bones of a mesh are in a pose, which is the place of each node relative to its parent
class LMeshPosesLibrary final
{
public: // Functions
    LMeshPosesLibrary() = delete;

    /** The clip called Name of Data, or -1; ignores case */
    [[nodiscard]] static int32 FindClip(const FMeshData& Data, FStringView Name);

    /** The pose in which the file holds Data */
    [[nodiscard]] static TArray<FTransform> GetRestPose(const FMeshData& Data);

    /** Puts the nodes that Clip moves to where they are at Seconds, from 0 to its length. The others stay */
    static void Sample(const FMeshClip& Clip, float Seconds, TArray<FTransform>& Pose);

    /** Mesh with its nodes at Nodes, each relative to its parent */
    [[nodiscard]] static TSharedPtr<const FMeshPose> MakePose(const TSharedPtr<const FMeshData>& Mesh, TArray<FTransform> Nodes);

    /** Where each node of Data is in the space of the mesh in Pose */
    [[nodiscard]] static TArray<FMatrix44> GetNodeMatrices(const FMeshData& Data, TArrayView<const FTransform> Pose);

    /** Where the node Node of Data is in the space of the mesh in Pose. It leaves out the shear that a turn under an uneven scale makes */
    [[nodiscard]] static FTransform GetNodePlace(const FMeshData& Data, TArrayView<const FTransform> Pose, int32 Node);

    /** How each bone of Data moves its corners when the nodes are at Nodes */
    [[nodiscard]] static TArray<FMatrix44> GetBoneMatrices(const FMeshData& Data, TArrayView<const FMatrix44> Nodes);

    /** Where the corner Vertex of Data is when its bones move by Bones */
    [[nodiscard]] static FVector GetPosition(const FMeshData& Data, int32 Vertex, TArrayView<const FMatrix44> Bones);

    /** A box around all corners that the bones of Data move when its nodes are at Nodes; false when they move none */
    [[nodiscard]] static bool GetBounds(const FMeshData& Data, TArrayView<const FMatrix44> Nodes, FVector& OutMin, FVector& OutMax);

private: // Functions
    /** The place of Seconds between two of Times: the key before it, and how far on the way to the next in OutAlpha */
    [[nodiscard]] static int32 FindKey(TArrayView<const float> Times, float Seconds, float& OutAlpha);
};
