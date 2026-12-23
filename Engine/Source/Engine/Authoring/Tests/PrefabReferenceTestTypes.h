#pragma once

#include "CoreMinimal.h"
#include "World/FEntityRef.h"

// A component that points at another entity of its prefab
struct FAimTestComponent final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;

    MPROPERTY(EditAnywhere)
    float Range = 10.0f;
};
