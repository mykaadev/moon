#pragma once

#include "CoreMinimal.h"
#include "Math/FColor.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"

// How each type of value is tweened: the point Alpha of the way from From to To. Alpha goes
// below 0 and above 1 for easings that overshoot, such as OutBack; colors stay in range
class FTweenValues final
{
public: // Functions
    FTweenValues() = delete;

    /** A number Alpha of the way */
    [[nodiscard]] static float Lerp(float From, float To, float Alpha) { return From + (To - From) * Alpha; }

    /** A 2D point Alpha of the way */
    [[nodiscard]] static FVector2 Lerp(FVector2 From, FVector2 To, float Alpha) { return From + (To - From) * Alpha; }

    /** A 3D point Alpha of the way */
    [[nodiscard]] static FVector Lerp(const FVector& From, const FVector& To, float Alpha) { return From + (To - From) * Alpha; }

    /** A color Alpha of the way, each channel kept from 0 to 255 */
    [[nodiscard]] static FColor Lerp(FColor From, FColor To, float Alpha) { return FColor::Lerp(From, To, FMath::Clamp(Alpha, 0.0f, 1.0f)); }
};
