#pragma once

#include "Core/CoreMinimal.h"

// An asset of a game, as the plan of its chunks sees it
struct FChunkNode final
{
    /** The assets that it uses, by their places in the list */
    TArray<int32> Uses;

    /** The chunk that takes it by name or by its folder, or IndexNone */
    int32 Chunk = IndexNone;

    /** True when the project file or the code of the game names it, so that it is always there */
    bool bAlways = false;
};

// Says which asset goes into which chunk
class LChunkPlanLibrary final
{
public: // Functions
    LChunkPlanLibrary() = delete;

    /** The chunk of each of Nodes, or IndexNone for the base game. What only one chunk uses goes along with it; what several use, or
     * the base game too, stays in the base game */
    [[nodiscard]] static TArray<int32> Make(const TArray<FChunkNode>& Nodes);

private: // Functions
    /** Gives Owners, from Start on, everything that is used and that Owner may have */
    static void Spread(const TArray<FChunkNode>& Nodes, int32 Start, int32 Owner, TArray<int32>& Owners);
};
