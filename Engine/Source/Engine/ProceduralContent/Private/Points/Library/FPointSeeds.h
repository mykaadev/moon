#pragma once

#include "Noise/Library/FSeed.h"
#include "Points/PointsTypes.h"

// The random numbers that the steps take from a point's seed, one for each use, so the steps do not agree by chance
class FPointSeeds final
{
public: // Functions
    FPointSeeds() = delete;

    /** The number from 0 to 1 that the point's density must be above for it to stay */
    [[nodiscard]] static float GetStayFraction(const FProceduralPoint& Point) { return FSeed::ToFraction(FSeed::Combine(Point.Seed, 1)); }

    /** A random number of Point for Use, from 2 on */
    [[nodiscard]] static uint64 Get(const FProceduralPoint& Point, uint64 Use) { return FSeed::Combine(Point.Seed, Use); }
};
