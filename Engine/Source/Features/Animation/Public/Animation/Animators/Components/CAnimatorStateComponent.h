#pragma once

#include "Animation/Animators/Types/FAnimatorPlay.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Where an Animator is; never saved
struct CAnimatorStateComponent final
{
    /** The set that plays */
    FAssetId Set;

    /** What it shows */
    FAnimatorPlay Main;

    /** The layers that show something else */
    TArray<FAnimatorPlay> Layers;

    /** True to start the sequence again in the next step, also when it plays already */
    bool bRestart = false;
};
