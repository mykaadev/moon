#pragma once

#include "Core/Math/Types/FVector.h"

// A plane as unit Normal and Distance
struct FPlane final
{
public: // Functions
    /** The signed distance from the plane to Point, above 0 on the side the normal faces */
    [[nodiscard]] constexpr float GetDistance(const FVector& Point) const
    {
        return FVector::DotProduct(Normal, Point) + Distance;
    }

public: // Variables
    /** The direction the plane faces, of length 1 */
    FVector Normal;

    /** The signed distance of the origin from the plane */
    float Distance = 0.0f;
};

static_assert(sizeof(FPlane) == 16, "A plane is four floats, as shaders read it");
