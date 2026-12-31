#pragma once

#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Types/AudioTypes.h"
#include "Core/CoreMinimal.h"

// A sound and how it plays
struct FSoundCue final
{
    /** The sound */
    MPROPERTY(EditAnywhere)
    TAssetRef<ASoundAsset> Sound;

    /** How loud, from 0 (silent) to 1 (as recorded) */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Volume = 1.0f;

    /** How fast, and so how high */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.1f), ClampMax(4), Tooltip("How fast, and so how high: 1 as recorded, 2 an octave higher"))
    float Pitch = 1.0f;

    /** How much another Pitch each time may be */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0), ClampMax(0.9f), Tooltip("Plays it a little higher or lower each time, so that steps do not sound all the same: 0.1 is a tenth"))
    float Variety = 0.0f;

    /** The bus */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("The bus whose volume and effects it follows, such as Effects, Music, UI or one of your own"))
    FString Bus = "Effects";

    /** How far it carries when it has a place */
    MPROPERTY(EditAnywhere, Tooltip("How far it carries, when it sounds at a place"))
    FSoundReach Reach;

    [[nodiscard]] bool operator==(const FSoundCue& Other) const = default;
};
