#include "Editor/Autosave/Tools/MAutosaveTool.h"

#include "Editor/Autosave/Libraries/LAutosavesLibrary.h"
#include "Editor/Autosave/Widgets/WRecoveryDialogWidget.h"
#include "Editor/Objects/MEditor.h"

MAutosaveTool::MAutosaveTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LAutosavesLibrary::Start(Data, Editor);
    RegisterCommands();
}

MAutosaveTool::~MAutosaveTool()
{
    LAutosavesLibrary::Stop(Data, Editor);
}

void MAutosaveTool::Update()
{
    LAutosavesLibrary::Update(Data, Editor);
}

void MAutosaveTool::DrawOverlay()
{
    WRecoveryDialogWidget::Draw(Data, Editor);
}

void MAutosaveTool::CopyBefore()
{
    LAutosavesLibrary::CopyBefore(Data, Editor);
}

void MAutosaveTool::RegisterCommands()
{
    FCommandDesc Copy("file.autosave", "Back Up Unsaved Work Now");
    Copy.Category = "File";
    Copy.Description = "Saves a safety copy in Saved; your files do not change.";
    Copy.RunsWhen = "while something is unsaved and the game is stopped";
    Copy.CanRun = [this]()
    {
        return LAutosavesLibrary::CanCopy(Data, Editor);
    };
    Copy.Run = [this](const FCommandArguments&)
    {
        const int32 Count = LAutosavesLibrary::Copy(Data, Editor);
        return FCommandResult(Count == 0 ? FString("Nothing is unsaved.")
                                         : FString::Format("Copied the unsaved work of {}.", FString::FormatCount(Count, "document", "documents")));
    };
    RegisterCommand(MoveTemp(Copy));

    FCommandDesc Find("file.restoreUnsaved", "Restore Unsaved Work\xE2\x80\xA6");
    Find.Category = "File";
    Find.Description = "Asks what to do with the copy of unsaved work that an editor left.";
    Find.RunsWhen = "while there is a copy to restore and the game is stopped";
    Find.CanRun = [this]()
    {
        return LAutosavesLibrary::CanFind(Data, Editor);
    };
    Find.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        const TResult<bool> Found = LAutosavesLibrary::Find(Data, Editor);
        ENGINE_RETURN_IF_ERROR(Found);
        return FCommandResult(*Found ? FString() : FString("There is no unsaved work to restore."));
    };
    RegisterCommand(MoveTemp(Find));
}
