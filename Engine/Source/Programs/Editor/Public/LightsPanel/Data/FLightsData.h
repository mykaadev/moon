#pragma once

#include "Common/Data/FEntityEdit.h"
#include "CoreMinimal.h"

// What the Lights panel keeps between frames
struct FLightsData final
{
    /** The text the lights are filtered by */
    FString Search;

    /** The edit that is open while a field is held */
    TOptional<FEntityEdit> Edit;
};
