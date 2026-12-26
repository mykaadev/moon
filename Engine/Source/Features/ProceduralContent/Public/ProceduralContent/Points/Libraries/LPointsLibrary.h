#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Points/Types/PointsTypes.h"

// Steps that change a list of points after scatter, each by the points' own seeds so the result is the same each time
class LPointsLibrary final
{
public: // Functions
    LPointsLibrary() = delete;

    /** Removes the points whose density is below Min or above Max */
    static void FilterByDensity(TArray<FProceduralPoint>& Points, float Min, float Max = 1.0f);

    /** Multiplies each point's density by Density at it, then keeps each point as likely as its density */
    static void Thin(TArray<FProceduralPoint>& Points, const FPointDensity& Density);

    /** Removes points until no two overlap, each a sphere of its Extent; Order says which of two stays */
    static void Prune(TArray<FProceduralPoint>& Points, EPruneOrder Order = EPruneOrder::LargestFirst);

    /** Removes the points that overlap any of Others, such as bushes where trees already stand */
    static void Subtract(TArray<FProceduralPoint>& Points, TArrayView<const FProceduralPoint> Others);

    /** Moves, turns and sizes each point at random within Jitter; it sets Yaw and multiplies Scale and Extent */
    static void Randomize(TArray<FProceduralPoint>& Points, const FPointJitter& Jitter);

    /** Sets the Extent of every point to Extent, in centimeters */
    static void SetExtent(TArray<FProceduralPoint>& Points, float Extent);

    /** An index into Weights for Point, each picked as often as its weight against the sum, such as a model of a
     * list; IndexNone when all weights are 0 */
    [[nodiscard]] static int32 PickWeighted(const FProceduralPoint& Point, TArrayView<const float> Weights);
};
