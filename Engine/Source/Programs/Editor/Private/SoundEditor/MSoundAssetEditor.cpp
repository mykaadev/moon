#include "SoundEditor/MSoundAssetEditor.h"

#include "AssetEditors/UI/SAssetFields.h"
#include "SoundEditor/Library/FSoundEditor.h"
#include "SoundEditor/UI/SSoundEditor.h"

MSoundAssetEditor::MSoundAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

MSoundAssetEditor::~MSoundAssetEditor()
{
    FSoundEditor::Stop(Data, Editor);
}

void MSoundAssetEditor::Read()
{
    // The new file plays the next time; its wave is another one
    FSoundEditor::Stop(Data, Editor);
    Data.Wave.Clear();
}

TResult<FString> MSoundAssetEditor::Play()
{
    return FSoundEditor::Play(Data, Editor);
}

void MSoundAssetEditor::DrawView(FVector2 Size)
{
    SSoundEditor(Editor, Data).Draw(Size);
}

void MSoundAssetEditor::DrawFields(SAssetFields&)
{
    // The facts beside it say all there is; a sound has no values to change
}
