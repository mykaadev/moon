#include "McpEditor/AssistantPanel/Tools/MAssistantTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "McpEditor/Assistants/Libraries/LAssistantAccessLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantCallsLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantUndoLibrary.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Types/FUIPanelDesc.h"
#include "UI/Widgets/WUICanvasWidget.h"

/** The argument that chooses the access for one run, such as -McpAccess=Read */
static constexpr FStringView AccessArgument = "McpAccess";

/** How long the chip stays lit after an answer, in seconds, so that a short one is seen */
static constexpr double LitSeconds = 1.0;

/** The menu of the chip in the status bar */
static constexpr FStringView ChipMenu = "Assistants.Chip";

MAssistantTool::MAssistantTool(IEditorContext& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
    , Data(InEditor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory())
    , Host(Data.ContentDirectory)
    , Widget(InEditor, Data, Host, *this)
{
    const MApplication& Application = Editor.GetApplication();
    bOnlyNow = Application.IsAutomated();
    if (const TOptional<FString> Given = Application.GetCommandLine().GetValue(AccessArgument))
    {
        const TOptional<EAssistantAccess> Found = LAssistantAccessLibrary::Find(Given.GetValue());
        Data.Access = Found.IsSet() ? Found.GetValue() : EAssistantAccess::Off;
        bOnlyNow = true;
    }
    else if (!bOnlyNow)
    {
        Data.Access = LAssistantAccessLibrary::Load(Data.ContentDirectory);
    }

    FUIPanelDesc Panel(ToolId, "AI Assistants");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Bot;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Right;
    Panel.DefaultSize = FVector2(520.0f, 560.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void MAssistantTool::Update()
{
    Host.Update(Data.Access != EAssistantAccess::Off);
    if (Data.Work.IsValid() && !Host.IsWaiting())
    {
        StopWork("The program left before this ended.");
    }
    if (!Data.Work.IsValid())
    {
        if (const TOptional<FString> Request = Host.TakeRequest())
        {
            Data.Work = MakeUnique<MAssistantWork>(Editor.GetCommands(), Data.Access, Request.GetValue());
            UndoTimes.Clear();
        }
    }
    if (!Data.Work.IsValid())
    {
        return;
    }
    const TOptional<double> Before = LAssistantUndoLibrary::FindLastChange(Editor.GetTransactions());
    const bool bEnded = Data.Work->Update(
        Editor.GetApplication().IsLoading(), Editor.GetApplication().GetSubsystem<MWindow>().IsQueuedButtonHeld());

    // An older change shows after an undo, so only a newer one is of this request
    const TOptional<double> After = LAssistantUndoLibrary::FindLastChange(Editor.GetTransactions());
    if (After.IsSet() && (!Before.IsSet() || After.GetValue() > Before.GetValue()))
    {
        UndoTimes.Add(After.GetValue());
    }
    if (bEnded)
    {
        Host.Answer(LAssistantCallsLibrary::GetReply(Data.Work->GetCall()));
        KeepCall(Data.Work->GetCall());
        Data.Work.Reset();
    }
}

void MAssistantTool::StopWork(FStringView Reason)
{
    if (!Data.Work.IsValid())
    {
        return;
    }
    Data.Work->Stop(Reason);
    if (Host.IsWaiting())
    {
        Host.Answer(LAssistantCallsLibrary::GetReply(Data.Work->GetCall()));
    }
    KeepCall(Data.Work->GetCall());
    Data.Work.Reset();
}

void MAssistantTool::KeepCall(FAssistantCall Call)
{
    const FLocalTime Time = LSystemLibrary::ToLocalTime(LSystemLibrary::GetUnixSeconds());
    Call.Time = FString::Format("{:02}:{:02}:{:02}", Time.Hour, Time.Minute, Time.Second);
    Call.UndoTimes = MoveTemp(UndoTimes);
    UndoTimes.Clear();

    // The program has the pictures, and nothing that it held down stays down
    Call.Pictures.Clear();
    Editor.GetApplication().GetSubsystem<MWindow>().QueueReleases();
    AnsweredAt = LSystemLibrary::GetMonotonicNanoseconds();
    if (Data.Calls.Num() == MaxCalls)
    {
        Data.Calls.RemoveAt(0);
        Data.OpenCall = Data.OpenCall > 0 ? Data.OpenCall - 1 : IndexNone;
    }
    Data.Calls.Add(MoveTemp(Call));
}

void MAssistantTool::SetAccess(EAssistantAccess InAccess)
{
    Data.Access = InAccess;

    // What was asked for under the old choice ends here, and Off keeps the pipe closed, also when the choice cannot be written
    StopWork("The person changed what AI programs may do.");
    Host.Update(false);
    if (bOnlyNow)
    {
        return;
    }
    if (const TResult<void> Saved = LAssistantAccessLibrary::Save(Data.ContentDirectory, Data.Access); Saved.IsError())
    {
        LUILibrary::Notify(EUINotify::Warning, FString::Format("The choice holds only until the editor closes. {}", Saved.GetError().Message));
    }
}

void MAssistantTool::DrawStatusItem()
{
    if (Data.Access == EAssistantAccess::Off)
    {
        return;
    }
    LUILibrary::SameLine(10.0f);
    const bool bLit = AnsweredAt != 0 && LSystemLibrary::GetSecondsSince(AnsweredAt) < LitSeconds;
    const FString Label = FString::Format("AI: {}", LAssistantAccessLibrary::Names[static_cast<int32>(Data.Access)]);
    const FUIChipColors Colors = LUIStylesLibrary::GetChipColors(LUILibrary::GetStyle(), bLit || Data.Work.IsValid() ? EUITone::Special : Data.Access == EAssistantAccess::Full ? EUITone::Warning : EUITone::Muted);
    const float LineHeight = LUILibrary::GetLineHeight(EUIFont::Small);
    {
        const MUIFontScope Font(EUIFont::Small);
        const WUICanvasWidget Canvas("Assistants.Status", FVector2(LUILibrary::MeasureText(Label, EUIFont::Small) + LUILibrary::Scaled(14.0f), LineHeight + LUILibrary::Scaled(3.0f)));
        const FVector2 Size = Canvas.GetSize();
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Background, LUILibrary::Scaled(3.0f));
        Canvas.Text(FVector2(LUILibrary::Scaled(7.0f), (Size.Y - LineHeight) * 0.5f), Label, Colors.Text);
        if (Canvas.WasClicked())
        {
            LUILibrary::OpenPopupMenu(ChipMenu);
        }
    }
    const FStringView Meaning = Data.Access == EAssistantAccess::Full ? "AI programs can change this project" : "AI programs can look into this project";
    LUILibrary::Tooltip(Data.Work.IsValid() ? FString::Format("{}\nNow: {}", Meaning, Data.Work->GetCall().Request)
        : Data.Calls.IsEmpty() ? FString(Meaning) : FString::Format("{}\nLast: {} at {}", Meaning, Data.Calls.Last().Request, Data.Calls.Last().Time));
    if (LUILibrary::BeginPopupMenu(ChipMenu))
    {
        if (LUILibrary::MenuItem("Open AI Assistants"))
        {
            (void)Editor.RunCommand("panel.show", FCommandArguments().SetArgument("panel", ToolId.GetText()));
        }
        if (LUILibrary::MenuItem("Turn Off"))
        {
            SetAccess(EAssistantAccess::Off);
        }
        LUILibrary::EndPopupMenu();
    }
}
