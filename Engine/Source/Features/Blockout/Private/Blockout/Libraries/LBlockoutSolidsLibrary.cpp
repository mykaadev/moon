#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"

#include "Blockout/Libraries/LBlockoutPiecesLibrary.h"
#include "Core/Math/Libraries/LPolygonsLibrary.h"

/** How far a corner may lie off its face before the face counts as bent, in centimeters */
static constexpr float FlatError = 0.02f;

/** How far apart the planes of two faces may be to count as one, and how much their directions may differ */
static constexpr float SamePlane = 0.05f;
static constexpr float SameDirection = 0.9999f;

FBlockoutSolid LBlockoutSolidsLibrary::MakePrism(const TArray<FVector2>& Outline, float Height)
{
    FBlockoutSolid Solid;
    const int32 Count = Outline.Num();
    if (Count < 3)
    {
        return Solid;
    }
    const bool bTurn = LPolygonsLibrary::GetArea(Outline) < 0.0f;
    for (const float Level : {0.0f, Height})
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FVector2 Corner = Outline[bTurn ? Count - 1 - Index : Index];
            Solid.Points.Add(FVector(Corner.X, Corner.Y, Level));
        }
    }
    FBlockoutFace Bottom;
    FBlockoutFace Top;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Bottom.Corners.Add(Count - 1 - Index);
        Top.Corners.Add(Count + Index);
    }
    Solid.Faces.Add(Top);
    Solid.Faces.Add(Bottom);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const int32 Next = (Index + 1) % Count;
        Solid.Faces.Add(FBlockoutFace({Index, Next, Count + Next, Count + Index}));
    }
    if (Height < 0.0f)
    {
        TurnInsideOut(Solid);
    }
    return Solid;
}

FVector LBlockoutSolidsLibrary::GetNormal(const FBlockoutSolid& Solid, int32 Face)
{
    // The sum over all corners, so that no single corner decides
    const TArray<int32>& Corners = Solid.Faces[Face].Corners;
    FVector Sum;
    for (int32 Index = 1; Index + 1 < Corners.Num(); ++Index)
    {
        const FVector& Start = Solid.Points[Corners[0]];
        Sum = Sum + FVector::CrossProduct(Solid.Points[Corners[Index]] - Start, Solid.Points[Corners[Index + 1]] - Start);
    }
    return Sum.GetSafeNormal();
}

FVector LBlockoutSolidsLibrary::GetWorldNormal(const FBlockoutSolid& Solid, int32 Face, const FTransform& Space)
{
    // Divided by the scale, but times its product, so that a scale of 0 along an axis divides nothing
    const FVector Normal = GetNormal(Solid, Face);
    const FVector Scale = Space.Scale;
    const FVector Divided(Normal.X * Scale.Y * Scale.Z, Normal.Y * Scale.X * Scale.Z, Normal.Z * Scale.X * Scale.Y);
    const float Way = Scale.X * Scale.Y * Scale.Z < 0.0f ? -1.0f : 1.0f;
    return Space.Rotation.RotateVector(Divided.GetSafeNormal() * Way);
}

FVector LBlockoutSolidsLibrary::GetCenter(const FBlockoutSolid& Solid, int32 Face)
{
    FVector Sum;
    for (const int32 Corner : Solid.Faces[Face].Corners)
    {
        Sum = Sum + Solid.Points[Corner];
    }
    return Sum / static_cast<float>(LMathLibrary::Max(Solid.Faces[Face].Corners.Num(), 1));
}

TArray<FVector2> LBlockoutSolidsLibrary::Lay(const FBlockoutSolid& Solid, int32 Face, FVector& OutX, FVector& OutY)
{
    const FVector Normal = GetNormal(Solid, Face);
    const FVector Side = LMathLibrary::Abs(Normal.Z) > 0.9f ? FVector::Right() : FVector::Up();
    OutX = FVector::CrossProduct(Side, Normal).GetSafeNormal();
    OutY = FVector::CrossProduct(Normal, OutX);
    TArray<FVector2> Flat;
    for (const int32 Corner : Solid.Faces[Face].Corners)
    {
        const FVector Point = Solid.Points[Corner];
        Flat.Add(FVector2(FVector::DotProduct(Point, OutX), FVector::DotProduct(Point, OutY)));
    }
    return Flat;
}

