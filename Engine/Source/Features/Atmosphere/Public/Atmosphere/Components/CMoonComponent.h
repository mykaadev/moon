#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FColor.h"

// The moon of a Sky, lit by the Sky's sun and lighting the scene at night; a scene has one
struct MSTRUCT(DisplayName("Moon"), Tooltip("The moon of a Sky. Its light comes along the entity's forward arrow, as with a Directional Light, and lights the scene while the sun is down. Its phase follows from where the sun is: opposite the sun it is full")) CMoonComponent final
{
    /** How large it is, as times the real one */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(50.0f),
        Tooltip("How large the moon looks, as times the real one, which is small on a screen. It does not change its light"))
    float Size = 2.0f;

    /** Its light on the ground when it is full and overhead, in lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("The light on the ground of a full moon overhead, in lux. The real one gives 0.3. Other phases give much less"))
    float Illuminance = 0.3f;

    /** The color of its light */
    MPROPERTY(EditAnywhere, Tooltip("The color of the moon and its light. Alpha is ignored"))
    FColor Color = FColor::FromHex(0xD6E2FF);
};
