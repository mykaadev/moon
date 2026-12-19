#pragma once

#include "Math/FCurve.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

// A type with a curve, as a component or a data asset holds one
struct FCurveHolder final
{
    MPROPERTY(EditAnywhere)
    FCurve Falloff = FCurve::MakeLine(0.0f, 1.0f, 100.0f, 0.5f);
};
