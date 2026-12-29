#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Types/FOpenAssetFile.h"
#include "Tiles/Types/FTileSet.h"
#include "TilesEditor/TilesPanel/Types/FTilePaletteData.h"

// The state of the tab of a tile set
struct FTileSetEditorData final : FOpenAssetFile
{
    /** What the file holds, with the changes that are not saved yet */
    FTileSet Set;

    /** The tiles that are chosen in the picture */
    FTilePaletteData Palette;

    /** How many tiles the picture has in a row; 0 until its texture is there */
    int32 Columns = 0;
};
