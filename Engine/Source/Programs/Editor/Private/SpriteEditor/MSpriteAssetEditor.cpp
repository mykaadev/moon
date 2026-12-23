#include "SpriteEditor/MSpriteAssetEditor.h"

#include "AssetEditors/UI/SAssetFields.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "SpriteEditor/Library/FSpriteEditor.h"
#include "SpriteEditor/UI/SSpriteEditor.h"

MSpriteAssetEditor::MSpriteAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FSpriteEditor::Read(Data, Editor);

    // A picture that was cut into equal pieces before starts with their size
    if (!Data.Sheet.Pieces.IsEmpty())
    {
        Data.Grid.CellSize = Data.Sheet.Pieces[0].Size;
    }
}

void MSpriteAssetEditor::Read()
{
    // A drag goes on, such as one whose press ended a field and so saved the file
    if (Data.Drag != ESpriteDrag::None)
    {
        Data.bReadWaits = true;
        return;
    }
    FSpriteEditor::Read(Data, Editor);
}

TResult<FString> MSpriteAssetEditor::Save()
{
    return FSpriteEditor::Save(Data, Editor);
}

void MSpriteAssetEditor::DrawView(FVector2 Size)
{
    SSpriteEditor(Editor, Data).Draw(Size);
    if (Data.bReadWaits && Data.Drag == ESpriteDrag::None && !Data.bChanged)
    {
        Read();
    }
}

void MSpriteAssetEditor::DrawFields(SAssetFields& Fields)
{
    Data.bChanged |= Fields.Draw("Sprites", FReflection::GetStruct<FSpriteSheet>(), &Data.Sheet, FPropertyGridContext());
    if (Data.Cut == static_cast<int32>(ESpriteCut::Grid))
    {
        Data.bFindCells |= Fields.Draw("Grid", FReflection::GetStruct<FSpriteGrid>(), &Data.Grid, FPropertyGridContext());
    }
    if (FSpritePiece* const Chosen = FSpriteEditor::FindChosen(Data))
    {
        Data.bChanged |= Fields.Draw("Chosen Piece", FReflection::GetStruct<FSpritePiece>(), Chosen, FPropertyGridContext());
        SSpriteEditor(Editor, Data).DrawPivots();
    }
}
