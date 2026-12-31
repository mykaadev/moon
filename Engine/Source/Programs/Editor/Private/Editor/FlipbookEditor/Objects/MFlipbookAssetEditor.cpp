#include "Editor/FlipbookEditor/Objects/MFlipbookAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/FlipbookEditor/Libraries/LFlipbookEditorLibrary.h"
#include "Editor/FlipbookEditor/Widgets/WFlipbookEditorWidget.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FWorldAssetTypes.h"

MFlipbookAssetEditor::MFlipbookAssetEditor(MEditor& InEditor, FAssetId Asset)
    : MFileAssetEditor(InEditor, Data, Asset, FWorldAssetTypes::Flipbook), Editor(InEditor)
{
    Read();
    Data.Selected = LMathLibrary::Min(0, Data.Flipbook.Frames.Num() - 1);
}

TResult<void> MFlipbookAssetEditor::ReadText(const FString& Text)
{
    return LFlipbookEditorLibrary::Read(Data, Text);
}

TResult<FString> MFlipbookAssetEditor::WriteText(const FString& Before)
{
    return LFlipbooksLibrary::Write(Data.Flipbook, FTomlNode::ReadComment(Before));
}

void MFlipbookAssetEditor::DrawFile(FVector2 Size)
{
    LFlipbookEditorLibrary::Update(Data, Editor);
    WFlipbookEditorWidget(Editor, Data).Draw(Size);
}

void MFlipbookAssetEditor::DrawFileFields(WAssetFieldsWidget& Fields)
{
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
