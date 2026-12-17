#include "ImportDialog/MImportDialogTool.h"

#include "ImportDialog/Library/FImportDialog.h"
#include "MEditor.h"

MImportDialogTool::MImportDialogTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Dialog(InEditor, Data)
{
}

TResult<FString> MImportDialogTool::Open(const TArray<FString>& Files, FStringView Folder, FAssetId Replacing)
{
    return FImportDialog::Open(Data, Editor, Files, Folder, Replacing);
}

void MImportDialogTool::DrawOverlay()
{
    Dialog.Draw();
}
