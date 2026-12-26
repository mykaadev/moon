#pragma once

#include "Animators/Data/FAnimatorTold.h"
#include "Animators/Data/FNotifyCall.h"
#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// One Animator that moves on in a step, with all that it needs, so that a worker looks nothing up and changes nothing of another one
struct FAnimatorMove final
{
    /** The entity, and its Animator */
    MEntity Entity;
    const struct FAnimatorComponent* Animator = nullptr;

    /** Where it is */
    struct FAnimatorStateComponent* State = nullptr;

    /** Where its graph is; null without one */
    struct FAnimationGraphStateComponent* Graph = nullptr;

    /** The set that it plays, and by which id */
    const struct FAnimationSet* Set = nullptr;
    FAssetId SetId;

    /** The set that it played in the last step; null for none */
    const FAnimationSet* Old = nullptr;

    /** The mesh that it moves, and the pose of that; null for a set of pictures */
    TSharedPtr<const struct FMeshData> Mesh;
    struct FAnimatorPoseComponent* Pose = nullptr;

    /** False while nothing shows its pose */
    bool bSeen = true;

    /** True when another entity hangs from one of its bones */
    bool bHeld = false;

    /** The number of the step and its place among those that move, so that they take their poses in different steps */
    uint32 Turn = 0;

    /** How many steps of time may lie between two of its poses, with those between them blended */
    int32 StepsBetween = 1;

    /** True when it plays something to show */
    bool bShows = false;

    /** What its notifies do, and what it tells, in this step */
    TArray<FNotifyCall> Calls;
    TArray<FAnimatorTold> Told;
};
