#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/StyleEditor/Types/FStyleEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"

// The editor of one .style file: a table of its styles, beside the fields of the chosen one
class MStyleAssetEditor final : public MFileAssetEditor
{
public: // Functions
    /** Opens the .style file Asset in InEditor */
    MStyleAssetEditor(class MEditor& InEditor, FAssetId Asset);

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

    /** Draws the row's menu and runs Del and Ctrl D */
    void RunActions(bool bOpenMenu);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FStyleEditorData Data;
};
