#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/StyleEditor/Types/FStyleEditorData.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// The style editor: the fonts and colors that the widgets of a screen pick from
class LStyleEditorLibrary final
{
public: // Functions
    LStyleEditorLibrary() = delete;

    /** Takes in Text of a .style file; the chosen style stays so when it is still there */
    [[nodiscard]] static TResult<void> Read(FStyleEditorData& Data, const FString& Text);

    /** The text of the styles, each with its own name; Before is what the file says now, whose comment stays */
    [[nodiscard]] static FString Write(FStyleEditorData& Data, const FString& Before);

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
