#pragma once

#include "AssetEditors/MAssetEditor.h"
#include "CoreMinimal.h"
#include "SpriteEditor/Data/FSpriteEditorData.h"

// The editor of one texture: the picture with the pieces that sprites and flipbooks show
class MSpriteAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the texture Asset in InEditor */
    MSpriteAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged && Data.Drag == ESpriteDrag::None; }

    [[nodiscard]] TResult<FString> Save() override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class SAssetFields& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FSpriteEditorData Data;
};
