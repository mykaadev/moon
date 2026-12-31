#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTileChunk.h"

// A grid of tiles on the plane of a 2D scene, such as the ground of a level. It starts at the entity and goes on in every direction
struct MSTRUCT(DisplayName("Tile Layer"), Tooltip("A grid of tiles, such as the ground of a level. Paint it in Tiles mode")) CTileLayerComponent final
{
    /** The tiles that it is painted with */
    MPROPERTY(EditAnywhere, AssetType("TileSet"), Tooltip("The tiles that it is painted with"))
    FAssetId TileSet;

    /** The size of a cell, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How large a tile is in the scene"))
    FVector2 TileSize = FVector2(100.0f, 100.0f);

    /** Multiplies the colors of the tiles */
    MPROPERTY(EditAnywhere)
    FColor Tint = FColor::White();

    /** True when the lights of a 2D scene light it */
    MPROPERTY(EditAnywhere, Tooltip("The lights of the scene light it. Off for what shines by itself"))
    bool bLit = true;

    /** Its place among the sprites and other layers. Sprites of the same draw order are drawn on top of it */
    MPROPERTY(EditAnywhere, Tooltip("What has a higher Draw Order is drawn on top. Sprites with the same one are drawn on top of it"))
    int32 DrawOrder = -10;

    /** False to hide it. It stays solid */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    /** True when the tiles that are solid in the set stop bodies and characters */
    MPROPERTY(EditAnywhere, DisplayName("Collides"), Tooltip("Tiles that are solid in the set stop bodies and characters. Off for a background"))
    bool bCollides = true;

    /** How much its ground grips what slides on it: 0 is ice */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), EditCondition("bCollides"))
    float Friction = 0.6f;

    /** How much speed a bounce on it keeps: 0 stops dead, 1 keeps it all */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(1.0f), EditCondition("bCollides"))
    float Restitution = 0.0f;

    /** The chunks with a tile in them, from the lowest row up, each row from the left. LTileLayersLibrary reads and changes them */
    MPROPERTY()
    TArray<FTileChunk> Chunks;

    /** The size of a cell in centimeters, which is never nothing */
    [[nodiscard]] FVector2 GetCellSize() const { return FVector2(LMathLibrary::Max(TileSize.X, 1.0f), LMathLibrary::Max(TileSize.Y, 1.0f)); }
};
