#pragma once

#include "Core/CoreMinimal.h"

// A picture that is bent, such as a flag: a grid of points over it, from its top left corner to the right and then down
struct FSpritePose final
{
    /** How many points it has across and down, two at least */
    int32 Columns = 0;
    int32 Rows = 0;

    /** Where each point is, in centimeters on the plane of the scene */
    TArray<FVector2> Points;

    /** How bright the picture is at each point, from 0 to 1 */
    TArray<float> Shades;
};
