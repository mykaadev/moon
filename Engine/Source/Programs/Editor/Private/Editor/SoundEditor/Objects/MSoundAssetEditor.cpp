#include "Editor/SoundEditor/Objects/MSoundAssetEditor.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SoundEditor/Libraries/LSoundEditorLibrary.h"
#include "Editor/SoundEditor/Widgets/WSoundEditorWidget.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "EditorFramework/AssetEditors/Types/AssetEditorsTypes.h"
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

void MSoundAssetEditor::AddFacts(TArray<FAssetFactSectionView>& Sections) const
{
    FAssetFactSectionView& Section = Sections.Emplace(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(FAudioAssetTypes::Sound));
    if (const TSharedPtr<ASoundAsset> Sound = Editor.GetTool<MAssetThumbnailsTool>().FindSound(Data.Asset); Sound.IsValid())
    {
        Section.AddFact("Length", FString::Format("{:.2f} s", Sound->GetDuration()));
        Section.AddFact("Channels", Sound->GetChannels() == 1 ? "Mono" : (Sound->GetChannels() == 2 ? "Stereo" : FString::Format("{}", Sound->GetChannels())));
        Section.AddFact("Sample Rate", FString::Format("{} Hz", FString::GroupDigits(Sound->GetSampleRate())));
    }
}

void MSoundAssetEditor::DrawView(FVector2 Size)
{
    WSoundEditorWidget(Editor, Data).Draw(Size);
}

void MSoundAssetEditor::DrawFields(WAssetFieldsWidget&)
{
    // The facts beside it say all there is; a sound has no values to change
}
