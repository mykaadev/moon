#pragma once

#include "Core/CoreMinimal.h"

// How far a surface may stray from its full shape before a picture shows it: some pixels, as centimeters
struct FDetailView final
{
public: // Functions
    /** A view with perspective from InEye, where a pixel covers PixelSize centimeters 1 centimeter away */
    [[nodiscard]] static FDetailView Perspective(const FVector& InEye, float PixelSize, float Pixels);

    /** A view without perspective, where a pixel covers PixelSize centimeters at any distance */
    [[nodiscard]] static FDetailView Orthographic(float PixelSize, float Pixels);

    /** This view as a surface placed by Space sees it, in the surface's own centimeters */
    [[nodiscard]] FDetailView ToLocal(const FTransform& Space) const;

    /** The error it allows at the nearest point of a sphere, in centimeters */
    [[nodiscard]] float GetAllowedError(const FVector& Center, float Radius) const;

public: // Variables
    /** Where it looks from */
    FVector Eye;

    /** The error it allows at any distance, in centimeters */
    float Base = 0.0f;

    /** The error it allows on top for each centimeter of distance */
    float PerDistance = 0.0f;
};
