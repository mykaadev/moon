#pragma once

#include "Core/CoreMinimal.h"

// Draws the shapes that the chosen tiles of a set can be solid in, and whether they are one way
class WTileSolidWidget final
{
public: // Functions
    WTileSolidWidget() = delete;

    /** Draws them for the tiles numbered Chosen of Data, and changes those when one is clicked */
    static void Draw(struct FTileSetEditorData& Data, TArrayView<const int32> Chosen);

private: // Functions
    /** Draws a button with the shape of Shape; true when it was clicked */
    [[nodiscard]] static bool DrawShape(FStringView Name, const struct FTileInfo& Shape, bool bOn);
};
