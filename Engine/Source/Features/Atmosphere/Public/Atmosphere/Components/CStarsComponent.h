#pragma once

#include "Core/CoreMinimal.h"

// The stars and Milky Way behind a Sky, turned by the entity's rotation; a scene has one
struct MSTRUCT(DisplayName("Stars"), Tooltip("The stars and the Milky Way behind a Sky. They come out as the sky gets dark. Rotate the entity to turn them: its up arrow points at the pole star")) CStarsComponent final
{
    /** How bright the stars are */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How bright the stars are on the screen"))
    float Brightness = 1.0f;

    /** How bright the Milky Way is */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How bright the Milky Way is on the screen. 0 for none"))
    float MilkyWay = 1.0f;
};
