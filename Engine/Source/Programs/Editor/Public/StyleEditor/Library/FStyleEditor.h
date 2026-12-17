#pragma once

#include "CoreMinimal.h"
#include "Menus/Data/FMenuItem.h"
#include "StyleEditor/Data/FStyleEditorData.h"

// The style editor: the fonts and colors that the widgets of a screen pick from
class FStyleEditor final
{
public: // Functions
    FStyleEditor() = delete;

    /** Reads the file again; the chosen style stays so when it is still there */
    static void Read(FStyleEditorData& Data, class MEditor& Editor);

    /** Reads again when the file changed on the disk */
    static void Refresh(FStyleEditorData& Data, class MEditor& Editor);

    /** Writes the styles into the file, as a change that undo takes back */
    [[nodiscard]] static TResult<FString> Save(FStyleEditorData& Data, class MEditor& Editor);

    /** The chosen style, or null */
    [[nodiscard]] static FWidgetStyle* FindSelected(FStyleEditorData& Data);

    /** Adds a style, a copy of the chosen one when there is one */
    static void Add(FStyleEditorData& Data);

    /** Deletes the chosen style */
    static void Delete(FStyleEditorData& Data);

    /** The rows of the table */
    [[nodiscard]] static TArray<struct FPropertyTableRow> GetRows(FStyleEditorData& Data);

private:
    /** Base, or Base with a number when a style has that name; Except is not looked at */
    [[nodiscard]] static FString MakeName(const FStyleEditorData& Data, FStringView Base, int32 Except);
};
