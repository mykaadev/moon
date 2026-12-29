#pragma once

#include "Core/CoreMinimal.h"

// What looks wrong with the size of a mesh, and the button that puts it right
struct FAssetSizeHintView final
{
    /** The question, such as "It is 180 m long. Is that right?" */
    FString Text;

    /** What the button says */
    FString Fix;

    /** How many times larger the button makes it */
    float Factor = 1.0f;
};
