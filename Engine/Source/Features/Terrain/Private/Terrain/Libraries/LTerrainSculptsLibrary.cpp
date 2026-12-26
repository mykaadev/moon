#include "Terrain/Libraries/LTerrainSculptsLibrary.h"

#include "Core/Binary/Libraries/LBinaryLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"

/** The first number of a sculpt's file, the version of what follows, and the last version without paint */
static constexpr uint32 SculptMark = 0x54434C53;
static constexpr int32 SculptVersion = 2;
static constexpr int32 UnpaintedVersion = 1;

/** The most samples a file can have along a side */
static constexpr int32 MostSamples = 32769;

/** How the offsets of a tile are written: heights alone, or all three directions */
static constexpr uint8 HeightTile = 0;
static constexpr uint8 WholeTile = 1;

TArray<FVector> LTerrainSculptsLibrary::Read(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect)
{
    TArray<FVector> Offsets;
    Offsets.Reserve(Rect.Columns * Rect.Rows);
    for (int32 Row = 0; Row < Rect.Rows; ++Row)
    {
        for (int32 Column = 0; Column < Rect.Columns; ++Column)
        {
            Offsets.Add(Sculpt.GetOffset(Rect.Column + Column, Rect.Row + Row));
        }
    }
    return Offsets;
}

void LTerrainSculptsLibrary::Write(FTerrainSculpt& Sculpt, const FTerrainRect& Rect, TArrayView<const FVector> Offsets)
{
    static constexpr int32 Side = FTerrainTile::Side;
    const int32 Across = Sculpt.GetTilesAcross();
    EachTile(Sculpt, Rect, [&Sculpt, &Rect, Offsets, Across](int32 Index)
    {
        TSharedPtr<const FTerrainTile>& Tile = Sculpt.Tiles[Index];
        const int32 FirstColumn = Index % Across * Side;
        const int32 FirstRow = Index / Across * Side;
        TArray<FVector> Moved;
        if (Tile.IsValid())
        {
            Moved = Tile->Offsets;
        }
        else
        {
            Moved.SetNum(Side * Side);
        }
        bool bChanged = false;
        for (int32 Row = LMathLibrary::Max(FirstRow, Rect.Row); Row < LMathLibrary::Min(FirstRow + Side, Rect.Row + Rect.Rows); ++Row)
        {
            for (int32 Column = LMathLibrary::Max(FirstColumn, Rect.Column);
                Column < LMathLibrary::Min(FirstColumn + Side, Rect.Column + Rect.Columns); ++Column)
            {
                const FVector& Offset = Offsets[(Row - Rect.Row) * Rect.Columns + Column - Rect.Column];
                FVector& Old = Moved[(Row - FirstRow) * Side + Column - FirstColumn];
                bChanged = bChanged || Old != Offset;
                Old = Offset;
            }
        }
        if (bChanged)
        {
            Tile = MakeTile(MoveTemp(Moved));
        }
    });
}

void LTerrainSculptsLibrary::SetTile(FTerrainSculpt& Sculpt, int32 Index, TArray<FVector> Offsets)
{
    const TSharedPtr<const FTerrainTile> Made = MakeTile(MoveTemp(Offsets));
    TSharedPtr<const FTerrainTile>& Tile = Sculpt.Tiles[Index];
    if (!Made.IsValid() || !Tile.IsValid() || Tile->Key != Made->Key)
    {
        Tile = Made;
    }
}

TSharedPtr<const FTerrainTile> LTerrainSculptsLibrary::MakeTile(TArray<FVector> Offsets)
{
    float ReachSquared = 0.0f;
    bool bAny = false;
    for (const FVector& Offset : Offsets)
    {
        ReachSquared = LMathLibrary::Max(ReachSquared, Offset.X * Offset.X + Offset.Y * Offset.Y);
        bAny = bAny || Offset != FVector::Zero();
    }
    if (!bAny)
    {
        return {};
    }
    TSharedPtr<FTerrainTile> Tile = MakeShared<FTerrainTile>();
    const int32 Size = Offsets.Num() * static_cast<int32>(sizeof(FVector));
    Tile->Key = LHashLibrary::Bytes(1, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Offsets.GetData()), Size));
    Tile->Reach = LMathLibrary::Sqrt(ReachSquared);
    Tile->Offsets = MoveTemp(Offsets);
    return Tile;
}

