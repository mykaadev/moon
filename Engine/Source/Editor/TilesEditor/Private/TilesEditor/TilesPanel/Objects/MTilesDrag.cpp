#include "TilesEditor/TilesPanel/Objects/MTilesDrag.h"

#include "Authoring/Transactions/Objects/MTransactions.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "TilesEditor/TilesPanel/Libraries/LTilePaintingLibrary.h"
#include "World/Objects/MWorld.h"

MTilesDrag::MTilesDrag(FTilesPanelData& InData, IEditorContext& InEditor, FEntity InLayer, FTileCell InStart, ETileTool InTool, bool bInErases)
    : Data(InData), Editor(InEditor), Layer(InLayer), Start(InStart), Last(InStart), Tool(InTool), Stamp(bInErases ? LTilePaintingLibrary::GetEraser() : InData.Stamp)
{
    if (IsBox())
    {
        Data.BoxStart = Start;
        Data.bBoxPaints = !bInErases;
    }
}

void MTilesDrag::Move(const FToolViewInput& Input)
{
    if (!Layer.IsValid() || !Layer.HasComponent<CTileLayerComponent>())
    {
        return;
    }
    Data.Hover = LTilePaintingLibrary::FindCell(Layer, Input);
    if (!Data.Hover.IsSet() || (bStarted && *Data.Hover == Last))
    {
        return;
    }
    if (!IsBox())
    {
        if (!bStarted)
        {
            Editor.GetTransactions().Modify(Layer);
        }
        LTilePaintingLibrary::PaintLine(Layer.EditComponent<CTileLayerComponent>(), Stamp, Start, Last, *Data.Hover);
    }
    bStarted = true;
    Last = *Data.Hover;
}

bool MTilesDrag::Finish()
{
    Data.BoxStart.Reset();
    if (!Layer.IsValid() || !Layer.HasComponent<CTileLayerComponent>())
    {
        return false;
    }
    if (Tool == ETileTool::Pick)
    {
        // An empty cell gives nothing to paint with
        const FTileStamp Picked = LTilePaintingLibrary::Pick(Layer.GetComponent<CTileLayerComponent>(), Start, Last);
        if (Picked.Tiles.ContainsByPredicate([](FTile Tile) { return !Tile.IsEmpty(); }))
        {
            Data.Stamp = Picked;
            Data.Palette.bChosen = false;
            Data.Tool = Data.Tool == ETileTool::Pick || Data.Tool == ETileTool::Erase ? ETileTool::Paint : Data.Tool;
        }
        return false;
    }
    if (Tool == ETileTool::Rectangle)
    {
        Editor.GetTransactions().Modify(Layer);
        LTilePaintingLibrary::PaintBox(Layer.EditComponent<CTileLayerComponent>(), Stamp, Start, Last);
    }
    return true;
}

void MTilesDrag::TakeBack()
{
    Data.BoxStart.Reset();
}
