#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FColor.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Math/Types/FVector2.h"

// How each value type is tweened: the point Alpha of the way from From to To
class LTweenValuesLibrary final
{
public: // Functions
    LTweenValuesLibrary() = delete;

    /** A number Alpha of the way */
    [[nodiscard]] static float Lerp(float From, float To, float Alpha) { return From + (To - From) * Alpha; }

    /** A 2D point Alpha of the way */
    [[nodiscard]] static FVector2 Lerp(FVector2 From, FVector2 To, float Alpha) { return From + (To - From) * Alpha; }

    /** A 3D point Alpha of the way */
    [[nodiscard]] static FVector Lerp(const FVector& From, const FVector& To, float Alpha) { return From + (To - From) * Alpha; }

    /** A color Alpha of the way, each channel kept from 0 to 255 */
    [[nodiscard]] static FColor Lerp(FColor From, FColor To, float Alpha) { return FColor::Lerp(From, To, LMathLibrary::Clamp(Alpha, 0.0f, 1.0f)); }
};