TArray<int32> LBlockoutSolidsLibrary::Fill(const FBlockoutSolid& Solid, int32 Face)
{
    FVector X;
    FVector Y;
    const TArray<FVector2> Flat = Lay(Solid, Face, X, Y);
    TArray<int32> Triangles;
    for (const uint32 Corner : LPolygonsLibrary::Fill(Flat))
    {
        Triangles.Add(Solid.Faces[Face].Corners[static_cast<int32>(Corner)]);
    }
    return Triangles;
}

/** Tells Visit each side of each face, with its two points in order */
template <typename VisitType>
static void EachSide(const FBlockoutFace& Face, const VisitType& Visit)
{
    for (int32 Corner = 0; Corner < Face.Corners.Num(); ++Corner)
    {
        Visit(Face.Corners[Corner], Face.Corners[(Corner + 1) % Face.Corners.Num()]);
    }
}

/** A side from A to B as one number */
static uint64 GetSideKey(int32 A, int32 B)
{
    return static_cast<uint64>(static_cast<uint32>(A)) << 32 | static_cast<uint32>(B);
}

/** The face of Solid that has each side, by GetSideKey */
static TMap<uint64, int32> GatherOwners(const FBlockoutSolid& Solid)
{
    TMap<uint64, int32> Owners;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        EachSide(Solid.Faces[Face], [&Owners, Face](int32 A, int32 B)
        {
            Owners.Add(GetSideKey(A, B), Face);
        });
    }
    return Owners;
}

/** True when the faces First and Second of Solid, which touch, are parts of one side of the mesh */
static bool IsOneSide(const FBlockoutSolid& Solid, int32 First, int32 Second)
{
    if (Solid.Faces[First].Side != Solid.Faces[Second].Side)
    {
        return false;
    }
    const FVector Normal = LBlockoutSolidsLibrary::GetNormal(Solid, First);
    const FVector Between = LBlockoutSolidsLibrary::GetCenter(Solid, Second) - LBlockoutSolidsLibrary::GetCenter(Solid, First);
    return FVector::DotProduct(LBlockoutSolidsLibrary::GetNormal(Solid, Second), Normal) > SameDirection
        && LMathLibrary::Abs(FVector::DotProduct(Between, Normal)) < SamePlane;
}

TArray<int32> LBlockoutSolidsLibrary::GatherFlat(const FBlockoutSolid& Solid, int32 Face)
{
    const TMap<uint64, int32> Owners = GatherOwners(Solid);
    TArray<int32> Found = {Face};
    for (int32 Next = 0; Next < Found.Num(); ++Next)
    {
        EachSide(Solid.Faces[Found[Next]], [&](int32 A, int32 B)
        {
            const int32* const Beside = Owners.Find(GetSideKey(B, A));
            if (Beside != nullptr && !Found.Contains(*Beside) && IsOneSide(Solid, Face, *Beside))
            {
                Found.Add(*Beside);
            }
        });
    }
    return Found;
}

int32 LBlockoutSolidsLibrary::GetFreeSide(const FBlockoutSolid& Solid)
{
    int32 Free = 0;
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        Free = LMathLibrary::Max(Free, Face.Side + 1);
    }
    return Free;
}

TArray<FBlockoutEdge> LBlockoutSolidsLibrary::GatherEdges(const FBlockoutSolid& Solid)
{
    const TMap<uint64, int32> Owners = GatherOwners(Solid);
    TArray<FBlockoutEdge> Edges;
    TSet<uint64> Known;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        EachSide(Solid.Faces[Face], [&](int32 A, int32 B)
        {
            const FBlockoutEdge Edge(A, B);
            const uint64 Key = GetSideKey(Edge.First, Edge.Second);
            if (Known.Contains(Key))
            {
                return;
            }
            Known.Add(Key);
            const int32* const Beside = Owners.Find(GetSideKey(B, A));
            if (Beside == nullptr || !IsOneSide(Solid, Face, *Beside))
            {
                Edges.Add(Edge);
            }
        });
    }
    return Edges;
}

bool LBlockoutSolidsLibrary::HasEdge(const FBlockoutSolid& Solid, const FBlockoutEdge& Edge)
{
    // The faces at the edge go along it in opposite ways
    int32 Forward = IndexNone;
    int32 Back = IndexNone;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        EachSide(Solid.Faces[Face], [&](int32 A, int32 B)
        {
            if (A == Edge.First && B == Edge.Second)
            {
                Forward = Face;
            }
            else if (A == Edge.Second && B == Edge.First)
            {
                Back = Face;
            }
        });
    }
    if (Forward == IndexNone || Back == IndexNone)
    {
        return Forward != Back;
    }
    return !IsOneSide(Solid, Forward, Back);
}

