#pragma once

#include "Core/CoreMinimal.h"
#include "Tiles/Types/FTile.h"

// The text that a chunk of tiles is saved as, which people, tools and version control can read. Its words are cells in order: "7" is tile 7,
// "0" none, "7x" tile 7 mirrored, "7y" upside down, "7t" flipped over the line from its top left to its bottom right, "7xt" both. "12*7" is
// tile 7 twelve times. The empty cells at its end are left out
class LTileTextLibrary final
{
public: // Functions
    LTileTextLibrary() = delete;

    /** The text of Cells */
    [[nodiscard]] static FString Write(TArrayView<const FTile> Cells);

    /** Fills Cells with what Text says, and the rest with none; what it cannot read counts as none */
    static void Read(FStringView Text, TArrayView<FTile> Cells);

    /** The cell numbered Place of Text */
    [[nodiscard]] static FTile ReadOne(FStringView Text, int32 Place);

private: // Functions
    /** Calls Found with each run of equal cells of Text, its tile and its length, until it says false */
    template <typename FoundType>
    static void EachRun(FStringView Text, const FoundType& Found);
};
