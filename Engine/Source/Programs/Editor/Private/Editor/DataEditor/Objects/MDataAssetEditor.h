#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/DataEditor/Types/FDataEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of one file that holds a struct: its values, beside a table of all files like it
class MDataAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the data file Asset in InEditor */
    MDataAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.Changed != IndexNone; }

    [[nodiscard]] TResult<FString> Save() override;

    [[nodiscard]] bool Holds(FAssetId Asset) const override
    {
        return Data.Files.ContainsByPredicate([Asset](const FDataEditorFile& File) { return File.Asset == Asset; });
    }

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private:
    /** Draws a button for each struct that an empty file can hold */
    void DrawChoices();

    /** Draws the table of all files of the struct */
    void DrawTable();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FDataEditorData Data;
};