TArray<int32> LBlockoutSolidsLibrary::GatherPoints(const FBlockoutSolid& Solid, const TArray<int32>& Faces)
{
    TArray<int32> Points;
    for (const int32 Face : Faces)
    {
        for (const int32 Corner : Solid.Faces[Face].Corners)
        {
            if (!Points.Contains(Corner))
            {
                Points.Add(Corner);
            }
        }
    }
    return Points;
}

void LBlockoutSolidsLibrary::GetBounds(const FBlockoutSolid& Solid, FVector& OutMin, FVector& OutMax)
{
    OutMin = Solid.Points.IsEmpty() ? FVector() : Solid.Points[0];
    OutMax = OutMin;
    for (const FVector& Point : Solid.Points)
    {
        OutMin = FVector::Min(OutMin, Point);
        OutMax = FVector::Max(OutMax, Point);
    }
}

TOptional<FBlockoutHit> LBlockoutSolidsLibrary::Raycast(const FBlockoutSolid& Solid, const FVector& Start, const FVector& Direction)
{
    TOptional<FBlockoutHit> Best;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        const FVector Normal = GetNormal(Solid, Face);
        const float Along = FVector::DotProduct(Direction, Normal);
        if (Along >= -1.0e-6f)
        {
            continue;
        }
        const float Distance = FVector::DotProduct(Solid.Points[Solid.Faces[Face].Corners[0]] - Start, Normal) / Along;
        if (Distance < 0.0f || (Best.IsSet() && Distance >= Best->Distance))
        {
            continue;
        }
        const FVector Location = Start + Direction * Distance;
        FVector X;
        FVector Y;
        const TArray<FVector2> Flat = Lay(Solid, Face, X, Y);
        if (LPolygonsLibrary::IsInside(Flat, FVector2(FVector::DotProduct(Location, X), FVector::DotProduct(Location, Y))))
        {
            FBlockoutHit Hit;
            Hit.Face = Face;
            Hit.Distance = Distance;
            Hit.Location = Location;
            Best = Hit;
        }
    }
    return Best;
}

FBlockoutSolid LBlockoutSolidsLibrary::Transform(const FBlockoutSolid& Solid, const FTransform& Space)
{
    FBlockoutSolid Moved = Solid;
    for (FVector& Point : Moved.Points)
    {
        Point = Space.TransformPosition(Point);
    }
    if (Space.Scale.X * Space.Scale.Y * Space.Scale.Z < 0.0f)
    {
        TurnInsideOut(Moved);
    }
    return Moved;
}

FBlockoutSolid LBlockoutSolidsLibrary::InverseTransform(const FBlockoutSolid& Solid, const FTransform& Space)
{
    FBlockoutSolid Moved = Solid;
    for (FVector& Point : Moved.Points)
    {
        Point = Space.InverseTransformPosition(Point);
    }
    if (Space.Scale.X * Space.Scale.Y * Space.Scale.Z < 0.0f)
    {
        TurnInsideOut(Moved);
    }
    return Moved;
}

void LBlockoutSolidsLibrary::MovePoints(FBlockoutSolid& Solid, const TArray<int32>& Points, const FVector& Offset)
{
    for (const int32 Point : Points)
    {
        Solid.Points[Point] = Solid.Points[Point] + Offset;
    }
    Flatten(Solid);
}

void LBlockoutSolidsLibrary::ExtrudeFaces(FBlockoutSolid& Solid, const TArray<int32>& Faces, const FVector& Offset)
{
    TMap<int32, int32> Points;
    TArray<FOutlineSide> Edges;
    const int32 Side = GetFreeSide(Solid);
    const int32 Before = Solid.Faces.Num();
    Detach(Solid, Faces, Points, Edges);
    for (int32 Face = Before; Face < Solid.Faces.Num(); ++Face)
    {
        // Not one with the old sides below, however flat they lie, so that each can be pulled alone
        Solid.Faces[Face].Side = Side;
    }
    for (const auto& [Old, New] : Points)
    {
        Solid.Points[New] = Solid.Points[New] + Offset;
    }
    Flatten(Solid);
    DropPoints(Solid);
}

