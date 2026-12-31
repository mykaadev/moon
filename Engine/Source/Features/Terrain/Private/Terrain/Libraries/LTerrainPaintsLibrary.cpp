#include "Terrain/Libraries/LTerrainPaintsLibrary.h"

#include "Assets/Images/Types/FImage.h"
#include "Core/Misc/Libraries/LHashLibrary.h"

/** How many samples a tile has */
static constexpr int32 TileSamples = FTerrainTile::Side * FTerrainTile::Side;

void LTerrainPaintsLibrary::Cover(
    FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Surface, TArrayView<const float> Shares, uint64 Seed)
{
    if (Surface >= 0 && Surface < MaxSurfaces)
    {
        Blend(Sculpt, Rect, Surface, Shares, Seed);
    }
}

void LTerrainPaintsLibrary::Uncover(
    FTerrainSculpt& Sculpt, const FTerrainRect& Rect, TArrayView<const float> Shares, uint64 Seed)
{
    Blend(Sculpt, Rect, IndexNone, Shares, Seed);
}

void LTerrainPaintsLibrary::Blend(
    FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Surface, TArrayView<const float> Shares, uint64 Seed)
{
    static constexpr int32 Side = FTerrainTile::Side;
    if (Rect.IsEmpty() || !Sculpt.HasGrid())
    {
        return;
    }
    const int32 Across = Sculpt.GetTilesAcross();
    const int32 FirstRow = LMathLibrary::Max(Rect.Row, 0);
    const int32 FirstColumn = LMathLibrary::Max(Rect.Column, 0);
    const int32 EndRow = LMathLibrary::Min(Rect.Row + Rect.Rows, Sculpt.Rows);
    const int32 EndColumn = LMathLibrary::Min(Rect.Column + Rect.Columns, Sculpt.Columns);
    for (int32 TileY = FirstRow / Side; TileY * Side < EndRow; ++TileY)
    {
        for (int32 TileX = FirstColumn / Side; TileX * Side < EndColumn; ++TileX)
        {
            // Every surface's weights side by side while they change, then only those that are left
            TSharedPtr<const FTerrainPaintTile>& Tile = Sculpt.PaintTiles[TileY * Across + TileX];
            TArray<uint8> Weights;
            Weights.SetNum(MaxSurfaces * TileSamples);
            for (int32 Each = 0; Each < MaxSurfaces && Tile.IsValid(); ++Each)
            {
                for (int32 Index = 0; Index < TileSamples && (Tile->Surfaces >> Each & 1u) != 0; ++Index)
                {
                    Weights[Each * TileSamples + Index] = Tile->GetWeight(Each, Index);
                }
            }
            bool bChanged = false;
            for (int32 Row = LMathLibrary::Max(TileY * Side, FirstRow); Row < LMathLibrary::Min((TileY + 1) * Side, EndRow); ++Row)
            {
                for (int32 Column = LMathLibrary::Max(TileX * Side, FirstColumn);
                    Column < LMathLibrary::Min((TileX + 1) * Side, EndColumn); ++Column)
                {
                    const float Share =
                        LMathLibrary::Clamp(Shares[(Row - Rect.Row) * Rect.Columns + Column - Rect.Column], 0.0f, 1.0f);
                    if (Share <= 0.0f)
                    {
                        continue;
                    }
                    const int32 Index = (Row - TileY * Side) * Side + Column - TileX * Side;
                    const uint64 Place = HashCombine(Seed, static_cast<uint64>(Row) << 32 | static_cast<uint32>(Column));
                    int32 Others = 0;
                    for (int32 Each = 0; Each < MaxSurfaces; ++Each)
                    {
                        uint8& Weight = Weights[Each * TileSamples + Index];
                        if (Each == Surface || Weight == 0)
                        {
                            continue;
                        }
                        const int32 Lost = RoundByChance(static_cast<float>(Weight) * Share, Place);
                        bChanged = bChanged || Lost > 0;
                        Weight = static_cast<uint8>(static_cast<int32>(Weight) - Lost);
                        Others += Weight;
                    }
                    if (Surface != IndexNone)
                    {
                        uint8& Weight = Weights[Surface * TileSamples + Index];
                        const int32 Before = Weight;
                        const int32 Gained = RoundByChance(static_cast<float>(255 - Before) * Share, Place);
                        const int32 After = LMathLibrary::Min(Before + Gained, 255 - Others);
                        bChanged = bChanged || After != Before;
                        Weight = static_cast<uint8>(After);
                    }
                }
            }
            if (bChanged)
            {
                Tile = MakeTile(Weights);
            }
        }
    }
}

