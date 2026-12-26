#include "Editor/FlipbookEditor/Objects/MFlipbookAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/FlipbookEditor/Libraries/LFlipbookEditorLibrary.h"
#include "Editor/FlipbookEditor/Widgets/WFlipbookEditorWidget.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

MFlipbookAssetEditor::MFlipbookAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LFlipbookEditorLibrary::Read(Data, Editor);
    Data.Selected = LMathLibrary::Min(0, Data.Flipbook.Frames.Num() - 1);
}

void MFlipbookAssetEditor::Read()
{
    LFlipbookEditorLibrary::Read(Data, Editor);
}

TResult<FString> MFlipbookAssetEditor::Save()
{
    return LFlipbookEditorLibrary::Save(Data, Editor);
}

void MFlipbookAssetEditor::DrawView(FVector2 Size)
{
    LFlipbookEditorLibrary::Update(Data, Editor);
    WFlipbookEditorWidget(Editor, Data).Draw(Size);
}

void MFlipbookAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.GetChoices = [this](const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        if (Row.Property->Name != "Piece")
        {
            return {};
        }
        return LEditorFieldsLibrary::GetPieceNames(Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>(), Data.Flipbook.Texture);
    };
    Data.bChanged |= Fields.Draw("Playback", LReflectionLibrary::GetStruct<FFlipbook>(), &Data.Flipbook, Context);
    if (FFlipbookFrame* const Chosen = LFlipbookEditorLibrary::FindChosen(Data))
    {
        Data.bChanged |= Fields.Draw("Chosen Frame", LReflectionLibrary::GetStruct<FFlipbookFrame>(), Chosen, Context);
    }
}
