#include "Editor/ImportDialog/Tools/MImportDialogTool.h"

#include "Editor/ImportDialog/Libraries/LImportDialogLibrary.h"
#include "Editor/Objects/MEditor.h"

MImportDialogTool::MImportDialogTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Dialog(InEditor, Data)
{
}

TResult<FString> MImportDialogTool::Open(const TArray<FString>& Files, FStringView Folder, FAssetId Replacing)
{
    return LImportDialogLibrary::Open(Data, Editor, Files, Folder, Replacing);
}

void MImportDialogTool::DrawOverlay()
{
    Dialog.Draw();
}
