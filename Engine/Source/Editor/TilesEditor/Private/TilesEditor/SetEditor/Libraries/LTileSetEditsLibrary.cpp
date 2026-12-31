#include "TilesEditor/SetEditor/Libraries/LTileSetEditsLibrary.h"

#include "TilesEditor/SetEditor/Types/FTileSetEditorData.h"

TArray<int32> LTileSetEditsLibrary::GetChosen(const FTileSetEditorData& Data)
{
    TArray<int32> Numbers;
    const FTileCell Min = Data.Palette.GetMin();
    const FTileCell Max = Data.Palette.GetMax();
    for (int32 Y = Min.Y; Y <= Max.Y && Data.Columns > 0; ++Y)
    {
        for (int32 X = Min.X; X <= Max.X; ++X)
        {
            Numbers.Add(Y * Data.Columns + X + 1);
        }
    }
    return Numbers;
}

FTileInfo* LTileSetEditsLibrary::FindTile(FTileSet& Set, int32 Number)
{
    return Set.Tiles.FindByPredicate([Number](const FTileInfo& Tile) { return Tile.Tile == Number; });
}

void LTileSetEditsLibrary::SetSolid(FTileSetEditorData& Data, const FTileInfo& Shape)
{
    for (const int32 Number : GetChosen(Data))
    {
        // What has nothing is only a picture, which the file does not list
        if (Shape.Solid == ETileSolid::Nothing)
        {
            Data.Set.Tiles.RemoveAll([Number](const FTileInfo& Tile) { return Tile.Tile == Number; });
            continue;
        }
        FTileInfo* Tile = FindTile(Data.Set, Number);
        if (Tile == nullptr)
        {
            Tile = &Data.Set.Tiles.Emplace();
            Tile->Tile = Number;
        }
        Tile->Solid = Shape.Solid;
        Tile->Points = Shape.Points;
    }
    Data.Set.Tiles.Sort([](const FTileInfo& Left, const FTileInfo& Right) { return Left.Tile < Right.Tile; });
    Data.bChanged = true;
}

void LTileSetEditsLibrary::SetOneWay(FTileSetEditorData& Data, bool bOneWay)
{
    for (const int32 Number : GetChosen(Data))
    {
        if (FTileInfo* const Tile = FindTile(Data.Set, Number))
        {
            Tile->bOneWay = bOneWay;
        }
    }
    Data.bChanged = true;
}
