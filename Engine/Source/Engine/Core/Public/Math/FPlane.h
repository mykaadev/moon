#pragma once

#include "Math/FVector.h"

// A plane as a unit normal and a distance: a point lies on it when Normal · Point + Distance is 0, and on the side the
// normal faces when it is above 0. Laid out as four floats, as shaders read a plane
//
//     const FPlane Floor = FPlane(FVector::Up(), 0.0f);
//     const bool bAbove = Floor.GetDistance(Point) > 0.0f;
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
