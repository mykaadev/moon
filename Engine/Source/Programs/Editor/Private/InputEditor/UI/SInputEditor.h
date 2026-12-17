#pragma once

#include "CoreMinimal.h"
#include "InputEditor/InputEditorTypes.h"

// Draws the input editor: the contexts of an .input file, the actions of the chosen one and the keys of the chosen
// action, side by side. A dot beside an action or a key lights up while its key is down
//
//     SInputEditor View = SInputEditor(Editor, Data);
//     View.Draw(FVector2(Width, Height));
class SInputEditor final
{
public: // Functions
    /** The view of InData in InEditor */
    SInputEditor(class MEditor& InEditor, struct FInputEditorData& InData);

    /** Draws the editor Size pixels big */
    void Draw(FVector2 Size);

private:
    /** Draws List as a column Size pixels big: Title with a button that adds a row, then Rows. Hint says what the button does */
    void DrawList(EInputList List, FStringView Title, FStringView Hint, const TArray<FInputRowView>& Rows, FVector2 Size);

    /** Draws the row Index of List; a click chooses it, a double click names it or gives the key another input */
    void DrawRow(EInputList List, const FInputRowView& Row, int32 Index);

    /** Draws what only a key's row has: its input, which a click changes, what it drives, and the button that deletes it */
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
