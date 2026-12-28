#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/FlipbookEditor/Types/FFlipbookEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"

// The editor of one .flipbook file: it plays over a timeline of its frames
class MFlipbookAssetEditor final : public MFileAssetEditor
{
public: // Functions
    /** Opens the .flipbook file Asset in InEditor */
    MFlipbookAssetEditor(class MEditor& InEditor, FAssetId Asset);

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FFlipbookEditorData Data;
};
