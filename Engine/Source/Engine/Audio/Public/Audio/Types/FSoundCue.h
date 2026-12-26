#pragma once

#include "Audio/Assets/ASoundAsset.h"
#include "Core/CoreMinimal.h"

// A sound and how loud it plays
struct FSoundCue final
{
    /** The sound */
    MPROPERTY(EditAnywhere)
    TAssetRef<ASoundAsset> Sound;

    /** How loud, from 0 (silent) to 1 (as recorded) */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Volume = 1.0f;
};
