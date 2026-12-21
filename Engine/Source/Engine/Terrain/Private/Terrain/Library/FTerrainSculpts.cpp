#include "Terrain/Library/FTerrainSculpts.h"

#include "Binary/Library/FBinary.h"
#include "Misc/Library/FHash.h"

/** The first number of a sculpt's file, and the version of what follows */
static constexpr uint32 SculptMark = 0x54434C53;
static constexpr int32 SculptVersion = 1;

/** The most samples a file can have along a side */
static constexpr int32 MostSamples = 32769;

/** How the offsets of a tile are written: heights alone, or all three directions */
static constexpr uint8 HeightTile = 0;
static constexpr uint8 WholeTile = 1;

TArray<FVector> FTerrainSculpts::Read(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect)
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

void FTerrainSculpts::Write(FTerrainSculpt& Sculpt, const FTerrainRect& Rect, TArrayView<const FVector> Offsets)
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
        for (int32 Row = FMath::Max(FirstRow, Rect.Row); Row < FMath::Min(FirstRow + Side, Rect.Row + Rect.Rows); ++Row)
        {
            for (int32 Column = FMath::Max(FirstColumn, Rect.Column);
                Column < FMath::Min(FirstColumn + Side, Rect.Column + Rect.Columns); ++Column)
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

TSharedPtr<const FTerrainTile> FTerrainSculpts::MakeTile(TArray<FVector> Offsets)
{
    float ReachSquared = 0.0f;
    bool bAny = false;
    for (const FVector& Offset : Offsets)
    {
        ReachSquared = FMath::Max(ReachSquared, Offset.X * Offset.X + Offset.Y * Offset.Y);
        bAny = bAny || Offset != FVector::Zero();
    }
    if (!bAny)
    {
        return {};
    }
    TSharedPtr<FTerrainTile> Tile = MakeShared<FTerrainTile>();
    const int32 Size = Offsets.Num() * static_cast<int32>(sizeof(FVector));
    Tile->Key = FHash::Bytes(1, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Offsets.GetData()), Size));
    Tile->Reach = FMath::Sqrt(ReachSquared);
    Tile->Offsets = MoveTemp(Offsets);
    return Tile;
}

float FTerrainSculpts::GetReach(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect)
{
    float Reach = 0.0f;
    EachTile(Sculpt, Rect, [&Sculpt, &Reach](int32 Index)
    {
        Reach = FMath::Max(Reach, Sculpt.Tiles[Index].IsValid() ? Sculpt.Tiles[Index]->Reach : 0.0f);
    });
    return Reach;
}

uint64 FTerrainSculpts::GetKey(uint64 Seed, const FTerrainSculpt& Sculpt, const FTerrainRect& Rect)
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

uint64 FTerrainSculpts::GetKey(const FTerrainSculpt& Sculpt)
{
    FTerrainRect Whole;
    Whole.Columns = Sculpt.Columns;
    Whole.Rows = Sculpt.Rows;
    return GetKey(HashCombine(static_cast<uint64>(Sculpt.Columns), static_cast<uint64>(Sculpt.Rows)), Sculpt, Whole);
}

TArray<uint8> FTerrainSculpts::ToBytes(const FTerrainSculpt& Sculpt)
{
    TArray<uint8> Bytes;
    if (!Sculpt.HasGrid())
    {
        // Empty, as a new file is
        return Bytes;
    }
    FBinary::Write(Bytes, SculptMark);
    FBinary::Write(Bytes, SculptVersion);
    FBinary::Write(Bytes, Sculpt.Columns);
    FBinary::Write(Bytes, Sculpt.Rows);
    int32 Count = 0;
    for (const TSharedPtr<const FTerrainTile>& Tile : Sculpt.Tiles)
    {
        Count += Tile.IsValid() ? 1 : 0;
    }
    FBinary::Write(Bytes, Count);
    for (int32 Index = 0; Index < Sculpt.Tiles.Num(); ++Index)
    {
        const FTerrainTile* const Tile = Sculpt.Tiles[Index].Get();
        if (Tile == nullptr)
        {
            continue;
        }
        const bool bWhole = Tile->Reach > 0.0f;
        FBinary::Write(Bytes, Index);
        FBinary::Write(Bytes, bWhole ? WholeTile : HeightTile);
        for (const FVector& Offset : Tile->Offsets)
        {
            if (bWhole)
            {
                FBinary::Write(Bytes, Offset);
            }
            else
            {
                FBinary::Write(Bytes, Offset.Z);
            }
        }
    }
    return Bytes;
}

TResult<FTerrainSculpt> FTerrainSculpts::FromBytes(TArrayView<const uint8> Bytes)
{
    static constexpr FStringView Damaged = "The terrain sculpt is damaged: its data ends early or does not fit its size.";
    FBinary::FReader Reader;
    Reader.Bytes = Bytes;
    uint32 Mark = 0;
    int32 Version = 0;
    if (!FBinary::Read(Reader, Mark) || Mark != SculptMark || !FBinary::Read(Reader, Version))
    {
        return MakeError("The file is not a terrain sculpt.");
    }
    if (Version != SculptVersion)
    {
        return MakeError("The terrain sculpt has format {}, and this engine reads format {}.", Version, SculptVersion);
    }
    int32 Columns = 0;
    int32 Rows = 0;
    int32 Count = 0;
    if (!FBinary::Read(Reader, Columns) || !FBinary::Read(Reader, Rows) || !FBinary::Read(Reader, Count) || Columns < 2
        || Rows < 2 || Columns > MostSamples || Rows > MostSamples)
    {
        return MakeError("{}", Damaged);
    }
    FTerrainSculpt Sculpt(Columns, Rows);
    for (int32 Read = 0; Read < Count; ++Read)
    {
        int32 Index = 0;
        uint8 Kind = HeightTile;
        if (!FBinary::Read(Reader, Index) || !Sculpt.Tiles.IsValidIndex(Index) || !FBinary::Read(Reader, Kind)
            || Kind > WholeTile)
        {
            return MakeError("{}", Damaged);
        }
        TArray<FVector> Offsets;
        Offsets.SetNum(FTerrainTile::Side * FTerrainTile::Side);
        for (FVector& Offset : Offsets)
        {
            if (!(Kind == WholeTile ? FBinary::Read(Reader, Offset) : FBinary::Read(Reader, Offset.Z))
                || !FMath::IsFinite(Offset.X + Offset.Y + Offset.Z))
            {
                return MakeError("{}", Damaged);
            }
        }
        Sculpt.Tiles[Index] = MakeTile(MoveTemp(Offsets));
    }
    return Sculpt;
}
