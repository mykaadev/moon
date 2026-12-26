#pragma once

#include "Animation/Poses/Types/FPoseStep.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// The pose of an Animator with a model; never saved
struct CAnimatorPoseComponent final
{
    /** The mesh that it moves */
    TSharedPtr<const struct FMeshData> Mesh;

    /** The recipe of the pose that is due, the pose last */
    TArray<FPoseStep> Steps;

    /** True while Now is not worked out from Steps yet, as nobody sees it */
    bool bDue = false;

    /** Where each node is relative to its parent, after the last step but one and after the last */
    TArray<FTransform> Last;
    TArray<FTransform> Now;

    /** How many steps of time lie between Last and Now, and how many passed since Now was worked out */
    int32 StepsBetween = 1;
    int32 StepsPassed = 0;

    /** True when the picture shows Now, and nothing moves */
    bool bShown = false;

    /** For a world that does not play: what the pose was made from */
    FString Key;
};