bool LBlockoutSolidsLibrary::InsetFaces(FBlockoutSolid& Solid, const TArray<int32>& Faces, float Width)
{
    if (Faces.IsEmpty() || Width <= 0.0f)
    {
        return false;
    }
    FBlockoutSolid Framed = Solid;
    TMap<int32, int32> Points;
    TArray<FOutlineSide> Edges;
    Detach(Framed, Faces, Points, Edges);
    const FVector Normal = GetNormal(Solid, Faces[0]);
    for (const FOutlineSide& Edge : Edges)
    {
        // Each point of the outline goes in from both of the sides that meet there
        const FOutlineSide* const Next = Edges.FindByPredicate([&Edge](const FOutlineSide& Each)
        {
            return Each.From == Edge.To;
        });
        if (Next == nullptr)
        {
            return false;
        }
        const FVector Corner = Solid.Points[Edge.To];
        const FVector In = FVector::CrossProduct(Normal, (Corner - Solid.Points[Edge.From]).GetSafeNormal());
        const FVector Out = FVector::CrossProduct(Normal, (Solid.Points[Next->To] - Corner).GetSafeNormal());
        const float Meet = 1.0f + FVector::DotProduct(In, Out);
        if (Meet < 0.01f)
        {
            return false;
        }
        Framed.Points[*Points.Find(Edge.To)] = Corner + (In + Out) * (Width / Meet);
    }

    // A frame wider than the faces would turn them or its own faces around
    for (int32 Face = 0; Face < Framed.Faces.Num(); ++Face)
    {
        if (!Faces.Contains(Face) && Face < Solid.Faces.Num())
        {
            continue;
        }
        FVector X;
        FVector Y;
        const TArray<FVector2> Flat = Lay(Framed, Face, X, Y);
        if (FVector::DotProduct(GetNormal(Framed, Face), Normal) < 0.5f || LPolygonsLibrary::CrossesItself(Flat))
        {
            return false;
        }
    }
    const int32 Sides = GetFreeSide(Solid);
    for (const int32 Face : Faces)
    {
        // The frame stays the old side, and what it surrounds is a new one
        Framed.Faces[Face].Side += Sides;
    }
    DropPoints(Framed);
    Solid = MoveTemp(Framed);
    return true;
}

void LBlockoutSolidsLibrary::DeleteFaces(FBlockoutSolid& Solid, const TArray<int32>& Faces)
{
    for (int32 Face = Solid.Faces.Num() - 1; Face >= 0; --Face)
    {
        if (Faces.Contains(Face))
        {
            Solid.Faces.RemoveAt(Face);
        }
    }
    DropPoints(Solid);
}

void LBlockoutSolidsLibrary::TurnInsideOut(FBlockoutSolid& Solid)
{
    for (FBlockoutFace& Face : Solid.Faces)
    {
        for (int32 Index = 0; Index < Face.Corners.Num() / 2; ++Index)
        {
            Swap(Face.Corners[Index], Face.Corners[Face.Corners.Num() - 1 - Index]);
        }
    }
}

void LBlockoutSolidsLibrary::Slice(FBlockoutSolid& Solid, const FVector& Point, const FVector& Normal)
{
    Solid = LBlockoutPiecesLibrary::Slice(Solid, Point, Normal);
}

TArray<FVector> LBlockoutSolidsLibrary::GetSection(const FBlockoutSolid& Solid, const FVector& Point, const FVector& Normal)
{
    TArray<FVector> Lines;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        // Along the line that the plane draws on the face, each crossing goes in or out
        const FVector Way = FVector::CrossProduct(GetNormal(Solid, Face), Normal);
        TArray<FVector> Crossings;
        EachSide(Solid.Faces[Face], [&](int32 A, int32 B)
        {
            const float From = FVector::DotProduct(Solid.Points[A] - Point, Normal);
            const float To = FVector::DotProduct(Solid.Points[B] - Point, Normal);
            if ((From > 0.0f) != (To > 0.0f))
            {
                Crossings.Add(Solid.Points[A] + (Solid.Points[B] - Solid.Points[A]) * (From / (From - To)));
            }
        });
        Crossings.Sort([&Way](const FVector& A, const FVector& B)
        {
            return FVector::DotProduct(A, Way) < FVector::DotProduct(B, Way);
        });
        for (int32 Index = 0; Index + 1 < Crossings.Num(); Index += 2)
        {
            Lines.Append({Crossings[Index], Crossings[Index + 1]});
        }
    }
    return Lines;
}

FBlockoutSolid LBlockoutSolidsLibrary::Combine(const FBlockoutSolid& First, const FBlockoutSolid& Second, EBlockoutCombine How)
{
    return LBlockoutPiecesLibrary::Combine(First, Second, How);
}

