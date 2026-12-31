#pragma once

#include "Assets/Meshes/Types/FDetailView.h"
#include "Core/CoreMinimal.h"

// One picture that is drawn of a world: where it looks from, and how much of the world it shows
struct FWorldView final
{
public: // Functions
    /** True when some of the ball around Middle may be on the picture, whatever the shape of the picture */
    [[nodiscard]] bool MaySee(const FVector& Middle, float Radius) const;

    /** How far Location is from the eye, in centimeters. Without perspective, how far it is from the middle of the picture */
    [[nodiscard]] float GetDistance(const FVector& Location) const;

    /** How large something of Size centimeters at Middle is, as a share of the height of the picture */
    [[nodiscard]] float GetShare(const FVector& Middle, float Size) const;

    /** What a picture of Lines lines does not show: errors of up to Pixels pixels */
    [[nodiscard]] FDetailView GetDetailView(float Pixels, float Lines) const;

    [[nodiscard]] bool operator==(const FWorldView&) const = default;

public: // Variables
    /** Where the eye is, in centimeters */
    FVector Eye;

    /** The direction it looks along, of length 1 */
    FVector Forward = FVector::Forward();

    /** How many centimeters lie between the middle and the top of the picture: so many everywhere, and so many more for each
     * centimeter away from the eye. Without perspective, only the first */
    float HalfHeight = 0.0f;
    float HalfHeightAway = 0.0f;
};
