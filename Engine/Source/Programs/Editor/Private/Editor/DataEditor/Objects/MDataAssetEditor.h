#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/DataEditor/Types/FDataEditorData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The editor of a data table, or of one file that holds a struct: a table of the rows or of all files like it, and the values of one
class MDataAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the data asset or the table Asset in InEditor */
    MDataAssetEditor(class MEditor& InEditor, FAssetId Asset);

    void Read() override;

    [[nodiscard]] bool HasChange() const override { return Data.Changed != IndexNone; }

    [[nodiscard]] TResult<FString> Save() override;

    [[nodiscard]] bool Holds(FAssetId Asset) const override
    {
        return Data.Files.ContainsByPredicate([Asset](const FDataEditorFile& File) { return File.Asset == Asset; });
    }

    /** Chooses the row called Name */
    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    void AddFacts(TArray<struct FAssetFactSectionView>& Sections) const override;

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

private: // Functions
    /** Draws a button for each struct that an empty file or table can hold */
    void DrawChoices();

    /** Draws the bar over the table: what it holds, the search and what makes another one */
    void DrawTableBar();

    /** Draws what a delete would break, and the two answers */
    void DrawBreaks();

    /** Draws the table */
    void DrawTable();

    /** Draws the open menu Id, that of the chosen rows or with bAll of the whole table */
    void DrawMenu(FStringView Id, bool bAll);

    /** Does what the keys pressed in this frame ask of the chosen rows */
    void RunKeys();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    FDataEditorData Data;
};
