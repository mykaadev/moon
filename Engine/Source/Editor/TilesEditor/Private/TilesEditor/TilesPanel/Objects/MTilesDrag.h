#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Objects/MViewDrag.h"
#include "TilesEditor/TilesPanel/Types/FTilesPanelData.h"

// Works a tool of Tiles mode for as long as the button is held: a stroke, or a box that is filled or picked at its end
class MTilesDrag final : public MViewDrag
{
public: // Functions
    /** Starts in the cell InStart of the layer InLayer. With bInErases it empties cells */
    MTilesDrag(FTilesPanelData& InData, class IEditorContext& InEditor, FEntity InLayer, FTileCell InStart, ETileTool InTool, bool bInErases);

    void Move(const FToolViewInput& Input) override;
    [[nodiscard]] bool Finish() override;
    void TakeBack() override;

private: // Functions
    /** True for what works on a box */
    [[nodiscard]] bool IsBox() const { return Tool == ETileTool::Rectangle || Tool == ETileTool::Pick; }

private: // Variables
    /** The panel's data, which shows the box and gets what is picked */
    FTilesPanelData& Data;

    /** The editor */
    class IEditorContext& Editor;

    /** The layer */
    FEntity Layer;

    /** Where it began, and where the mouse was last */
    FTileCell Start;
    FTileCell Last;

    /** The tool, and what it paints with */
    ETileTool Tool = ETileTool::Paint;
    FTileStamp Stamp;

    /** True once the stroke changed something */
    bool bStarted = false;
};
