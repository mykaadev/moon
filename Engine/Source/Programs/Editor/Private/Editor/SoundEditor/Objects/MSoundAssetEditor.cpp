#include "Editor/SoundEditor/Objects/MSoundAssetEditor.h"

#include "Editor/SoundEditor/Libraries/LSoundEditorLibrary.h"
#include "Editor/SoundEditor/Widgets/WSoundEditorWidget.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"

MSoundAssetEditor::MSoundAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

MSoundAssetEditor::~MSoundAssetEditor()
{
    LSoundEditorLibrary::Stop(Data, Editor);
}

void MSoundAssetEditor::Read()
{
    // The new file plays the next time; its wave is another one
    LSoundEditorLibrary::Stop(Data, Editor);
    Data.Wave.Clear();
}

TResult<FString> MSoundAssetEditor::Play()
{
    return LSoundEditorLibrary::Play(Data, Editor);
}

void MSoundAssetEditor::DrawView(FVector2 Size)
{
    WSoundEditorWidget(Editor, Data).Draw(Size);
}

void MSoundAssetEditor::DrawFields(WAssetFieldsWidget&)
{
    // The facts beside it say all there is; a sound has no values to change
}
