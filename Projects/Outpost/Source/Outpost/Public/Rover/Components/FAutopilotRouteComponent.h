#pragma once

#include "CoreMinimal.h"

// The route that the rover's autopilot drives, lap after lap: points on the ground, in the
// order it drives them, around the entity that holds it
struct MSTRUCT(DisplayName("Autopilot Route")) FAutopilotRouteComponent final
{
    /** The points it drives through, from the entity, in centimeters */
    MPROPERTY(EditAnywhere, Units("cm"))
    TArray<FVector> Points;
};
