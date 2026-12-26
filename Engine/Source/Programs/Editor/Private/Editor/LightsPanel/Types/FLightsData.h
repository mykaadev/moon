#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Common/Types/FEntityEdit.h"

// What the Lights panel keeps between frames
struct FLightsData final
{
    /** The text the lights are filtered by */
    FString Search;

    /** The edit that is open while a field is held */
    TOptional<FEntityEdit> Edit;
};
