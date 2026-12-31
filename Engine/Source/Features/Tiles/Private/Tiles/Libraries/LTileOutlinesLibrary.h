#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Types/FOutline2D.h"
#include "Tiles/Types/FTile.h"
#include "Tiles/Types/FTileCell.h"
#include "Tiles/Types/FTileShapes.h"

// The tiles of a chunk and of the eight around it, each FTileChunk::Count long, from the bottom left to the right, then up. Null for one without tiles
struct FTilesAround final
{
    /** The chunks; the one in question is in the middle */
    const FTile* Chunks[9] = {};
};

// Joins what is solid of neighboring tiles, so that a long floor is one straight side
class LTileOutlinesLibrary final
{
public: // Functions
    LTileOutlinesLibrary() = delete;

    /** The outline of what is solid in the middle of Around, which is the chunk Chunk of a layer whose cells are CellSize large. Its sides go
     * on evenly into the chunks around it. Null for nothing */
    [[nodiscard]] static TSharedPtr<const FOutline2D> Make(const FTilesAround& Around, const FTileShapes& Shapes, FTileCell Chunk, FVector2 CellSize);

public: // Variables
    /** How many cells beside a chunk its outline depends on */
    static constexpr int32 Reach = 2;

private: // Types
    /** A side before those of one line are joined, in units from the chunk's bottom left */
    struct FSide final
    {
        /** Where it starts and ends */
        FTileSide Line;

        /** True for a side of the chunk itself; false for one of those around it */
        bool bOwn = false;
    };

private: // Functions
    /** The sides of what is solid in and right around the chunk, of the tiles that are one way or of the others. Without those between two solid tiles */
    [[nodiscard]] static TArray<FSide> GatherSides(const FTilesAround& Around, const FTileShapes& Shapes, bool bOneWay);

    /** Joins the own ones of Sides that lie in one line, and adds them to Out */
    static void AddJoined(TArray<FSide>& Sides, bool bOneWay, FVector2 Start, FVector2 UnitSize, FOutline2D& Out);
};
