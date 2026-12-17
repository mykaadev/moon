#pragma once

#include "AssetEditors/MAssetEditor.h"
#include "CoreMinimal.h"
#include "DataEditor/Data/FDataEditorData.h"

// The editor of one data file: its values, beside a table of all files of the same struct
class MDataAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the data file Asset in InEditor */
    MDataAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.Changed != IndexNone; }

    [[nodiscard]] TResult<FString> Save() override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class SAssetFields& Fields) override;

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
