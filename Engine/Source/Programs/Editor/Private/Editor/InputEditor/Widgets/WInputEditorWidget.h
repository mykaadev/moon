#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/InputEditor/Types/InputEditorTypes.h"

// Draws the input editor: contexts, actions and keys side by side
class WInputEditorWidget final
{
public: // Functions
    /** The view of InData in InEditor */
    WInputEditorWidget(class MEditor& InEditor, struct FInputEditorData& InData);

    /** Draws the editor Size pixels big */
    void Draw(FVector2 Size);

private:
    /** Draws List as a column Size pixels big with a Title button that adds a row */
    void DrawList(EInputList List, FStringView Title, FStringView Hint, const TArray<FInputRowView>& Rows, FVector2 Size);

    /** Draws the row Index of List; a click chooses it, a double click names or rebinds it */
    void DrawRow(EInputList List, const FInputRowView& Row, int32 Index);

    /** Draws what only a key's row has: its input, what it drives, and the delete button */
    void DrawKey(const FInputRowView& Row, int32 Index);

    /** Draws the field that names a context or an action */
    void DrawNameField();

    /** Draws the menus that a row opens */
    void DrawMenus();

    /** Runs F2 and Del on the chosen row while the panel has the keyboard */
    void RunKeys();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state, which the library writes */
    struct FInputEditorData& Data;

    /** The menu to open once the lists are drawn; empty for none */
    FStringView OpenMenu;
};
