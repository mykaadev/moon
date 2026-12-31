#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// What of a tile is solid
enum class ETileSolid : uint8
{
    Nothing, // Nothing, such as grass in front of a character
    Whole,   // All of it, such as ground
    Outline, // What is inside of its Points, such as a slope
};

// What one tile of a set has besides its picture
struct MSTRUCT(DisplayName("Tile")) FTileInfo final
{
    /** Its number, counted from 1: along the first row of the texture, then the next */
    MPROPERTY(EditAnywhere, ClampMin(1), Tooltip("Which tile it is, counted from 1 along the first row of the texture, then the next"))
    int32 Tile = 1;

    /** What of it is solid */
    MPROPERTY(EditAnywhere)
    ETileSolid Solid = ETileSolid::Whole;

    /** The corners of what is solid, one after the other around it, from 0, 0 at the bottom left of the tile to 1, 1 */
    MPROPERTY(EditAnywhere, EditCondition("Solid == Outline"),
        Tooltip("The corners of what is solid, one after the other around it. 0, 0 is the bottom left of the tile and 1, 1 its top right"))
    TArray<FVector2> Points;

    /** True to stop only what comes from above in the picture, such as a platform that a character jumps up through */
    MPROPERTY(EditAnywhere, DisplayName("One Way"), EditCondition("Solid == Whole|Outline"),
        Tooltip("Stops only what comes from above in the picture, such as a platform that a character jumps up through"))
    bool bOneWay = false;
};

// A texture that is cut into equal tiles, which tile layers are painted with
struct MSTRUCT(DisplayName("Tile Set"), Tooltip("a texture that is cut into equal tiles, to paint levels of 2D scenes with")) FTileSet final
{
public: // Functions
    /** How many tiles a texture of TextureSize pixels has across and down */
    [[nodiscard]] FVector2 GetTileCount(FVector2 TextureSize) const;

    /** What the tile numbered Number has; null for one that is only a picture */
    [[nodiscard]] const FTileInfo* FindTile(int32 Number) const;

public: // Variables
    /** The texture with all tiles */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Texture;

    /** The size of each tile, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("px"))
    FVector2 TileSize = FVector2(32.0f, 32.0f);

    /** The space between two tiles, in pixels */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Units("px"), Tooltip("The space between two tiles of the texture"))
    FVector2 Spacing;

    /** Where the first tile starts, in pixels */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Units("px"), Tooltip("Where the first tile starts, from the top left of the texture"))
    FVector2 Offset;

    /** What tiles have besides their picture. One that is not here is only a picture */
    MPROPERTY(EditAnywhere, Tooltip("The tiles that are solid. One that is not here is only a picture"))
    TArray<FTileInfo> Tiles;
};
