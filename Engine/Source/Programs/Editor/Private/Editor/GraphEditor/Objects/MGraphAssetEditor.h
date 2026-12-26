#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/GraphEditor/Types/FGraphEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of an asset that holds a graph of any kind, such as a skill tree
class MGraphAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the graph in the asset Asset in InEditor */
    MGraphAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged; }

    [[nodiscard]] TResult<FString> Save() override;

    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

    void Render(class MRenderer& Renderer) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FGraphEditorData Data;
};
