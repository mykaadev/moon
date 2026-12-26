#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/WidgetEditor/Types/FWidgetEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of a screen of game UI: its widgets in a list and on a picture, and their fields
class MWidgetAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the .widget file Asset in InEditor */
    MWidgetAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.bChanged; }

    [[nodiscard]] TResult<FString> Save() override;

    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FWidgetEditorData Data;
};
