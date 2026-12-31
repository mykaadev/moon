#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Draws the Tiles panel: the tools, the layer that they work on, and the tiles to paint with
class WTilesPanelWidget final
{
public: // Functions
    /** The panel of InEditor over InData */
    WTilesPanelWidget(class IEditorContext& InEditor, struct FTilesPanelData& InData);

    /** Draws it */
    void Draw();

private: // Functions
    /** Draws the button that makes a layer, with what it says when there is none or none is chosen */
    void DrawNew(FStringView Text);

    /** Draws the buttons that turn and mirror the stamp, and its picture */
    void DrawStamp(const class ATextureAsset& Texture, const struct FTileSet& Set);

    /** Draws the picture of the set of Layer to choose from */
    void DrawPalette(FEntity Layer);

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The tool and the tiles */
    FTilesPanelData& Data;
};
