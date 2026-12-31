#include "Water/Libraries/LFlatWaterLibrary.h"

#include "Core/Math/Libraries/LPolygonsLibrary.h"
#include "Rendering/Types/FRenderFlatWater.h"
#include "Water/Types/WaterBodies.h"

/** How often the sides of triangles are cut in two at most */
static constexpr int32 MostCuts = 7;

/** The texture coordinates of the meshes of water are in meters */
static constexpr float PerMeter = 100.0f;

/** Place along the entity's Y and Z, as a 2D scene sees it from the side */
static FVector2 ToSide(const FVector& Place)
{
    return FVector2(Place.Y, Place.Z);
}

FFlatWaterMesh LFlatWaterLibrary::MakeCut(TArrayView<const FWaterCut> Cuts, float WaveHeight)
{
    FFlatWaterMesh Mesh;
    Mesh.bCut = true;
    float Along = 0.0f;
    for (int32 Index = 0; Index < Cuts.Num(); ++Index)
    {
        const FWaterCut& Cut = Cuts[Index];
        const FVector Way = Cuts[LMathLibrary::Min(Index + 1, Cuts.Num() - 1)].Surface - Cuts[LMathLibrary::Max(Index - 1, 0)].Surface;
        const FVector Up = Cut.Surface - Cut.Bottom;
        const float Depth = Up.Length();
        const float Over = LMathLibrary::Min(WaveHeight, Depth);
        Along += Index > 0 ? (Cut.Surface - Cuts[Index - 1].Surface).Length() : 0.0f;
        for (const bool bTop : {true, false})
        {
            FFlatWaterCorner& Corner = Mesh.Corners.Emplace();
            Corner.Place = bTop ? Cut.Surface + Up.GetSafeNormal() * Over : Cut.Bottom;
            Corner.Depth = bTop ? -Over : Depth;
            Corner.Along = FVector2(-Corner.Depth, Along);
            Corner.Falls = LMathLibrary::Abs(Way.GetSafeNormal().Z);
        }
        if (Index > 0)
        {
            const int32 First = Index * 2 - 2;
            Mesh.Indices.Append({First, First + 2, First + 1, First + 1, First + 2, First + 3});
        }
    }
    return Mesh;
}

FFlatWaterMesh LFlatWaterLibrary::MakeSurface(const FWaterBody& Body, const FWaterSource& Source, float Reach, float Error)
{
    FFlatWaterMesh Mesh;
    const TArray<FMeshPiece> Pieces = Body.GetPieces(Source);
    for (int32 Piece = 0; Piece < Pieces.Num(); ++Piece)
    {
        const FMeshData Data = Body.MakePiece(Source, Piece);
        const int32 First = Mesh.Corners.Num();
        for (const FMeshVertex& Vertex : Data.Vertices)
        {
            FFlatWaterCorner& Corner = Mesh.Corners.Emplace();
            Corner.Place = Pieces[Piece].Origin + Vertex.Position;
            Corner.Along = Vertex.TextureCoordinate * PerMeter;
            Corner.Depth = LMathLibrary::Min(Body.GetShoreDistance(Source, FVector2(Corner.Place.X, Corner.Place.Y)), Reach);
            Corner.Falls = 1.0f - LMathLibrary::Abs(Vertex.Normal.Z);
        }
        for (const uint32 Index : Data.Indices)
        {
            Mesh.Indices.Add(First + static_cast<int32>(Index));
        }
    }
    for (int32 Cut = 0; Cut < MostCuts && Refine(Mesh, Body, Source, Reach, Error); ++Cut)
    {
    }
    return Mesh;
}

