#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/InputEditor/Types/FInputEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"

// The editor of one .input file: its contexts, actions and keys
class MInputAssetEditor final : public MFileAssetEditor
{
public: // Functions
    /** Opens the .input asset Asset in InEditor */
    MInputAssetEditor(class MEditor& InEditor, FAssetId Asset);

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FInputEditorData Data;
};
