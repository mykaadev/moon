#include "Terrain/Objects/MTerrainModifiers.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Libraries/LTerrainVolumesLibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"

/** How many samples a tile has along a side, and in all */
static constexpr int32 Side = FTerrainTile::Side;
static constexpr int32 TileSamples = Side * Side;

bool MTerrainModifiers::Gather(FEntity Terrain)
{
    TArray<FModifier> Found;
    TArray<FVolume> FoundVolumes;
    Collect(Terrain, Terrain, Found, FoundVolumes);
    Found.StableSort([](const FModifier& A, const FModifier& B)
    {
        return A.Values.Order < B.Values.Order;
    });

    // What changed, went away or moved in the order marks where it was and where it is
    bool bChanged = false;
    for (int32 Index = 0; Index < LMathLibrary::Max(Found.Num(), Modifiers.Num()); ++Index)
    {
        FModifier* const New = Found.IsValidIndex(Index) ? &Found[Index] : nullptr;
        FModifier* const Old = Modifiers.IsValidIndex(Index) ? &Modifiers[Index] : nullptr;
        if (New != nullptr && Old != nullptr && New->Entity == Old->Entity && New->Space == Old->Space
            && New->Values == Old->Values && New->Spline == Old->Spline)
        {
            *New = MoveTemp(*Old);
            continue;
        }
        bChanged = true;
        if (Old != nullptr)
        {
            StaleBoxes.Add({Old->Min, Old->Max});
        }
        if (New != nullptr)
        {
            Prepare(*New);
            StaleBoxes.Add({New->Min, New->Max});
        }
    }
    Modifiers = MoveTemp(Found);
    FoundVolumes.StableSort([](const FVolume& A, const FVolume& B)
    {
        return A.Values.Order < B.Values.Order;
    });
    if (FoundVolumes != Volumes)
    {
        bChanged = true;
        Volumes = MoveTemp(FoundVolumes);
        VolumeInputs = 0;
    }
    return bChanged;
}

void MTerrainModifiers::Collect(FEntity Terrain, FEntity Entity, TArray<FModifier>& Out, TArray<FVolume>& OutVolumes)
{
    for (const FEntity Child : Entity.GetChildren())
    {
        // A terrain inside another one keeps its modifiers
        if (!Child.IsActiveSelf() || Child.HasComponent<CGeneratedComponent>() || Child.HasComponent<CTerrainComponent>())
        {
            continue;
        }
        if (const CTerrainModifierComponent* const Values = Child.FindComponent<CTerrainModifierComponent>())
        {
            FModifier& Modifier = Out.Emplace();
            Modifier.Entity = Child;
            Modifier.Values = *Values;
            Modifier.Space = Child.ComputeWorldTransform().GetRelativeTo(Terrain.ComputeWorldTransform());
            if (const CSplineComponent* const Spline = Child.FindComponent<CSplineComponent>())
            {
                Modifier.Spline = *Spline;
            }
        }
        if (const CTerrainVolumeComponent* const Values = Child.FindComponent<CTerrainVolumeComponent>())
        {
            FVolume& Volume = OutVolumes.Emplace();
            Volume.Entity = Child;
            Volume.Values = *Values;
            Volume.Space = Child.ComputeWorldTransform().GetRelativeTo(Terrain.ComputeWorldTransform());
            if (const CSplineComponent* const Spline = Child.FindComponent<CSplineComponent>())
            {
                Volume.Spline = *Spline;
            }
        }
        Collect(Terrain, Child, Out, OutVolumes);
    }
}

FTerrainAreaSource MTerrainModifiers::MakeSource(FEntity Terrain, FEntity Entity)
{
    FTerrainAreaSource Source;
    Source.Space = Entity.ComputeWorldTransform().GetRelativeTo(Terrain.ComputeWorldTransform());
    if (const CSplineComponent* const Spline = Entity.FindComponent<CSplineComponent>())
    {
        Source.Spline = MSplinePath(*Spline, Source.Space);
    }
    return Source;
}

