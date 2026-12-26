#pragma once

#include "Core/CoreMinimal.h"

// What the Audio Mixer keeps between frames
struct FAudioMixerData final
{
    /** The text the list of sounds is filtered by */
    FString Search;

    /** The loudest each strip was lately, left and right, falling with time */
    TArray<FVector2> Peaks;

    /** The strip whose fader is dragged, or IndexNone */
    int32 Dragged = IndexNone;

    /** The most sounds that played at once since the last reset */
    int32 Most = 0;
};
