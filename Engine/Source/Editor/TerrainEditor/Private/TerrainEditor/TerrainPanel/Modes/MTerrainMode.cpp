#include "TerrainEditor/TerrainPanel/Modes/MTerrainMode.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.h"
#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Types/DebugTypes.h"

MTerrainMode::MTerrainMode(IEditorContext& InEditor, FTerrainPanelData& InData) : MEditorMode(InEditor, ModeId), Data(InData) {}

void MTerrainMode::Enter()
{
    // A button that is down since before the mode began starts no stroke
    Data.bWasHeld = true;
}

void MTerrainMode::Leave()
{
    LTerrainStrokesLibrary::End(Data, Editor);
    Data.Piece = FName();
    Data.Hover.Reset();
}

void MTerrainMode::Update()
{
    // The left button works the brush unless another tool has it
    if (Data.Section != ETerrainSection::Pieces && Editor.GetViewTool().IsEmpty())
    {
        LTerrainStrokesLibrary::SetOn(Data, Editor, true);
    }
}

bool MTerrainMode::HandleViewInput(const FToolViewInput& Input)
{
    return LTerrainStrokesLibrary::HandleInput(Data, Editor, Input);
}

void MTerrainMode::AddViewShapes(TArray<FDebugShape>& Out) const
{
    const FColor& Accent = LUILibrary::GetStyle().Colors.Accent;
    LTerrainStrokesLibrary::AddShapes(Data, Accent, Out);
    if (Data.Section == ETerrainSection::Pieces)
    {
        LTerrainPiecesLibrary::AddOutlines(Editor.GetSelection(), Accent, Out);
    }
}
