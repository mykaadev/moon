#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/FlipbookEditor/Types/FFlipbookEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of one .flipbook file: it plays over a timeline of its frames
class MFlipbookAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the .flipbook file Asset in InEditor */
    MFlipbookAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged; }

    [[nodiscard]] TResult<FString> Save() override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FFlipbookEditorData Data;
};