void MTerrainModifiers::Prepare(FModifier& Modifier)
{
    Modifier.Source.Space = Modifier.Space;
    Modifier.Source.Spline = MSplinePath(Modifier.Spline, Modifier.Space);
    const FTerrainArea* const Area = Modifier.Values.Area.Get();
    if (Area == nullptr || Modifier.Values.Actions.IsEmpty()
        || !Area->GetBounds(Modifier.Source, Modifier.Min, Modifier.Max))
    {
        // An empty box, which no other box meets
        Modifier.Min = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
        Modifier.Max = FVector2(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
        return;
    }

    // Paint may wander a little beyond the area
    float More = LMathLibrary::Max(Modifier.Values.Falloff, 0.0f);
    for (const TAnyOf<FTerrainAction>& Action : Modifier.Values.Actions)
    {
        if (const FTerrainPaintAction* const Paint = Action.Find<FTerrainPaintAction>())
        {
            More = LMathLibrary::Max(More, Paint->Ragged + Paint->Seam);
        }
    }
    Modifier.Min -= FVector2(More, More);
    Modifier.Max += FVector2(More, More);
}

void MTerrainModifiers::AddVolumes(FTerrainGround& Ground, float Detail, int32 Layers)
{
    const TArray<float> Inputs = {Ground.Size.X, Ground.Size.Y, static_cast<float>(Ground.Columns),
        static_cast<float>(Ground.Rows), Detail, static_cast<float>(Layers)};
    const uint64 Hash = LHashLibrary::Floats(1, Inputs) | 1;
    if (Hash != VolumeInputs)
    {
        VolumeInputs = Hash;
        TArray<FTerrainVolumePlace> Places;
        for (const FVolume& Volume : Volumes)
        {
            FTerrainVolumePlace& Place = Places.Emplace();
            Place.Values = Volume.Values;
            Place.Source.Space = Volume.Space;
            Place.Source.Spline = MSplinePath(Volume.Spline, Volume.Space);
        }
        const TSharedPtr<const FTerrainVolumeSet> New =
            LTerrainVolumesLibrary::Make(Ground, MoveTemp(Places), Detail, Layers);

        // What surrounds the openings of the old ones and of the new ones is painted anew
        for (const TSharedPtr<const FTerrainVolumeSet>& Set : {VolumeSet, New})
        {
            for (int32 Index = 0; Set.IsValid() && Index < Set->Places.Num(); ++Index)
            {
                const FTerrainVolumePlace& Place = Set->Places[Index];
                const TSharedPtr<const FTerrainVolumeSet>& Other = Set == New ? VolumeSet : New;
                const bool bSame = Other.IsValid() && Other->Places.ContainsByPredicate([&Place](const FTerrainVolumePlace& Each)
                {
                    return Each.Key == Place.Key;
                });
                if (!bSame && Place.Values.Surface > 0)
                {
                    StaleBoxes.Add(GetSeamBox(Place));
                }
            }
        }
        VolumeSet = New;
    }
    Ground.Volumes = VolumeSet;
}

MTerrainModifiers::FFlatBox MTerrainModifiers::GetSeamBox(const FTerrainVolumePlace& Place)
{
    FFlatBox Box;
    if (Place.Values.Surface <= 0 || Place.Values.Seam <= 0.0f)
    {
        Box.Min = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
        Box.Max = FVector2(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
        return Box;
    }
    const FVector2 More(Place.Values.Seam, Place.Values.Seam);
    Box.Min = FVector2(Place.Min.X, Place.Min.Y) - More;
    Box.Max = FVector2(Place.Max.X, Place.Max.Y) + More;
    return Box;
}

void MTerrainModifiers::PaintOpenings(const FTerrainVolumeSet& Set, FTerrainPatch& Patch)
{
    FVector2 Min(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector2 Max(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
    for (const FVector& Point : Patch.Points)
    {
        Min = FVector2(LMathLibrary::Min(Min.X, Point.X), LMathLibrary::Min(Min.Y, Point.Y));
        Max = FVector2(LMathLibrary::Max(Max.X, Point.X), LMathLibrary::Max(Max.Y, Point.Y));
    }
    for (const FTerrainVolumePlace& Place : Set.Places)
    {
        const FFlatBox Box = GetSeamBox(Place);
        if (Box.Min.X > Max.X || Box.Min.Y > Max.Y || Box.Max.X < Min.X || Box.Max.Y < Min.Y)
        {
            continue;
        }

        // Deep down it is far from the ground, so only its openings are near enough
        LTerrainVolumesLibrary::Measure(Place, Set.Cell, Patch.Points, Patch.Distances);
        for (int32 Index = 0; Index < Patch.Num(); ++Index)
        {
            const float Left = LMathLibrary::Clamp(1.0f - Patch.Distances[Index] / Place.Values.Seam, 0.0f, 1.0f);
            Patch.Paint(Place.Values.Surface - 1, Index, Left * Left * (3.0f - 2.0f * Left));
        }
    }
}

void MTerrainModifiers::Apply(FTerrainGround& Ground, MJobSystem* Jobs, MAssetLoader& Loader)
{
    const bool bPaints = VolumeSet.IsValid() && !VolumeSet->Surfaces.IsEmpty();
    if (Modifiers.IsEmpty() && !bPaints)
    {
        Result.Reset();
        StaleBoxes.Clear();
        Images.Clear();
        return;
    }
    ENGINE_TRACE_SCOPE("Terrain.Modifiers");

    // Wider for actions that look around, one after the other
    int32 NewMargin = 1;
    bool bImages = false;
    for (const FModifier& Modifier : Modifiers)
    {
        for (const TAnyOf<FTerrainAction>& Action : Modifier.Values.Actions)
        {
            if (const FTerrainAction* const Each = Action.Get())
            {
                NewMargin += Each->GetReach();
                const FAssetId Image = Each->GetImage();
                if (!Image.IsValid())
                {
                    continue;
                }
                const TResult<TSharedPtr<const FGrayImage>> Read = Loader.LoadHeightMap(Image);
                TSharedPtr<const FGrayImage>& Known = Images.FindOrAdd(Image);
                const TSharedPtr<const FGrayImage> Now = Read.IsOk() ? Read.GetValue() : TSharedPtr<const FGrayImage>();
                bImages = bImages || Known != Now;
                Known = Now;
            }
        }
    }
    const bool bSame = Result.IsValid() && NewMargin == Margin && !bImages && Last.Heights == Ground.Heights
        && Last.HeightRange == Ground.HeightRange && Last.Size == Ground.Size && Last.Columns == Ground.Columns
        && Last.Rows == Ground.Rows;
    if (bSame && StaleBoxes.IsEmpty() && Last.Sculpt == Ground.Sculpt)
    {
        Ground.Sculpt = Result;
        return;
    }
    Margin = NewMargin;

    // Tiles without a modifier are those of what brushes made
    const FTerrainSculpt Empty(Ground.Columns, Ground.Rows);
    const FTerrainSculpt& From = Ground.Sculpt.IsValid() ? *Ground.Sculpt : Empty;
    FTerrainRect Whole;
    Whole.Columns = Ground.Columns;
    Whole.Rows = Ground.Rows;
    Reach = LTerrainSculptsLibrary::GetReach(From, Whole);
    TArray<uint8> Stale;
    if (bSame)
    {
        Stale = FindStale(Ground, From);
    }
    else
    {
        Stale.SetNum(From.Tiles.Num(), 1);
    }
    TArray<uint8> Covered;
    Covered.SetNum(From.Tiles.Num());
    for (const FModifier& Modifier : Modifiers)
    {
        Mark(Ground, Modifier.Min, Modifier.Max, Covered);
    }
    for (int32 Index = 0; bPaints && Index < VolumeSet->Places.Num(); ++Index)
    {
        const FFlatBox Box = GetSeamBox(VolumeSet->Places[Index]);
        Mark(Ground, Box.Min, Box.Max, Covered);
    }
    FTerrainSculpt Made = bSame ? *Result : From;
    TArray<int32> Work;
    for (int32 Index = 0; Index < Stale.Num(); ++Index)
    {
        if (Stale[Index] == 0)
        {
            continue;
        }
        Made.Tiles[Index] = From.Tiles[Index];
        Made.PaintTiles[Index] = From.PaintTiles[Index];
        if (Covered[Index] != 0)
        {
            Work.Add(Index);
        }
    }
    const FJobWork Run = [this, &Ground, &From, &Made, &Work](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            MakeTile(Ground, From, Work[Index], Made);
        }
    };
    if (Jobs != nullptr && Work.Num() > 1)
    {
        Jobs->ParallelFor(Work.Num(), 4, Run);
    }
    else
    {
        Run(0, Work.Num(), 0);
    }
    TileCount += Work.Num();
    Last = Ground;
    Result = MakeShared<const FTerrainSculpt>(MoveTemp(Made));
    StaleBoxes.Clear();
    Ground.Sculpt = Result;
}

float MTerrainModifiers::SampleHeight(const FTerrainGround& Sculpted, FVector2 Point, FEntity Ignored) const
{
    // Only the tiles around the point are worked out
    const FTerrainSculpt From = Sculpted.Sculpt.IsValid() ? *Sculpted.Sculpt : FTerrainSculpt(Sculpted.Columns, Sculpted.Rows);
    FTerrainSculpt Made = From;
    const FVector2 Place = LTerrainSurfaceLibrary::ToGrid(Sculpted, Point);
    const int32 Column = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor(Place.X)), 0, Sculpted.Columns - 2);
    const int32 Row = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor(Place.Y)), 0, Sculpted.Rows - 2);
    for (int32 Y = Row / Side; Y <= (Row + 1) / Side; ++Y)
    {
        for (int32 X = Column / Side; X <= (Column + 1) / Side; ++X)
        {
            MakeTile(Sculpted, From, Y * From.GetTilesAcross() + X, Made, Ignored);
        }
    }
    FTerrainGround Ground = Sculpted;
    Ground.Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Made));
    return LTerrainSurfaceLibrary::SampleHeight(Ground, Point);
}

