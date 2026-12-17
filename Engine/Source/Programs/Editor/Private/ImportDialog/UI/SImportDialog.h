#pragma once

#include "CoreMinimal.h"
#include "ImportDialog/Data/FImportDialogData.h"

// Draws the Import dialog: the files with what each becomes, the settings of each type that has any, a question about a
// model whose size looks wrong, and Import
class SImportDialog final
{
public: // Functions
    /** The dialog of InEditor, whose state is InData */
    SImportDialog(class MEditor& InEditor, FImportDialogData& InData);

    /** Draws the dialog while it is open, each frame */
    void Draw();

private:
    /** Draws the files as a table, as wide as the dialog */
    void DrawFiles();

    /** Draws the settings Settings with how many files they are for */
    void DrawSettings(FAssetMeta& Settings);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The dialog's state */
    FImportDialogData& Data;
};
