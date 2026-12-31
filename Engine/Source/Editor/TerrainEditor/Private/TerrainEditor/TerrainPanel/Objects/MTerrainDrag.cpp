#include "TerrainEditor/TerrainPanel/Objects/MTerrainDrag.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.h"

/** The longest frame that a stroke works for, in seconds, so a hitch digs no pit */
static constexpr float LongestFrame = 0.1f;

/** What Brush does while Shift is held: the other way, as in other editors */
static ETerrainBrush TurnAround(ETerrainBrush Brush)
{
    switch (Brush)
    {
    case ETerrainBrush::Raise:
        return ETerrainBrush::Lower;
    case ETerrainBrush::Lower:
        return ETerrainBrush::Raise;
    case ETerrainBrush::Paint:
        return ETerrainBrush::Unpaint;
    case ETerrainBrush::Unpaint:
        return ETerrainBrush::Paint;
    default:
        return Brush;
    }
}

MTerrainDrag::MTerrainDrag(FTerrainPanelData& InData, IEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void MTerrainDrag::Move(const FToolViewInput& Input)
{
    Data.Hover = LTerrainStrokesLibrary::FindSpot(Editor, Input);
    if (!Data.Hover.IsSet() || Data.Hover->bOnWall)
    {
        // Beside the ground the stroke waits for it to come back
        Data.Hover.Reset();
        return;
    }
    if (Data.Stroke.Terrain.IsValid() && Data.Hover->Terrain == Data.Stroke.Terrain)
    {
        FTerrainBrush Brush = Data.Brush;
        Brush.Kind = Input.bShift ? TurnAround(Brush.Kind) : Brush.Kind;
        LTerrainStrokesLibrary::Continue(Data, Editor, Brush, Data.Hover->Point, LMathLibrary::Min(Input.DeltaTime, LongestFrame));
    }
}

bool MTerrainDrag::Finish()
{
    LTerrainStrokesLibrary::End(Data, Editor);
    return true;
}

void MTerrainDrag::TakeBack()
{
    LTerrainStrokesLibrary::Cancel(Data, Editor);
}
