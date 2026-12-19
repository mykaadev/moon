#pragma once

#include "CoreMinimal.h"
#include "Math/FCurve.h"

// A type with a curve, as a component or a data asset holds one
struct FCurveHolder final
{
    MPROPERTY(EditAnywhere)
    FCurve Falloff = FCurve::MakeLine(0.0f, 1.0f, 100.0f, 0.5f);
};
