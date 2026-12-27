#pragma once

#include "Core/CoreMinimal.h"

// A color at a time of a gradient
struct MSTRUCT(DisplayName("Color")) FParticleGradientKey final
{
    /** When: 0 is the birth of a particle, and 1 its end */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("0 is when a particle appears, and 1 when it goes"))
    float Time = 0.0f;

    /** The color, with how much of it shows */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();
};

// Colors that blend from one into the next
struct MSTRUCT(DisplayName("Gradient")) FParticleGradient final
{
public: // Functions
    /** The color at Time, from 0 to 1; white without keys */
    [[nodiscard]] FColor Get(float Time) const;

public: // Variables
    /** The colors, by time */
    MPROPERTY(EditAnywhere)
    TArray<FParticleGradientKey> Keys;
};
