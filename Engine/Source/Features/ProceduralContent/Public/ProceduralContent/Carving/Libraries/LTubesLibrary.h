#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Carving/Types/CarvingTypes.h"

// Walks that bore winding tubes from a seed, and the distances to them. The walk gives a list of points; what it means
// is the caller's: carve the ground below the tube, hollow voxels inside it, or lay a road along its middle
class LTubesLibrary final
{
public: // Functions
    LTubesLibrary() = delete;

    /** The tube that a walk from Start along Direction leaves, as Settings and Seed say. Steer bends it toward a
     * place, and the walk stops early where Continue says false */
    [[nodiscard]] static TArray<FTubePoint> Walk(const FVector& Start, const FVector& Direction, const FTubeSettings& Settings,
        uint64 Seed, const FTubeSteer& Steer = {}, const FTubeContinue& Continue = {});

    /** How far Point is outside Tube, in centimeters; below 0 inside it. Far beyond the end without points */
    [[nodiscard]] static float GetDistance(TArrayView<const FTubePoint> Tube, const FVector& Point);

    /** The nearest part of Tube to Point */
    [[nodiscard]] static FTubeNearest FindNearest(TArrayView<const FTubePoint> Tube, const FVector& Point);

    /** The nearest part of Tube to Point seen from above, heights left out: for rivers and canyons on the ground */
    [[nodiscard]] static FTubeNearest FindNearestFlat(TArrayView<const FTubePoint> Tube, FVector2 Point);

    /** The box around Tube with its radius */
    static void GetBounds(TArrayView<const FTubePoint> Tube, FVector& OutMin, FVector& OutMax);

private: // Functions
    /** The nearest part of Tube to Point, with heights when bFlat is false */
    [[nodiscard]] static FTubeNearest Find(TArrayView<const FTubePoint> Tube, const FVector& Point, bool bFlat);
};
