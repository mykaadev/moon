#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SpriteEditor/Types/FSpriteEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of one texture: the picture with the pieces that sprites and flipbooks show
class MSpriteAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the texture Asset in InEditor */
    MSpriteAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged && Data.Drag == ESpriteDrag::None; }

    [[nodiscard]] TResult<FString> Save() override;

    void AddFacts(TArray<FAssetFactSectionView>& Sections) const override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FSpriteEditorData Data;
};
