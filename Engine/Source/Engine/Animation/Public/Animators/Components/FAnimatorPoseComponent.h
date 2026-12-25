#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Poses/Data/FPoseStep.h"

// The pose of an Animator with a model; never saved
struct FAnimatorPoseComponent final
{
    /** The mesh that it moves */
    TSharedPtr<const struct FMeshData> Mesh;

    /** The recipe of the pose that is due, the pose last */
    TArray<FPoseStep> Steps;

    /** True while Now is not worked out from Steps yet */
    bool bDue = false;

    /** Where each node is relative to its parent, after the last step but one and after the last */
    TArray<FTransform> Last;
    TArray<FTransform> Now;

    /** True when the picture shows Now, and nothing moves */
    bool bShown = false;

    /** For a world that does not play: what the pose was made from */
    FString Key;
};
