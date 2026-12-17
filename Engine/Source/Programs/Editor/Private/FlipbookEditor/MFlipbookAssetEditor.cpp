#include "FlipbookEditor/MFlipbookAssetEditor.h"

#include "Application/MApplication.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "Common/Library/FEditorFields.h"
#include "FlipbookEditor/Library/FFlipbookEditor.h"
#include "FlipbookEditor/UI/SFlipbookEditor.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "Sprites/MSpriteSheets.h"

MFlipbookAssetEditor::MFlipbookAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FFlipbookEditor::Read(Data, Editor);
    Data.Selected = FMath::Min(0, Data.Flipbook.Frames.Num() - 1);
}

void MFlipbookAssetEditor::Read()
{
    FFlipbookEditor::Read(Data, Editor);
}

TResult<FString> MFlipbookAssetEditor::Save()
{
    return FFlipbookEditor::Save(Data, Editor);
}

void MFlipbookAssetEditor::DrawView(FVector2 Size)
{
    FFlipbookEditor::Update(Data, Editor);
    SFlipbookEditor(Editor, Data).Draw(Size);
}

void MFlipbookAssetEditor::DrawFields(SAssetFields& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    Context.GetChoices = [this](const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        if (Row.Property->Name != "Piece")
        {
            return {};
        }
        return FEditorFields::GetPieceNames(Editor.GetApplication().GetSubsystem<MSpriteSheets>(), Data.Flipbook.Texture);
    };
    Data.bChanged |= Fields.Draw("Playback", FReflection::GetStruct<FFlipbook>(), &Data.Flipbook, Context);
    if (FFlipbookFrame* const Chosen = FFlipbookEditor::FindChosen(Data))
    {
        Data.bChanged |= Fields.Draw("Chosen Frame", FReflection::GetStruct<FFlipbookFrame>(), Chosen, Context);
    }
}