bool LFlatWaterLibrary::Refine(FFlatWaterMesh& Mesh, const FWaterBody& Body, const FWaterSource& Source, float Reach, float Error)
{
    // Two triangles with the same side ask once, so both cut it or neither does, and no gap opens
    TMap<uint64, int32> Middles;
    const auto FindMiddle = [&](int32 From, int32 To)
    {
        const uint64 Key = static_cast<uint64>(LMathLibrary::Min(From, To)) << 32 | static_cast<uint64>(LMathLibrary::Max(From, To));
        if (const int32* const Known = Middles.Find(Key))
        {
            return *Known;
        }
        const FFlatWaterCorner& Start = Mesh.Corners[From];
        const FFlatWaterCorner& End = Mesh.Corners[To];
        FFlatWaterCorner Middle;
        Middle.Place = (Start.Place + End.Place) * 0.5f;
        Middle.Along = (Start.Along + End.Along) * 0.5f;
        Middle.Falls = (Start.Falls + End.Falls) * 0.5f;
        Middle.Depth = LMathLibrary::Min(Body.GetShoreDistance(Source, FVector2(Middle.Place.X, Middle.Place.Y)), Reach);
        const bool bCuts = LMathLibrary::Abs(Middle.Depth - (Start.Depth + End.Depth) * 0.5f) > Error;
        const int32 Index = bCuts ? Mesh.Corners.Add(Middle) : IndexNone;
        Middles.Add(Key, Index);
        return Index;
    };
    TArray<int32> Indices;
    bool bCut = false;
    for (int32 First = 0; First + 2 < Mesh.Indices.Num(); First += 3)
    {
        // The corners in order with the middles of the sides that are cut, as a fan around the first middle
        TArray<int32> Around;
        int32 Center = IndexNone;
        for (int32 Side = 0; Side < 3; ++Side)
        {
            const int32 From = Mesh.Indices[First + Side];
            const int32 Middle = FindMiddle(From, Mesh.Indices[First + (Side + 1) % 3]);
            Around.Add(From);
            if (Middle != IndexNone)
            {
                Center = Center == IndexNone ? Around.Num() : Center;
                Around.Add(Middle);
            }
        }
        bCut = bCut || Center != IndexNone;
        const int32 Start = LMathLibrary::Max(Center, 0);
        for (int32 Next = 1; Next + 1 < Around.Num(); ++Next)
        {
            Indices.Append({Around[Start], Around[(Start + Next) % Around.Num()], Around[(Start + Next + 1) % Around.Num()]});
        }
    }
    Mesh.Indices = MoveTemp(Indices);
    return bCut;
}

bool LFlatWaterLibrary::FindSurface(TArrayView<const FWaterCut> Cuts, float Flow, FVector2 Point, FWaterSurface& Out)
{
    // In the water, what counts is the lowest surface over the point; out of it, the highest one below
    bool bInside = false;
    for (int32 Index = 0; !bInside && Index + 1 < Cuts.Num(); ++Index)
    {
        const FVector2 Outline[] = {
            ToSide(Cuts[Index].Surface), ToSide(Cuts[Index + 1].Surface), ToSide(Cuts[Index + 1].Bottom), ToSide(Cuts[Index].Bottom)};
        bInside = LPolygonsLibrary::IsInside(Outline, Point);
    }
    bool bFound = false;
    float Along = 0.0f;
    float Length = 0.0f;
    for (int32 Index = 0; Index + 1 < Cuts.Num(); ++Index)
    {
        const FVector& From = Cuts[Index].Surface;
        const FVector& To = Cuts[Index + 1].Surface;
        Along += Length;
        Length = (To - From).Length();
        const float Width = To.Y - From.Y;
        const float Share = Width != 0.0f ? (Point.X - From.Y) / Width : -1.0f;
        const FVector Place = From + (To - From) * Share;
        const bool bOver = Place.Z >= Point.Y;
        if (Share < 0.0f || Share > 1.0f || bOver != bInside || (bFound && (Place.Z < Out.Location.Z) != bInside))
        {
            continue;
        }
        bFound = true;
        const FVector Way = (To - From).GetSafeNormal();
        const FVector Normal = FVector(0.0f, -Way.Z, Way.Y);
        Out.Location = Place;
        Out.Normal = Normal.Z < 0.0f ? -Normal : Normal;
        Out.Velocity = Way * Flow;
        Out.Along = FVector2(0.0f, Along + Length * Share);
        Out.Depth = LMathLibrary::Max(Place.Z - Point.Y, 0.0f);
    }
    return bFound;
}
