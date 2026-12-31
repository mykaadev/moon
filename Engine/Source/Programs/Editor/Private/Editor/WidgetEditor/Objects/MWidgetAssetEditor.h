#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/WidgetEditor/Types/FWidgetEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"

// The editor of a screen of game UI: its widgets in a list and on a picture, and their fields
class MWidgetAssetEditor final : public MFileAssetEditor
{
public: // Functions
    /** Opens the .widget file Asset in InEditor */
    MWidgetAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] TResult<void> Select(FStringView Name) override;

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FWidgetEditorData Data;
};
