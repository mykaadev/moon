#include "World/Splines/Objects/MSplinePath.h"

#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Types/FSplinePoint.h"

/** The most straight pieces between two points */
static constexpr int32 MostPieces = 64;

// The curve between two points: where it starts and ends, and how it leaves and arrives
struct FSplineCurve final
{
    /** Its ends */
    FVector From;
    FVector To;

    /** The ways it leaves From and arrives at To, as far as it would go straight on in the whole time */
    FVector Leave;
    FVector Arrive;

    /** The point at Time, from 0 to 1 */
    [[nodiscard]] FVector GetPoint(float Time) const
    {
        const float Squared = Time * Time;
        const float Cubed = Squared * Time;
        return From * (2.0f * Cubed - 3.0f * Squared + 1.0f) + Leave * (Cubed - 2.0f * Squared + Time)
            + To * (3.0f * Squared - 2.0f * Cubed) + Arrive * (Cubed - Squared);
    }

    /** The direction at Time, not of length 1 */
    [[nodiscard]] FVector GetDirection(float Time) const
    {
        const float Squared = Time * Time;
        return (To - From) * (6.0f * Time - 6.0f * Squared) + Leave * (3.0f * Squared - 4.0f * Time + 1.0f)
            + Arrive * (3.0f * Squared - 2.0f * Time);
    }

    /** How many straight pieces stay within Error of it */
    [[nodiscard]] int32 CountPieces(float Error) const
    {
        // It bends most at one of its ends
        const FVector Way = To - From;
        const float Start = (Way * 6.0f - Leave * 4.0f - Arrive * 2.0f).Length();
        const float End = (Way * -6.0f + Leave * 2.0f + Arrive * 4.0f).Length();
        const float Count = LMathLibrary::Ceil(LMathLibrary::Sqrt(LMathLibrary::Max(Start, End) / (8.0f * LMathLibrary::Max(Error, 0.01f))));
        return LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Min(Count, static_cast<float>(MostPieces))), 1, MostPieces);
    }
};

/** How fast a curve passes Middle on its way from Before to After, so that it neither overshoots nor makes loops */
static FVector GetSpeed(const FVector& Before, const FVector& Middle, const FVector& After)
{
    const float First = LMathLibrary::Sqrt(LMathLibrary::Max((Middle - Before).Length(), 0.01f));
    const float Second = LMathLibrary::Sqrt(LMathLibrary::Max((After - Middle).Length(), 0.01f));
    return (Middle - Before) / First - (After - Before) / (First + Second) + (After - Middle) / Second;
}

MSplinePath::MSplinePath(const CSplineComponent& Spline, const FTransform& Space, float Error)
{
    const int32 Count = Spline.Points.Num();
    if (Count < 2)
    {
        return;
    }
    TArray<FVector> Points;
    Points.Reserve(Count);
    for (const FSplinePoint& Point : Spline.Points)
    {
        Points.Add(Space.TransformPosition(Point.Location));
    }
    const FVector Scale = Space.Scale;
    const float Wider = LMathLibrary::Max(LMathLibrary::Abs(Scale.X), LMathLibrary::Abs(Scale.Y));
    const int32 Curves = Spline.bClosed && Count > 2 ? Count : Count - 1;
    const bool bClosed = Curves == Count;
    for (int32 Index = 0; Index < Curves; ++Index)
    {
        const int32 Next = (Index + 1) % Count;
        FSplineCurve Curve;
        Curve.From = Points[Index];
        Curve.To = Points[Next];
        const FVector Way = Curve.To - Curve.From;
        const float Time = LMathLibrary::Sqrt(LMathLibrary::Max(Way.Length(), 0.01f));
        const bool bBendsFrom = !Spline.Points[Index].bCorner && (bClosed || Index > 0);
        const bool bBendsTo = !Spline.Points[Next].bCorner && (bClosed || Next < Count - 1);
        Curve.Leave =
            bBendsFrom ? GetSpeed(Points[(Index + Count - 1) % Count], Curve.From, Curve.To) * Time : Way;
        Curve.Arrive = bBendsTo ? GetSpeed(Curve.From, Curve.To, Points[(Next + 1) % Count]) * Time : Way;
        const int32 Pieces = Curve.CountPieces(Error);
        for (int32 Piece = Index == 0 ? 0 : 1; Piece <= Pieces; ++Piece)
        {
            const float Share = static_cast<float>(Piece) / static_cast<float>(Pieces);
            FSplinePlace Place;
            Place.Location = Curve.GetPoint(Share);
            Place.Direction = Curve.GetDirection(Share).GetSafeNormal();
            if (Place.Direction.IsNearlyZero())
            {
                Place.Direction = Way.IsNearlyZero() ? FVector::Forward() : Way.GetSafeNormal();
            }
            const float Smooth = Share * Share * (3.0f - 2.0f * Share);
            Place.Width = LMathLibrary::Lerp(Spline.Points[Index].Width, Spline.Points[Next].Width, Smooth) * Wider;
            Place.Point = static_cast<float>(Index) + Share;
            Place.Along =
                Places.IsEmpty() ? 0.0f : Places.Last().Along + (Place.Location - Places.Last().Location).Length();
            Places.Add(Place);
        }
    }
}

FSplinePlace MSplinePath::GetPlace(float Along) const
{
    if (IsEmpty())
    {
        return FSplinePlace();
    }
    int32 First = 0;
    int32 Last = Places.Num() - 2;
    while (First < Last)
    {
        const int32 Middle = (First + Last + 1) / 2;
        if (Places[Middle].Along <= Along)
        {
            First = Middle;
        }
        else
        {
            Last = Middle - 1;
        }
    }
    const float Length = Places[First + 1].Along - Places[First].Along;
    return Mix(First, Length > 0.0f ? LMathLibrary::Clamp((Along - Places[First].Along) / Length, 0.0f, 1.0f) : 0.0f);
}

