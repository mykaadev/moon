#pragma once

#include "Core/CoreMinimal.h"

// How a place where a text stands is shown to people
struct FTextPlaceView final
{
    /** What holds the text, such as "Chest.cpp" or the name of a scene */
    FString Title;

    /** Where in it, such as "line 48" */
    FString Detail;

    /** The label of the button that goes there; empty when there is nothing to open */
    FString Button;
};
