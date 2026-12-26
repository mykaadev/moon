#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/StyleEditor/Types/FStyleEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of one .style file: a table of its styles, beside the fields of the chosen one
class MStyleAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the .style file Asset in InEditor */
    MStyleAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged; }

    [[nodiscard]] TResult<FString> Save() override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private:
    /** Draws the row's menu and runs Del and Ctrl D */
    void RunActions(bool bOpenMenu);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FStyleEditorData Data;
};