FSplinePlace MSplinePath::FindNearest(const FVector& Point) const
{
    float NearestSquared = LMathLibrary::MaxFloat;
    int32 Piece = IndexNone;
    float Share = 0.0f;
    for (int32 Index = 0; Index < Places.Num() - 1; ++Index)
    {
        Compare(Point, false, Index, NearestSquared, Piece, Share);
    }
    return Piece == IndexNone ? FSplinePlace() : Mix(Piece, Share);
}

FSplinePlace MSplinePath::FindNearest(const FVector& Point, TArrayView<const int32> Pieces) const
{
    float NearestSquared = LMathLibrary::MaxFloat;
    int32 Piece = IndexNone;
    float Share = 0.0f;
    for (const int32 Index : Pieces)
    {
        Compare(Point, false, Index, NearestSquared, Piece, Share);
    }
    return Piece == IndexNone ? FSplinePlace() : Mix(Piece, Share);
}

FSplinePlace MSplinePath::FindNearestFlat(FVector2 Point) const
{
    float NearestSquared = LMathLibrary::MaxFloat;
    int32 Piece = IndexNone;
    float Share = 0.0f;
    for (int32 Index = 0; Index < Places.Num() - 1; ++Index)
    {
        Compare(FVector(Point.X, Point.Y, 0.0f), true, Index, NearestSquared, Piece, Share);
    }
    return Piece == IndexNone ? FSplinePlace() : Mix(Piece, Share);
}

FSplinePlace MSplinePath::FindNearestFlat(FVector2 Point, TArrayView<const int32> Pieces) const
{
    float NearestSquared = LMathLibrary::MaxFloat;
    int32 Piece = IndexNone;
    float Share = 0.0f;
    for (const int32 Index : Pieces)
    {
        Compare(FVector(Point.X, Point.Y, 0.0f), true, Index, NearestSquared, Piece, Share);
    }
    return Piece == IndexNone ? FSplinePlace() : Mix(Piece, Share);
}

TArray<int32> MSplinePath::GatherPieces(FVector2 Min, FVector2 Max, float Reach) const
{
    TArray<int32> Pieces;
    for (int32 Index = 0; Index < Places.Num() - 1; ++Index)
    {
        const FSplinePlace& From = Places[Index];
        const FSplinePlace& To = Places[Index + 1];
        const float Wide = LMathLibrary::Max(From.Width, To.Width) * 0.5f + Reach;
        const bool bAcross = LMathLibrary::Min(From.Location.X, To.Location.X) - Wide <= Max.X
            && LMathLibrary::Max(From.Location.X, To.Location.X) + Wide >= Min.X;
        const bool bDown = LMathLibrary::Min(From.Location.Y, To.Location.Y) - Wide <= Max.Y
            && LMathLibrary::Max(From.Location.Y, To.Location.Y) + Wide >= Min.Y;
        if (bAcross && bDown)
        {
            Pieces.Add(Index);
        }
    }
    return Pieces;
}

void MSplinePath::GetBounds(FVector& OutMin, FVector& OutMax) const
{
    OutMin = FVector::Zero();
    OutMax = FVector::Zero();
    for (int32 Index = 0; Index < Places.Num(); ++Index)
    {
        const FVector Reach = FVector::One() * (Places[Index].Width * 0.5f);
        const FVector Low = Places[Index].Location - Reach;
        const FVector High = Places[Index].Location + Reach;
        OutMin = Index == 0 ? Low : FVector::Min(OutMin, Low);
        OutMax = Index == 0 ? High : FVector::Max(OutMax, High);
    }
}

FSplinePlace MSplinePath::Mix(int32 Piece, float Share) const
{
    const FSplinePlace& From = Places[Piece];
    const FSplinePlace& To = Places[Piece + 1];
    FSplinePlace Place;
    Place.Location = From.Location + (To.Location - From.Location) * Share;
    Place.Direction = (From.Direction + (To.Direction - From.Direction) * Share).GetSafeNormal();
    if (Place.Direction.IsNearlyZero())
    {
        Place.Direction = From.Direction;
    }
    Place.Width = LMathLibrary::Lerp(From.Width, To.Width, Share);
    Place.Along = LMathLibrary::Lerp(From.Along, To.Along, Share);
    Place.Point = LMathLibrary::Lerp(From.Point, To.Point, Share);
    return Place;
}

void MSplinePath::Compare(
    const FVector& Point, bool bFlat, int32 Index, float& NearestSquared, int32& Piece, float& Share) const
{
    FVector Way = Places[Index + 1].Location - Places[Index].Location;
    FVector ToPoint = Point - Places[Index].Location;
    if (bFlat)
    {
        Way.Z = 0.0f;
        ToPoint.Z = 0.0f;
    }
    const float WaySquared = FVector::DotProduct(Way, Way);
    const float Along =
        WaySquared > 0.0f ? LMathLibrary::Clamp(FVector::DotProduct(ToPoint, Way) / WaySquared, 0.0f, 1.0f) : 0.0f;
    const FVector Away = ToPoint - Way * Along;
    const float AwaySquared = FVector::DotProduct(Away, Away);
    if (AwaySquared < NearestSquared)
    {
        NearestSquared = AwaySquared;
        Piece = Index;
        Share = Along;
    }
}
