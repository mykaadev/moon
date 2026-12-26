#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntityId.h"

// A value that a person changed while the game played
struct FPlayChange final
{
    /** The entity's lasting id, the same in the edit world */
    FEntityId Entity;

    /** The property, such as "Light.Intensity" */
    FString Path;

    /** The value, as text that property.set takes */
    FString Value;
};

// The values changed while the game plays, kept until the next Play
struct FPlayChangesData final
{
    /** Each value once, as it was set last */
    TArray<FPlayChange> Changes;

    /** The indices in Changes of each entity's values. Both only grow, and empty together at Play */
    TMap<FEntityId, TArray<int32>> Places;

    /** The file of the scene or prefab that played */
    FString File;

    /** True while the last frame played, to see Play and Stop */
    bool bWasPlaying = false;
};
