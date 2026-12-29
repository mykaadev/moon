#include "TilesEditor/TilesPanel/Modes/MTilesMode.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "TilesEditor/TilesPanel/Libraries/LTilePaintingLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Types/DebugTypes.h"

MTilesMode::MTilesMode(IEditorContext& InEditor, FTilesPanelData& InData) : MEditorMode(InEditor, ModeId), Data(InData) {}

void MTilesMode::Leave()
{
    Data.Hover.Reset();
    Data.BoxStart.Reset();
}

void MTilesMode::Update()
{
    // The left button paints unless another tool has it
    if (Editor.GetViewTool().IsEmpty() && LTilePaintingLibrary::FindLayer(Editor).IsValid())
    {
        LTilePaintingLibrary::SetOn(Editor, true);
    }
}

bool MTilesMode::HandleViewInput(const FToolViewInput& Input)
{
    return LTilePaintingLibrary::HandleInput(Data, Editor, Input);
}

void MTilesMode::AddViewShapes(TArray<FDebugShape>& Out) const
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    LTilePaintingLibrary::AddShapes(Data, Colors.Accent, Colors.Warning, Out);
}
