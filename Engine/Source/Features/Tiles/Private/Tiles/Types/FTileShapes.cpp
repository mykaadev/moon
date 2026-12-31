#include "Tiles/Types/FTileShapes.h"

#include "Tiles/Types/FTileCell.h"
#include "Tiles/Types/FTileSet.h"

/** The highest number of a tile that can be solid, so that a broken number needs no memory */
static constexpr int32 HighestNumber = 1 << 16;

FTileShapes::FTileShapes(const FTileSet& Set)
{
    for (const FTileInfo& Info : Set.Tiles)
    {
        const bool bSolid = Info.Solid == ETileSolid::Whole || (Info.Solid == ETileSolid::Outline && Info.Points.Num() >= 3);
        if (!bSolid || Info.Tile < 1 || Info.Tile > HighestNumber)
        {
            continue;
        }
        Places.SetNum(LMathLibrary::Max(Places.Num(), Info.Tile + 1), IndexNone);
        Places[Info.Tile] = Shapes.Num();
        for (int32 Way = 0; Way < Ways; ++Way)
        {
            FTile Tile;
            Tile.Bits = static_cast<uint32>(Info.Tile) | static_cast<uint32>(Way) << WayShift;
            Shapes.Add(Make(Info, Tile));
        }
    }
}

FTileShape FTileShapes::Make(const FTileInfo& Info, FTile Way)
{
    static constexpr int32 Units = FTileShape::Units;
    static const FVector2 WholePoints[] = {FVector2(0.0f, 0.0f), FVector2(1.0f, 0.0f), FVector2(1.0f, 1.0f), FVector2(0.0f, 1.0f)};
    const TArrayView<const FVector2> Points = Info.Solid == ETileSolid::Whole ? TArrayView<const FVector2>(WholePoints) : TArrayView<const FVector2>(Info.Points);
    TArray<FTileCell> Corners;
    for (const FVector2 Point : Points)
    {
        const FVector2 Placed = Way.ToCell(Point);
        const FTileCell Corner = FTileCell(LMathLibrary::Clamp(LMathLibrary::RoundToInt(Placed.X * Units), 0, Units),
            LMathLibrary::Clamp(LMathLibrary::RoundToInt(Placed.Y * Units), 0, Units));
        if (Corners.IsEmpty() || Corners.Last() != Corner)
        {
            Corners.Add(Corner);
        }
    }

    // What is solid lies to the left of each side, whichever way around the points go and the tile lies
    int32 Area = 0;
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        const FTileCell From = Corners[Index];
        const FTileCell To = Corners[(Index + 1) % Corners.Num()];
        Area += From.X * To.Y - To.X * From.Y;
    }
    FTileShape Shape;
    Shape.bOneWay = Info.bOneWay;
    for (int32 Index = 0; Area != 0 && Index < Corners.Num(); ++Index)
    {
        FTileCell From = Corners[Index];
        FTileCell To = Corners[(Index + 1) % Corners.Num()];
        if (Area < 0)
        {
            Swap(From, To);
        }
        if (From == To)
        {
            continue;
        }
        if (From.Y == 0 && To.Y == 0 && To.X > From.X)
        {
            Shape.Borders[FTileShape::Bottom].Add(FTileSpan(From.X, To.X));
        }
        else if (From.X == Units && To.X == Units && To.Y > From.Y)
        {
            Shape.Borders[FTileShape::Right].Add(FTileSpan(From.Y, To.Y));
        }
        else if (From.Y == Units && To.Y == Units && To.X < From.X)
        {
            Shape.Borders[FTileShape::Top].Add(FTileSpan(To.X, From.X));
        }
        else if (From.X == 0 && To.X == 0 && To.Y < From.Y)
        {
            Shape.Borders[FTileShape::Left].Add(FTileSpan(To.Y, From.Y));
        }
        else
        {
            Shape.Inner.Add(FTileSide(From.X, From.Y, To.X, To.Y));
        }
    }
    return Shape;
}
