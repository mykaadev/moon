#pragma once

#include "Core/CoreMinimal.h"

// The picture of a tile set with its grid, in which a click chooses a tile and a drag a box of them
class WTilePaletteWidget final
{
public: // Functions
    WTilePaletteWidget() = delete;

    /** Draws Texture, cut as Set says, as large as it fits into Size. True when another choice was made in Data. With bShowSolids the solid
     * parts of the tiles show on them */
    static bool Draw(FStringView Id, const class ATextureAsset& Texture, const struct FTileSet& Set, FVector2 Size, struct FTilePaletteData& Data, bool bShowSolids);

    /** Draws Tile, as it lies in a layer, into the square of Side points at Corner. Set is what Texture is cut as */
    static void DrawTile(const class WUICanvasWidget& Canvas, const ATextureAsset& Texture, const FTileSet& Set, struct FTile Tile, FVector2 Corner, float Side);

private: // Functions
    /** Draws the solid part of a tile whose top left is at Corner and that is Size points large */
    static void DrawSolid(const WUICanvasWidget& Canvas, const struct FTileInfo& Tile, FVector2 Corner, FVector2 Size);
};
