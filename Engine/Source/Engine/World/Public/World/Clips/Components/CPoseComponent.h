#pragma once

#include "Core/CoreMinimal.h"

// The pose that the entity's mesh is drawn in. What moves the bones sets it, and it is never saved
struct CPoseComponent final
{
    /** The pose; its mesh is the one that the entity shows */
    TSharedPtr<const struct FMeshPose> Pose;

    /** Where each node is relative to its parent after the last step, for what is attached to them. Empty while nothing is */
    TArray<FTransform> Nodes;

    /** When the pose is one of a single clip: the clip among the mesh's, and the time in it. Else -1 */
    int32 Clip = IndexNone;
    float Seconds = 0.0f;
};
