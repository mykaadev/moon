#pragma once

#include "Core/CoreMinimal.h"

// A stop on the way of a test route
struct FTestRouteStop final
{
    MPROPERTY(EditAnywhere)
    FString Place;

    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Wait = 1;
};

// What the data asset of the tests holds
struct FTestRoute final
{
    MPROPERTY(EditAnywhere)
    FString Title;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(10))
    float Speed = 1.0f;

    MPROPERTY(EditAnywhere)
    TArray<FTestRouteStop> Stops;

    MPROPERTY()
    int32 Secret = 0;
};
