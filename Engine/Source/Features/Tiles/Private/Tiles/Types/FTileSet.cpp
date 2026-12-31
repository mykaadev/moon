#include "Tiles/Types/FTileSet.h"

FVector2 FTileSet::GetTileCount(FVector2 TextureSize) const
{
    const auto Count = [](float Texture, float Tile, float Space, float Start)
    {
        return Tile >= 1.0f ? LMathLibrary::Max(LMathLibrary::Floor((Texture - Start + Space) / (Tile + Space)), 0.0f) : 0.0f;
    };
    return FVector2(Count(TextureSize.X, TileSize.X, Spacing.X, Offset.X), Count(TextureSize.Y, TileSize.Y, Spacing.Y, Offset.Y));
}

const FTileInfo* FTileSet::FindTile(int32 Number) const
{
    return Tiles.FindByPredicate([Number](const FTileInfo& Tile) { return Tile.Tile == Number; });
}