TArray<uint8> MTerrainModifiers::FindStale(const FTerrainGround& Ground, const FTerrainSculpt& NewBase) const
{
    TArray<uint8> Stale;
    Stale.SetNum(NewBase.Tiles.Num());
    if (Last.Sculpt != Ground.Sculpt)
    {
        // The tiles beside a changed one depend on it too, up to the margin
        const int32 Across = NewBase.GetTilesAcross();
        const int32 Down = NewBase.GetTilesDown();
        const int32 Around = (Margin + Side - 1) / Side;
        const FTerrainSculpt Empty(Ground.Columns, Ground.Rows);
        const FTerrainSculpt& Old = Last.Sculpt.IsValid() ? *Last.Sculpt : Empty;
        for (int32 Index = 0; Index < NewBase.Tiles.Num(); ++Index)
        {
            if (Old.Tiles[Index] == NewBase.Tiles[Index] && Old.PaintTiles[Index] == NewBase.PaintTiles[Index])
            {
                continue;
            }
            const int32 X = Index % Across;
            const int32 Y = Index / Across;
            for (int32 Row = LMathLibrary::Max(Y - Around, 0); Row <= LMathLibrary::Min(Y + Around, Down - 1); ++Row)
            {
                for (int32 Column = LMathLibrary::Max(X - Around, 0); Column <= LMathLibrary::Min(X + Around, Across - 1); ++Column)
                {
                    Stale[Row * Across + Column] = 1;
                }
            }
        }
    }
    for (const FFlatBox& Box : StaleBoxes)
    {
        Mark(Ground, Box.Min, Box.Max, Stale);
    }
    return Stale;
}

