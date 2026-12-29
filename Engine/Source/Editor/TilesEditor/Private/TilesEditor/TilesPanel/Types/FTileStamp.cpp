#include "TilesEditor/TilesPanel/Types/FTileStamp.h"

/** What is left of Value after whole times of Size, from 0 on for a negative one too */
static int32 Wrap(int32 Value, int32 Size)
{
    const int32 Left = Value % Size;
    return Left < 0 ? Left + Size : Left;
}

FTileStamp::FTileStamp(int32 InWidth, int32 InHeight) : Width(InWidth), Height(InHeight)
{
    Tiles.Clear();
    Tiles.SetNum(InWidth * InHeight);
}

FTile FTileStamp::GetTile(FTileCell Cell, FTileCell Start) const
{
    const int32 Row = Height - 1 - Wrap(Cell.Y - Start.Y, Height);
    return Tiles[Row * Width + Wrap(Cell.X - Start.X, Width)];
}

FTileStamp FTileStamp::TurnedRight() const
{
    FTileStamp Turned = FTileStamp(Height, Width);
    for (int32 Row = 0; Row < Height; ++Row)
    {
        for (int32 Column = 0; Column < Width; ++Column)
        {
            Turned.Tiles[Column * Turned.Width + Height - 1 - Row] = Tiles[Row * Width + Column].TurnedRight();
        }
    }
    return Turned;
}

FTileStamp FTileStamp::Mirrored() const
{
    FTileStamp Made = FTileStamp(Width, Height);
    for (int32 Row = 0; Row < Height; ++Row)
    {
        for (int32 Column = 0; Column < Width; ++Column)
        {
            Made.Tiles[Row * Width + Width - 1 - Column] = Tiles[Row * Width + Column].Mirrored();
        }
    }
    return Made;
}
