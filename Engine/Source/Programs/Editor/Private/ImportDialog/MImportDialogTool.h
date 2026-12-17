#pragma once

#include "CoreMinimal.h"
#include "ImportDialog/Data/FImportDialogData.h"
#include "ImportDialog/UI/SImportDialog.h"
#include "Panels/MEditorTool.h"

// The Import dialog as a tool: it holds the files that wait in it and draws it each frame. Every file that a hand brings
// into the project goes through Open: a drop, the file dialog of Import… and Replace
class MImportDialogTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.ImportDialog");

    /** The Import dialog of InEditor */
    explicit MImportDialogTool(class MEditor& InEditor);

    /** Brings Files in, as FImportDialog::Open does */
    [[nodiscard]] TResult<FString> Open(const TArray<FString>& Files, FStringView Folder, FAssetId Replacing);

    /** Draws the dialog while it is open, each frame */
    void DrawOverlay() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The files that wait, and their settings */
    FImportDialogData Data;

    /** Draws the dialog */
    SImportDialog Dialog;
};
