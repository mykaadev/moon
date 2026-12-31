#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector.h"
#include "World/Types/FEntity.h"

// A square of a grid of tiles, whose tiles change as one
struct FRenderTileChunk final
{
    /** How many cells it has each way, and in all */
    static constexpr int32 Across = 32;
    static constexpr int32 Count = Across * Across;

    /** Where it is, in chunks to the right and up */
    int32 X = 0;
    int32 Y = 0;

    /** Its cells from the bottom left to the right, then up: the number of a tile from 1 on in the low 29 bits, 0 for none. The highest bit
     * mirrors it, the next puts it upside down, and the third flips it over the line from its top left to its bottom right before that */
    TSharedPtr<const TArray<uint32>> Cells;
};

// A grid of pictures of the same size, all from one texture, such as the ground of a 2D level. It is drawn as one, whatever its size
struct FRenderTiles final
{
    /** The entity that shows it */
    FEntity Entity;

    /** The chunks that have a tile, shared by every view that shows them */
    TSharedPtr<const TArray<FRenderTileChunk>> Chunks;

    /** The texture with the pictures, numbered along its rows from 1 on */
    FAssetId Texture;

    /** The size of a picture, the space between two, and where the first starts, in pixels of the texture */
    FVector2 PictureSize = FVector2(32.0f, 32.0f);
    FVector2 Spacing;
    FVector2 Offset;

    /** The bottom left of the cell 0, 0 in the world, and the ways from there to the next cell to the right and up */
    FVector Origin;
    FVector Right;
    FVector Up;

    /** Multiplies the texture */
    FColor Tint = FColor::White();

    /** True when the lights of a 2D scene light it */
    bool bLit = true;

    /** Its place among the sprites, from the back to the front: under those of the same order */
    int32 DrawOrder = 0;

    /** How thick the fog of a 2D scene before it is. The renderer writes it */
    float Fog = 0.0f;
};
