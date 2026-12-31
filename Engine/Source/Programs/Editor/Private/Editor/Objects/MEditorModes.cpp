#include "Application/Objects/MApplication.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "EditorFramework/Panels/Modes/MEditorMode.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

/** How many modes have keys, after Select on Alt 1 */
static constexpr int32 KeyedModes = 8;

MEditorMode* MEditor::FindActiveMode(MEditorTool& Tool) const
{
    MEditorMode* const Own = Tool.GetMode();
    return Own != nullptr && Own->GetId() == Mode ? Own : nullptr;
}

void MEditor::SetMode(FName Id)
{
    const MEditorModeRegistry& Modes = Application->GetRegistries().GetRegistry<MEditorModeRegistry>();
    const FEditorModeDesc* const Next = Modes.FindDesc(Id);
    const FEditorModeDesc* const Before = Modes.FindDesc(Mode);
    MUIContext& UI = Application->GetUI();
    if (Before != nullptr && Before != Next)
    {
        UI.GetPanels().SetOpen(Before->Panel, false);
    }
    if (Next != Before)
    {
        EndDrag(true);
        for (const TUniquePtr<MEditorTool>& Tool : Tools)
        {
            if (MEditorMode* const Ended = FindActiveMode(*Tool))
            {
                Ended->Leave();
            }
        }
        ViewTool = FName();
        Mode = Next != nullptr ? Next->Id : FName();
    }
    if (Next != nullptr)
    {
        UI.FocusPanel(Next->Panel);
    }
}

void MEditor::SetViewTool(FName Id)
{
    if (Id != ViewTool)
    {
        EndDrag(true);
        ViewTool = Id;
    }
}

void MEditor::BeginDrag(FStringView Title, TUniquePtr<MViewDrag> InDrag)
{
    EndDrag(true);
    DragTransactions = &GetTransactions();
    DragTransactions->Begin(Title, EChangeSource::Editor);
    Drag = MoveTemp(InDrag);
    bDragMoved = true;
}

bool MEditor::UpdateDrag(const FToolViewInput& Input)
{
    if (!Drag.IsValid())
    {
        return false;
    }
    LUILibrary::HoldShortcut("Esc");
    const bool bTaken = LUILibrary::IsShortcutPressed("Esc", true);
    if (bTaken || !Input.bHeld)
    {
        EndDrag(!bTaken);
        return true;
    }
    bDragMoved = true;
    Drag->Move(Input);
    return true;
}

void MEditor::EndDrag(bool bKeep)
{
    if (!Drag.IsValid())
    {
        return;
    }

    // Gone first, so what it calls may start another one
    const TUniquePtr<MViewDrag> Ended = MoveTemp(Drag);
    MTransactions& Transactions = *DragTransactions;
    DragTransactions = nullptr;
    if (bKeep && Ended->Finish())
    {
        // A click that changed nothing leaves no step
        Transactions.End();
        return;
    }
    Ended->TakeBack();
    if (const TResult<void> Cancelled = Transactions.Cancel(); Cancelled.IsError())
    {
        LUILibrary::Notify(EUINotify::Error, Cancelled.GetError().Message);
    }
}

void MEditor::UpdateMode()
{
    const MUIPanelRegistry& Panels = Application->GetUI().GetPanels();
    for (const FEditorModeDesc& Desc : Application->GetRegistries().GetRegistry<MEditorModeRegistry>().GetAll())
    {
        const bool bOpen = Panels.IsOpen(Desc.Panel);
        if (bOpen != (Desc.Id == Mode))
        {
            SetMode(bOpen ? Desc.Id : FName());
            return;
        }
    }
}

void MEditor::RegisterModeCommands()
{
    FCommandDesc Select("mode.select", "Select Mode");
    Select.Category = "Mode";
    Select.Description = "Ends the mode that is on, so the viewport only selects and moves.";
    Select.Shortcut = "Alt 1";
    Select.Run = [this](const FCommandArguments&)
    {
        SetMode(FName());
        return FCommandResult("The viewport selects and moves.");
    };
    Commands->Register(MoveTemp(Select));
    const TArray<const FEditorModeDesc*> Modes = Application->GetRegistries().GetRegistry<MEditorModeRegistry>().GetOrdered();
    for (int32 Index = 0; Index < Modes.Num(); ++Index)
    {
        const FEditorModeDesc& Desc = *Modes[Index];
        FCommandDesc Command(FString::Format("mode.{}", FString(Desc.Id.GetText()).ToLower()), FString::Format("{} Mode", Desc.Name));
        Command.Category = "Mode";
        Command.Description = Desc.Description;
        Command.Shortcut = Index < KeyedModes ? FString::Format("Alt {}", Index + 2) : FString();
        Command.Run = [this, Id = Desc.Id, Name = Desc.Name](const FCommandArguments&)
        {
            SetMode(Id);
            return FCommandResult(FString::Format("{} mode is on.", Name));
        };
        Commands->Register(MoveTemp(Command));
    }
}