int32 LTerrainPaintsLibrary::FindSurface(const FTerrainSculpt& Sculpt, int32 Column, int32 Row)
{
    int32 Best = IndexNone;
    int32 Most = 0;
    int32 Sum = 0;
    for (int32 Surface = 0; Surface < MaxSurfaces; ++Surface)
    {
        const int32 Weight = Sculpt.GetPaint(Surface, Column, Row);
        Sum += Weight;
        if (Weight > Most)
        {
            Most = Weight;
            Best = Surface;
        }
    }
    return Sum >= 128 ? Best : IndexNone;
}

bool LTerrainPaintsLibrary::HasPaint(const FTerrainSculpt& Sculpt)
{
    return Sculpt.PaintTiles.ContainsByPredicate([](const TSharedPtr<const FTerrainPaintTile>& Tile)
    {
        return Tile.IsValid();
    });
}

uint64 LTerrainPaintsLibrary::GetKey(const FTerrainSculpt& Sculpt)
{
    uint64 Key = 0;
    for (int32 Index = 0; Index < Sculpt.PaintTiles.Num(); ++Index)
    {
        if (Sculpt.PaintTiles[Index].IsValid())
        {
            Key = HashCombine(HashCombine(Key, static_cast<uint64>(Index)), Sculpt.PaintTiles[Index]->Key);
        }
    }
    return Key;
}

FImage LTerrainPaintsLibrary::MakeImage(const FTerrainSculpt& Sculpt, const FTerrainRect& Rect, int32 Group)
{
    FImage Image;
    Image.Width = Rect.Columns;
    Image.Height = Rect.Rows;
    Image.Pixels.SetNum(Rect.Columns * Rect.Rows * 4);

    // Most of a large terrain has no paint, so only the tiles that have some are gone through
    static constexpr int32 Side = FTerrainTile::Side;
    const int32 Across = Sculpt.GetTilesAcross();
    for (int32 Index = 0; Index < Sculpt.PaintTiles.Num(); ++Index)
    {
        const FTerrainPaintTile* const Tile = Sculpt.PaintTiles[Index].Get();
        if (Tile == nullptr || (Tile->Surfaces >> (Group * 4) & 0xFu) == 0)
        {
            continue;
        }
        const int32 TileColumn = Index % Across * Side;
        const int32 TileRow = Index / Across * Side;
        const int32 LastRow = LMathLibrary::Min(TileRow + Side, Rect.Row + Rect.Rows);
        const int32 LastColumn = LMathLibrary::Min(TileColumn + Side, Rect.Column + Rect.Columns);
        for (int32 Row = LMathLibrary::Max(TileRow, Rect.Row); Row < LastRow; ++Row)
        {
            for (int32 Column = LMathLibrary::Max(TileColumn, Rect.Column); Column < LastColumn; ++Column)
            {
                const int32 Pixel = ((Row - Rect.Row) * Rect.Columns + Column - Rect.Column) * 4;
                for (int32 Channel = 0; Channel < 4; ++Channel)
                {
                    Image.Pixels[Pixel + Channel] = Tile->GetWeight(Group * 4 + Channel, (Row - TileRow) * Side + Column - TileColumn);
                }
            }
        }
    }
    return Image;
}

void LTerrainPaintsLibrary::SetTile(FTerrainSculpt& Sculpt, int32 Index, TArrayView<const uint8> Weights)
{
    const TSharedPtr<const FTerrainPaintTile> Made = MakeTile(Weights);
    TSharedPtr<const FTerrainPaintTile>& Tile = Sculpt.PaintTiles[Index];
    if (!Made.IsValid() || !Tile.IsValid() || Tile->Key != Made->Key)
    {
        Tile = Made;
    }
}

TSharedPtr<const FTerrainPaintTile> LTerrainPaintsLibrary::MakeTile(TArrayView<const uint8> Weights)
{
    const TSharedPtr<FTerrainPaintTile> Tile = MakeShared<FTerrainPaintTile>();
    for (int32 Surface = 0; (Surface + 1) * TileSamples <= Weights.Num(); ++Surface)
    {
        const TArrayView<const uint8> Own(Weights.GetData() + Surface * TileSamples, TileSamples);
        bool bAny = false;
        for (const uint8 Weight : Own)
        {
            bAny = bAny || Weight != 0;
        }
        if (bAny)
        {
            Tile->Surfaces |= 1u << static_cast<uint32>(Surface);
            for (const uint8 Weight : Own)
            {
                Tile->Weights.Add(Weight);
            }
        }
    }
    if (Tile->Surfaces == 0)
    {
        return {};
    }
    Tile->Key = LHashLibrary::Bytes(Tile->Surfaces, Tile->Weights);
    return Tile;
}

int32 LTerrainPaintsLibrary::RoundByChance(float Value, uint64 Seed)
{
    const float Whole = LMathLibrary::Floor(Value);
    const float Chance = static_cast<float>(LHashLibrary::Bytes(Seed, {}) >> 40) / static_cast<float>(1 << 24);
    return static_cast<int32>(Whole) + (Value - Whole > Chance ? 1 : 0);
}
