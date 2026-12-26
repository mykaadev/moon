#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/InputEditor/Types/FInputEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of one .input file: its contexts, actions and keys
class MInputAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the .input asset Asset in InEditor */
    MInputAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged; }

    [[nodiscard]] TResult<FString> Save() override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FInputEditorData Data;
};
