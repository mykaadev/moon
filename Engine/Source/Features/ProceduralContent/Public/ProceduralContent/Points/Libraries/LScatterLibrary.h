#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Points/Types/PointsTypes.h"

// Scatters points over a rectangle of the ground so that they look natural: never in rows and never bunched. With a
// density, each point stays as likely as the density at it says, by its own seed
class LScatterLibrary final
{
public: // Functions
    LScatterLibrary() = delete;

    /** Points between Min and Max no nearer each other than Spacing, as many as fit: the most even look. The same
     * seed and rectangle give the same points, but two rectangles side by side do not match at their border */
    [[nodiscard]] static TArray<FProceduralPoint> PoissonDisk(
        FVector2 Min, FVector2 Max, float Spacing, uint64 Seed, const FPointDensity& Density = {});

    /** One point in each square of a grid of CellSize, moved about inside it by up to Jitter of the square, from 0 to
     * 1. The squares are fixed on the world, so any rectangle gives the same points where it overlaps another */
    [[nodiscard]] static TArray<FProceduralPoint> JitteredGrid(
        FVector2 Min, FVector2 Max, float CellSize, float Jitter, uint64 Seed, const FPointDensity& Density = {});

private: // Functions
    /** Gives Point the density at it, and true when it stays */
    [[nodiscard]] static bool ApplyDensity(FProceduralPoint& Point, const FPointDensity& Density);
};