bool LBlockoutSolidsLibrary::IsClosed(const FBlockoutSolid& Solid)
{
    TMap<uint64, int32> Sides;
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        EachSide(Face, [&Sides](int32 A, int32 B)
        {
            Sides.FindOrAdd(GetSideKey(A, B)) += 1;
        });
    }
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        bool bWhole = true;
        EachSide(Face, [&Sides, &bWhole](int32 A, int32 B)
        {
            const int32* const Back = Sides.Find(GetSideKey(B, A));
            bWhole = bWhole && Back != nullptr && *Back == *Sides.Find(GetSideKey(A, B));
        });
        if (!bWhole)
        {
            return false;
        }
    }
    return !Solid.Faces.IsEmpty();
}

void LBlockoutSolidsLibrary::Flatten(FBlockoutSolid& Solid)
{
    const int32 Count = Solid.Faces.Num();
    for (int32 Face = 0; Face < Count; ++Face)
    {
        if (Solid.Faces[Face].Corners.Num() < 4)
        {
            continue;
        }
        const FVector Normal = GetNormal(Solid, Face);
        const float Offset = FVector::DotProduct(GetCenter(Solid, Face), Normal);
        const bool bBent = Solid.Faces[Face].Corners.ContainsByPredicate([&](int32 Corner)
        {
            return LMathLibrary::Abs(FVector::DotProduct(Solid.Points[Corner], Normal) - Offset) > FlatError;
        });
        if (!bBent)
        {
            continue;
        }
        const TArray<int32> Triangles = Fill(Solid, Face);
        const FAssetId Material = Solid.Faces[Face].Material;
        const int32 Side = Solid.Faces[Face].Side;
        for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
        {
            // Front triangles turn the other way than the corners of a face
            FBlockoutFace Part({Triangles[Index], Triangles[Index + 2], Triangles[Index + 1]}, Material);
            Part.Side = Side;
            if (Index == 0)
            {
                Solid.Faces[Face] = MoveTemp(Part);
            }
            else
            {
                Solid.Faces.Add(MoveTemp(Part));
            }
        }
    }
}

void LBlockoutSolidsLibrary::DropPoints(FBlockoutSolid& Solid)
{
    TArray<int32> Places;
    Places.SetNum(Solid.Points.Num(), IndexNone);
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        for (const int32 Corner : Face.Corners)
        {
            Places[Corner] = 0;
        }
    }
    TArray<FVector> Kept;
    for (int32 Point = 0; Point < Places.Num(); ++Point)
    {
        if (Places[Point] != IndexNone)
        {
            Places[Point] = Kept.Num();
            Kept.Add(Solid.Points[Point]);
        }
    }
    for (FBlockoutFace& Face : Solid.Faces)
    {
        for (int32& Corner : Face.Corners)
        {
            Corner = Places[Corner];
        }
    }
    Solid.Points = MoveTemp(Kept);
}

void LBlockoutSolidsLibrary::Detach(FBlockoutSolid& Solid, const TArray<int32>& Faces, TMap<int32, int32>& OutPoints,
    TArray<FOutlineSide>& OutEdges)
{
    TSet<uint64> Sides;
    for (const int32 Face : Faces)
    {
        EachSide(Solid.Faces[Face], [&Sides](int32 A, int32 B)
        {
            Sides.Add(GetSideKey(A, B));
        });
    }
    const TArray<int32> Points = GatherPoints(Solid, Faces);
    for (const int32 Point : Points)
    {
        const FVector Location = Solid.Points[Point];
        OutPoints.Add(Point, Solid.Points.Num());
        Solid.Points.Add(Location);
    }
    TArray<FBlockoutFace> Added;
    for (const int32 Face : Faces)
    {
        const FAssetId Material = Solid.Faces[Face].Material;
        const int32 Side = Solid.Faces[Face].Side;
        EachSide(Solid.Faces[Face], [&](int32 A, int32 B)
        {
            if (!Sides.Contains(GetSideKey(B, A)))
            {
                OutEdges.Add(FOutlineSide(A, B));
                Added.Add(FBlockoutFace({A, B, *OutPoints.Find(B), *OutPoints.Find(A)}, Material));
                Added.Last().Side = Side;
            }
        });
        for (int32& Corner : Solid.Faces[Face].Corners)
        {
            Corner = *OutPoints.Find(Corner);
        }
    }
    Solid.Faces.Append(MoveTemp(Added));
}