float LTerrainSculptsLibrary::GetReach(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect)
{
    float Reach = 0.0f;
    EachTile(Sculpt, Rect, [&Sculpt, &Reach](int32 Index)
    {
        Reach = LMathLibrary::Max(Reach, Sculpt.Tiles[Index].IsValid() ? Sculpt.Tiles[Index]->Reach : 0.0f);
    });
    return Reach;
}

uint64 LTerrainSculptsLibrary::GetKey(uint64 Seed, const FTerrainSculpt& Sculpt, const FTerrainRect& Rect)
{
    uint64 Key = Seed;
    EachTile(Sculpt, Rect, [&Sculpt, &Key](int32 Index)
    {
        // The place counts too, so moving a tile over is a change
        if (Sculpt.Tiles[Index].IsValid())
        {
            Key = HashCombine(HashCombine(Key, static_cast<uint64>(Index)), Sculpt.Tiles[Index]->Key);
        }
    });
    return Key;
}

uint64 LTerrainSculptsLibrary::GetKey(const FTerrainSculpt& Sculpt)
{
    const uint64 Paint = LTerrainPaintsLibrary::GetKey(Sculpt);
    return Paint == 0 ? GetShapeKey(Sculpt) : HashCombine(GetShapeKey(Sculpt), Paint);
}

bool LTerrainSculptsLibrary::HasMoved(const FTerrainSculpt& Sculpt)
{
    return Sculpt.Tiles.ContainsByPredicate([](const TSharedPtr<const FTerrainTile>& Tile)
    {
        return Tile.IsValid();
    });
}

uint64 LTerrainSculptsLibrary::GetShapeKey(const FTerrainSculpt& Sculpt)
{
    FTerrainRect Whole;
    Whole.Columns = Sculpt.Columns;
    Whole.Rows = Sculpt.Rows;
    return GetKey(HashCombine(static_cast<uint64>(Sculpt.Columns), static_cast<uint64>(Sculpt.Rows)), Sculpt, Whole);
}

TArray<uint8> LTerrainSculptsLibrary::ToBytes(const FTerrainSculpt& Sculpt)
{
    TArray<uint8> Bytes;
    if (!Sculpt.HasGrid())
    {
        // Empty, as a new file is
        return Bytes;
    }
    LBinaryLibrary::Write(Bytes, SculptMark);
    LBinaryLibrary::Write(Bytes, SculptVersion);
    LBinaryLibrary::Write(Bytes, Sculpt.Columns);
    LBinaryLibrary::Write(Bytes, Sculpt.Rows);
    int32 Count = 0;
    for (const TSharedPtr<const FTerrainTile>& Tile : Sculpt.Tiles)
    {
        Count += Tile.IsValid() ? 1 : 0;
    }
    LBinaryLibrary::Write(Bytes, Count);
    for (int32 Index = 0; Index < Sculpt.Tiles.Num(); ++Index)
    {
        const FTerrainTile* const Tile = Sculpt.Tiles[Index].Get();
        if (Tile == nullptr)
        {
            continue;
        }
        const bool bWhole = Tile->Reach > 0.0f;
        LBinaryLibrary::Write(Bytes, Index);
        LBinaryLibrary::Write(Bytes, bWhole ? WholeTile : HeightTile);
        for (const FVector& Offset : Tile->Offsets)
        {
            if (bWhole)
            {
                LBinaryLibrary::Write(Bytes, Offset);
            }
            else
            {
                LBinaryLibrary::Write(Bytes, Offset.Z);
            }
        }
    }
    int32 Painted = 0;
    for (const TSharedPtr<const FTerrainPaintTile>& Tile : Sculpt.PaintTiles)
    {
        Painted += Tile.IsValid() ? 1 : 0;
    }
    LBinaryLibrary::Write(Bytes, Painted);
    for (int32 Index = 0; Index < Sculpt.PaintTiles.Num(); ++Index)
    {
        if (const FTerrainPaintTile* const Tile = Sculpt.PaintTiles[Index].Get())
        {
            LBinaryLibrary::Write(Bytes, Index);
            LBinaryLibrary::Write(Bytes, Tile->Surfaces);
            Bytes.Append(Tile->Weights);
        }
    }
    return Bytes;
}

