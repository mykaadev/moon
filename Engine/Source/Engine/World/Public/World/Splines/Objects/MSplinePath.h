#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "World/Splines/Types/FSplinePlace.h"

// A spline made ready for questions: short straight pieces that follow it closely. Workers can share one
class MSplinePath final
{
public: // Functions
    /** A path without places */
    MSplinePath() = default;

    /** The path of Spline moved by Space, its pieces at most Error centimeters from the curve */
    explicit MSplinePath(
        const struct CSplineComponent& Spline, const FTransform& Space = FTransform(), float Error = 1.0f);

    /** True when it has no places, as the spline has fewer than two points */
    [[nodiscard]] bool IsEmpty() const { return Places.Num() < 2; }

    /** How long it is, in centimeters */
    [[nodiscard]] float GetLength() const { return IsEmpty() ? 0.0f : Places.Last().Along; }

    /** The place Along centimeters from the start, held between the two ends */
    [[nodiscard]] FSplinePlace GetPlace(float Along) const;

    /** The place nearest to Point */
    [[nodiscard]] FSplinePlace FindNearest(const FVector& Point) const;

    /** The same among Pieces only, as GatherPieces gives them, for many points that lie close together */
    [[nodiscard]] FSplinePlace FindNearest(const FVector& Point, TArrayView<const int32> Pieces) const;

    /** The place nearest to Point seen from above, heights left out */
    [[nodiscard]] FSplinePlace FindNearestFlat(FVector2 Point) const;

    /** The same among Pieces only, as GatherPieces gives them, for many points that lie close together */
    [[nodiscard]] FSplinePlace FindNearestFlat(FVector2 Point, TArrayView<const int32> Pieces) const;

    /** The straight pieces that, with their width, come within Reach of the box from Min to Max seen from above */
    [[nodiscard]] TArray<int32> GatherPieces(FVector2 Min, FVector2 Max, float Reach) const;

    /** The ends of its straight pieces, in order */
    [[nodiscard]] TArrayView<const FSplinePlace> GetPlaces() const { return Places; }

    /** The box around it with its width, all around */
    void GetBounds(FVector& OutMin, FVector& OutMax) const;

private: // Functions
    /** The place Share of the way along piece Piece */
    [[nodiscard]] FSplinePlace Mix(int32 Piece, float Share) const;

    /** Moves NearestSquared, Piece and Share to piece Index when that is nearer to Point */
    void Compare(const FVector& Point, bool bFlat, int32 Index, float& NearestSquared, int32& Piece, float& Share) const;

private: // Variables
    /** The ends of its straight pieces, in order */
    TArray<FSplinePlace> Places;
};
