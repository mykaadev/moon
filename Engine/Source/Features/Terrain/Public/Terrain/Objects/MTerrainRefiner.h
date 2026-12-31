#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainGround.h"

// Gives a terrain more points than its heights have, along curves through them, so that the ground bends from point to
// point where straight triangles would show. It keeps its last result, and works out only the tiles that changed
class MTerrainRefiner final
{
public: // Functions
    /** Into how many parts a side between two samples of Ground is cut, so that its points lie at most Detail
     * centimeters apart: 1, 2, 4 or 8, and 1 for a Detail of 0. A ground that would get too many points gets fewer */
    [[nodiscard]] static int32 GetParts(const FTerrainGround& Ground, float Detail);

    /** Gives Ground its finer samples, moved and painted as those around them are */
    void Refine(FTerrainGround& Ground, float Detail, class MJobSystem* Jobs);

    /** How many tiles were worked out until now */
    [[nodiscard]] int32 GetTileCount() const { return TileCount; }

    /** The most samples that a side of a refined ground has */
    static constexpr int32 MostSamples = 2049;

private: // Functions
    /** Works out tile Index of Out, whose samples lie Parts to a side between those of Ground */
    void MakeTile(const FTerrainGround& Ground, int32 Index, FTerrainSculpt& Out) const;

    /** The value Share of the way from B to C, on a curve that also looks at A before them and D after them. Beside
     * flat ground and steps it stays close to them, so no ditch opens along their foot */
    [[nodiscard]] static FVector Bend(const FVector& A, const FVector& B, const FVector& C, const FVector& D, float Share);

    /** How steep the curve is at a point, from the way to it and the way from it */
    [[nodiscard]] static float GetSlope(float Before, float After);

private: // Variables
    /** The ground that the result was made from, and into how many parts its sides were cut */
    FTerrainGround Last;
    int32 Parts = 1;

    /** The finer samples; null before they are made */
    TSharedPtr<const FTerrainSculpt> Result;

    /** How many tiles were worked out until now */
    int32 TileCount = 0;
};
