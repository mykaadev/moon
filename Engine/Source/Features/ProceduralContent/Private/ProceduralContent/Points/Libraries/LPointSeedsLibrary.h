#pragma once

#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"
#include "ProceduralContent/Points/Types/PointsTypes.h"

// The random numbers that the steps take from a point's seed, one for each use, so the steps do not agree by chance
class LPointSeedsLibrary final
{
public: // Functions
    LPointSeedsLibrary() = delete;

    /** The number from 0 to 1 that the point's density must be above for it to stay */
    [[nodiscard]] static float GetStayFraction(const FProceduralPoint& Point) { return LSeedLibrary::ToFraction(LSeedLibrary::Combine(Point.Seed, 1)); }

    /** A random number of Point for Use, from 2 on */
    [[nodiscard]] static uint64 Get(const FProceduralPoint& Point, uint64 Use) { return LSeedLibrary::Combine(Point.Seed, Use); }
};