void MTerrainModifiers::Mark(const FTerrainGround& Ground, FVector2 Min, FVector2 Max, TArray<uint8>& Tiles) const
{
    if (Min.X > Max.X || Min.Y > Max.Y)
    {
        return;
    }

    // Columns run toward -Y. Samples moved sideways can come from farther away
    const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(Ground);
    const FVector2 More(Reach + static_cast<float>(Margin) * Cell.Y, Reach + static_cast<float>(Margin) * Cell.X);
    const FVector2 First = LTerrainSurfaceLibrary::ToGrid(Ground, FVector2(Min.X - More.X, Max.Y + More.Y));
    const FVector2 Final = LTerrainSurfaceLibrary::ToGrid(Ground, FVector2(Max.X + More.X, Min.Y - More.Y));
    const auto ToTile = [](float Sample, int32 Samples)
    {
        return static_cast<int32>(LMathLibrary::Clamp(Sample, 0.0f, static_cast<float>(Samples - 1))) / Side;
    };
    if (Final.X < 0.0f || Final.Y < 0.0f || First.X > static_cast<float>(Ground.Columns - 1)
        || First.Y > static_cast<float>(Ground.Rows - 1))
    {
        return;
    }
    const int32 Across = (Ground.Columns + Side - 1) / Side;
    for (int32 Y = ToTile(First.Y, Ground.Rows); Y <= ToTile(Final.Y, Ground.Rows); ++Y)
    {
        for (int32 X = ToTile(First.X, Ground.Columns); X <= ToTile(Final.X, Ground.Columns); ++X)
        {
            Tiles[Y * Across + X] = 1;
        }
    }
}

bool MTerrainModifiers::FadeOut(FTerrainPatch& Patch, float Falloff)
{
    bool bAny = false;
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const float Distance = Patch.Distances[Index];
        float Share = Distance <= 0.0f ? 1.0f : 0.0f;
        if (Distance > 0.0f && Distance < Falloff)
        {
            const float Left = 1.0f - Distance / Falloff;
            Share = Left * Left * (3.0f - 2.0f * Left);
        }
        Patch.Shares[Index] = Share;
        bAny = bAny || Share > 0.0f;
    }
    return bAny;
}

