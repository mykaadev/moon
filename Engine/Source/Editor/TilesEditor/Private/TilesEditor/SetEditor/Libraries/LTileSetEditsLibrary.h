#pragma once

#include "Core/CoreMinimal.h"

// Changes what the chosen tiles of a set have besides their picture
class LTileSetEditsLibrary final
{
public: // Functions
    LTileSetEditsLibrary() = delete;

    /** The numbers of the chosen tiles */
    [[nodiscard]] static TArray<int32> GetChosen(const struct FTileSetEditorData& Data);

    /** What the tile numbered Number of Set has, to change; null for one that is only a picture */
    [[nodiscard]] static struct FTileInfo* FindTile(struct FTileSet& Set, int32 Number);

    /** Gives the chosen tiles the solid part of Shape, which may be nothing, and keeps their one way flag */
    static void SetSolid(FTileSetEditorData& Data, const FTileInfo& Shape);

    /** Makes the chosen tiles that are solid one way, or not */
    static void SetOneWay(FTileSetEditorData& Data, bool bOneWay);
};