/** Reads the painted tiles of a file into Sculpt; false when the data ends early or makes no sense */
static bool ReadPaint(LBinaryLibrary::FReader& Reader, FTerrainSculpt& Sculpt)
{
    static constexpr int32 Samples = FTerrainTile::Side * FTerrainTile::Side;
    int32 Count = 0;
    if (!LBinaryLibrary::Read(Reader, Count))
    {
        return false;
    }
    for (int32 Read = 0; Read < Count; ++Read)
    {
        int32 Index = 0;
        uint32 Surfaces = 0;
        if (!LBinaryLibrary::Read(Reader, Index) || !Sculpt.PaintTiles.IsValidIndex(Index) || !LBinaryLibrary::Read(Reader, Surfaces)
            || Surfaces >> LTerrainPaintsLibrary::MaxSurfaces != 0)
        {
            return false;
        }
        TArray<uint8> Weights;
        Weights.SetNum(LTerrainPaintsLibrary::MaxSurfaces * Samples);
        for (int32 Surface = 0; Surface < LTerrainPaintsLibrary::MaxSurfaces; ++Surface)
        {
            if ((Surfaces >> Surface & 1u) != 0 && !Reader.Take(&Weights[Surface * Samples], Samples))
            {
                return false;
            }
        }
        Sculpt.PaintTiles[Index] = LTerrainPaintsLibrary::MakeTile(Weights);
    }
    return true;
}

TResult<FTerrainSculpt> LTerrainSculptsLibrary::FromBytes(TArrayView<const uint8> Bytes)
{
    static constexpr FStringView Damaged = "The terrain sculpt is damaged: its data ends early or does not fit its size.";
    LBinaryLibrary::FReader Reader;
    Reader.Bytes = Bytes;
    uint32 Mark = 0;
    int32 Version = 0;
    if (!LBinaryLibrary::Read(Reader, Mark) || Mark != SculptMark || !LBinaryLibrary::Read(Reader, Version))
    {
        return MakeError("The file is not a terrain sculpt.");
    }
    if (Version != SculptVersion && Version != UnpaintedVersion)
    {
        return MakeError("The terrain sculpt has format {}, and this engine reads format {}.", Version, SculptVersion);
    }
    int32 Columns = 0;
    int32 Rows = 0;
    int32 Count = 0;
    if (!LBinaryLibrary::Read(Reader, Columns) || !LBinaryLibrary::Read(Reader, Rows) || !LBinaryLibrary::Read(Reader, Count) || Columns < 2
        || Rows < 2 || Columns > MostSamples || Rows > MostSamples)
    {
        return MakeError("{}", Damaged);
    }
    FTerrainSculpt Sculpt(Columns, Rows);
    for (int32 Read = 0; Read < Count; ++Read)
    {
        int32 Index = 0;
        uint8 Kind = HeightTile;
        if (!LBinaryLibrary::Read(Reader, Index) || !Sculpt.Tiles.IsValidIndex(Index) || !LBinaryLibrary::Read(Reader, Kind)
            || Kind > WholeTile)
        {
            return MakeError("{}", Damaged);
        }
        TArray<FVector> Offsets;
        Offsets.SetNum(FTerrainTile::Side * FTerrainTile::Side);
        for (FVector& Offset : Offsets)
        {
            if (!(Kind == WholeTile ? LBinaryLibrary::Read(Reader, Offset) : LBinaryLibrary::Read(Reader, Offset.Z))
                || !LMathLibrary::IsFinite(Offset.X + Offset.Y + Offset.Z))
            {
                return MakeError("{}", Damaged);
            }
        }
        Sculpt.Tiles[Index] = MakeTile(MoveTemp(Offsets));
    }
    if (Version != UnpaintedVersion && !ReadPaint(Reader, Sculpt))
    {
        return MakeError("{}", Damaged);
    }
    return Sculpt;
}