void MTerrainModifiers::MakeTile(
    const FTerrainGround& Ground, const FTerrainSculpt& From, int32 Index, FTerrainSculpt& Out, FEntity Ignored) const
{
    const int32 Across = From.GetTilesAcross();
    const int32 FirstColumn = Index % Across * Side;
    const int32 FirstRow = Index / Across * Side;
    FTerrainPatch Patch;
    Patch.Images = &Images;
    Patch.Rect.Column = LMathLibrary::Max(FirstColumn - Margin, 0);
    Patch.Rect.Row = LMathLibrary::Max(FirstRow - Margin, 0);
    Patch.Rect.Columns = LMathLibrary::Min(FirstColumn + Side + Margin, Ground.Columns) - Patch.Rect.Column;
    Patch.Rect.Rows = LMathLibrary::Min(FirstRow + Side + Margin, Ground.Rows) - Patch.Rect.Row;
    const int32 Count = Patch.Num();
    Patch.Points.Reserve(Count);
    FVector2 Min(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector2 Max(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
    for (int32 Each = 0; Each < Count; ++Each)
    {
        const FVector Point = LTerrainSurfaceLibrary::GetPoint(
            Ground, Patch.Rect.Column + Each % Patch.Rect.Columns, Patch.Rect.Row + Each / Patch.Rect.Columns);
        Patch.Points.Add(Point);
        Min = FVector2(LMathLibrary::Min(Min.X, Point.X), LMathLibrary::Min(Min.Y, Point.Y));
        Max = FVector2(LMathLibrary::Max(Max.X, Point.X), LMathLibrary::Max(Max.Y, Point.Y));
    }
    const TArray<FVector> Before = Patch.Points;
    Patch.Distances.SetNum(Count);
    Patch.Shares.SetNum(Count);
    Patch.Heights.SetNum(Count);
    Patch.Places.SetNum(Count);

    // What brushes painted, which modifiers paint over
    if (LTerrainPaintsLibrary::HasPaint(From))
    {
        Patch.Weights.SetNum(LTerrainPaintsLibrary::MaxSurfaces * Count);
        for (int32 Each = 0; Each < Patch.Weights.Num(); ++Each)
        {
            const int32 Sample = Each % Count;
            Patch.Weights[Each] =
                static_cast<float>(From.GetPaint(Each / Count, Patch.Rect.Column + Sample % Patch.Rect.Columns,
                    Patch.Rect.Row + Sample / Patch.Rect.Columns))
                / 255.0f;
        }
    }
    for (const FModifier& Modifier : Modifiers)
    {
        if (Modifier.Entity == Ignored || Modifier.Min.X > Max.X || Modifier.Min.Y > Max.Y || Modifier.Max.X < Min.X || Modifier.Max.Y < Min.Y)
        {
            continue;
        }
        Modifier.Values.Area.Get()->Measure(Modifier.Source, Patch);
        const bool bAny = FadeOut(Patch, Modifier.Values.Falloff);
        for (const TAnyOf<FTerrainAction>& Action : Modifier.Values.Actions)
        {
            if (Action.IsSet() && (bAny || Action.Find<FTerrainPaintAction>() != nullptr))
            {
                Action.Get()->Apply(Patch);
            }
        }
    }

    if (VolumeSet.IsValid() && !VolumeSet->Surfaces.IsEmpty())
    {
        PaintOpenings(*VolumeSet, Patch);
    }

    // The samples of the tile itself, without those around it; one that nothing moved keeps its place to the bit
    TArray<FVector> Offsets;
    Offsets.SetNum(TileSamples);
    TArray<uint8> Weights;
    Weights.SetNum(Patch.Weights.IsEmpty() ? 0 : LTerrainPaintsLibrary::MaxSurfaces * TileSamples);
    for (int32 Sample = 0; Sample < TileSamples; ++Sample)
    {
        const int32 Column = FirstColumn + Sample % Side;
        const int32 Row = FirstRow + Sample / Side;
        if (Column >= Ground.Columns || Row >= Ground.Rows)
        {
            continue;
        }
        const int32 At = (Row - Patch.Rect.Row) * Patch.Rect.Columns + Column - Patch.Rect.Column;
        Offsets[Sample] = Patch.Points[At] == Before[At]
            ? From.GetOffset(Column, Row)
            : Patch.Points[At] - LTerrainSurfaceLibrary::GetBasePoint(Ground, Column, Row);
        int32 Left = 255;
        for (int32 Surface = 0; Surface < LTerrainPaintsLibrary::MaxSurfaces && !Weights.IsEmpty(); ++Surface)
        {
            const int32 Weight =
                LMathLibrary::Min(LMathLibrary::RoundToInt(Patch.Weights[Surface * Count + At] * 255.0f), Left);
            Left -= Weight;
            Weights[Surface * TileSamples + Sample] = static_cast<uint8>(Weight);
        }
    }
    LTerrainSculptsLibrary::SetTile(Out, Index, MoveTemp(Offsets));
    LTerrainPaintsLibrary::SetTile(Out, Index, Weights);
}
