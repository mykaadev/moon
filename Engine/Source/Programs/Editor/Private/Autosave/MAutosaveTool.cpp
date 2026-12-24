#include "Autosave/MAutosaveTool.h"

#include "Autosave/Library/FAutosaves.h"
#include "Autosave/UI/SRecoveryDialog.h"
#include "MEditor.h"

MAutosaveTool::MAutosaveTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FAutosaves::Start(Data, Editor);
    RegisterCommands();
}

MAutosaveTool::~MAutosaveTool()
{
    FAutosaves::Stop(Data, Editor);
}

void MAutosaveTool::Update()
{
    FAutosaves::Update(Data, Editor);
}

void MAutosaveTool::DrawOverlay()
{
    SRecoveryDialog::Draw(Data, Editor);
}

void MAutosaveTool::CopyBefore()
{
    FAutosaves::CopyBefore(Data, Editor);
}

void MAutosaveTool::RegisterCommands()
{
    FCommandDesc Copy("file.autosave", "Back Up Unsaved Work Now");
    Copy.Category = "File";
    Copy.Description = "Saves a safety copy in Saved; your files do not change.";
    Copy.RunsWhen = "while something is unsaved and the game is stopped";
    Copy.CanRun = [this]()
    {
        return FAutosaves::CanCopy(Data, Editor);
    };
    Copy.Run = [this](const MCommandArguments&)
    {
        const int32 Count = FAutosaves::Copy(Data, Editor);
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
        return FAutosaves::CanFind(Data, Editor);
    };
    Find.Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const TResult<bool> Found = FAutosaves::Find(Data, Editor);
        ENGINE_RETURN_IF_ERROR(Found);
        return FCommandResult(*Found ? FString() : FString("There is no unsaved work to restore."));
    };
    RegisterCommand(MoveTemp(Find));
}
