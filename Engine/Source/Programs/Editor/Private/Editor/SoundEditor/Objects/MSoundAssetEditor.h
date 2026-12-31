#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SoundEditor/Types/FSoundEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// What a sound's tab shows: its wave, which a click seeks in, with Play and Loop
class MSoundAssetEditor final : public MAssetEditor
{
public: // Functions
    /** The sound Asset in InEditor */
    MSoundAssetEditor(class MEditor& InEditor, FAssetId Asset);

    /** Stops the sound */
    ~MSoundAssetEditor() override;

    void Read() override;
    [[nodiscard]] bool HasChange() const override { return false; }
    [[nodiscard]] TResult<FString> Save() override { return FString(); }
    [[nodiscard]] TResult<FString> Play() override;
    void AddFacts(TArray<FAssetFactSectionView>& Sections) const override;

    void DrawView(FVector2 Size) override;
    void DrawFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tab's state */
    FSoundEditorData Data;
};
