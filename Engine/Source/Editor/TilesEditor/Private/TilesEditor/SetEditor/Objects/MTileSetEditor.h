#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"
#include "TilesEditor/SetEditor/Types/FTileSetEditorData.h"

// Shows a tile set in its tab: its texture with the grid, and what of the chosen tiles is solid
class MTileSetEditor final : public MFileAssetEditor
{
public: // Functions
    /** The editor of the set Asset in InEditor */
    MTileSetEditor(class IEditorContext& InEditor, FAssetId Asset);

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor it is in */
    IEditorContext& Editor;

    /** The state of the tab */
    FTileSetEditorData Data;
};
