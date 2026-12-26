#include "McpEditor/AssistantPanel/Tools/MAssistantTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "McpEditor/Assistants/Libraries/LAssistantAccessLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantCallsLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantSetupLibrary.h"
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
    , ContentDirectory(InEditor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory())
    , Host(ContentDirectory)
{
    const MApplication& Application = Editor.GetApplication();
    bOnlyNow = Application.IsAutomated();
    if (const TOptional<FString> Given = Application.GetCommandLine().GetValue(AccessArgument))
    {
        const TOptional<EAssistantAccess> Found = LAssistantAccessLibrary::Find(Given.GetValue());
        Access = Found.IsSet() ? Found.GetValue() : EAssistantAccess::Off;
        bOnlyNow = true;
    }
    else if (!bOnlyNow)
    {
        Access = LAssistantAccessLibrary::Load(ContentDirectory);
    }

    FUIPanelDesc Panel(ToolId, "AI Assistants");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Bot;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Right;
    Panel.DefaultSize = FVector2(520.0f, 560.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void MAssistantTool::Update()
{
    Host.Update(Access != EAssistantAccess::Off);
    if (Work.IsValid() && !Host.IsWaiting())
    {
        StopWork("The program left before this ended.");
    }
    if (!Work.IsValid())
    {
        if (const TOptional<FString> Request = Host.TakeRequest())
        {
            Work = MakeUnique<MAssistantWork>(Editor.GetCommands(), Access, Request.GetValue());
            UndoTimes.Clear();
        }
    }
    if (!Work.IsValid())
    {
        return;
    }
    const TOptional<double> Before = LAssistantUndoLibrary::FindLastChange(Editor.GetTransactions());
    const bool bEnded = Work->Update(
        Editor.GetApplication().IsLoading(), Editor.GetApplication().GetSubsystem<MWindow>().IsQueuedButtonHeld());

    // An older change shows after an undo, so only a newer one is of this request
    const TOptional<double> After = LAssistantUndoLibrary::FindLastChange(Editor.GetTransactions());
    if (After.IsSet() && (!Before.IsSet() || After.GetValue() > Before.GetValue()))
    {
        UndoTimes.Add(After.GetValue());
    }
    if (bEnded)
    {
        Host.Answer(LAssistantCallsLibrary::GetReply(Work->GetCall()));
        KeepCall(Work->GetCall());
        Work.Reset();
    }
}

void MAssistantTool::StopWork(FStringView Reason)
{
    if (!Work.IsValid())
    {
        return;
    }
    Work->Stop(Reason);
    if (Host.IsWaiting())
    {
        Host.Answer(LAssistantCallsLibrary::GetReply(Work->GetCall()));
    }
    KeepCall(Work->GetCall());
    Work.Reset();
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
    if (Calls.Num() == MaxCalls)
    {
        Calls.RemoveAt(0);
        OpenCall = OpenCall > 0 ? OpenCall - 1 : IndexNone;
    }
    Calls.Add(MoveTemp(Call));
}

void MAssistantTool::SetAccess(EAssistantAccess InAccess)
{
    Access = InAccess;

    // What was asked for under the old choice ends here, and Off keeps the pipe closed, also when the choice cannot be written
    StopWork("The person changed what AI programs may do.");
    Host.Update(false);
    if (bOnlyNow)
    {
        return;
    }
    if (const TResult<void> Saved = LAssistantAccessLibrary::Save(ContentDirectory, Access); Saved.IsError())
    {
        LUILibrary::Notify(EUINotify::Warning, FString::Format("The choice holds only until the editor closes. {}", Saved.GetError().Message));
    }
}

void MAssistantTool::Draw()
{
    DrawAccess();
    if (Access != EAssistantAccess::Off)
    {
        LUILibrary::Space();
        DrawSetup();
    }
    LUILibrary::Space();
    DrawCalls();
}

void MAssistantTool::DrawAccess()
{
    LUILibrary::TextWrapped("An AI program, such as Claude Code, can look into this open project, answer questions about it and, when you allow it, work in it.");
    LUILibrary::Space();
    static constexpr FStringView Tips[] = {"No program can connect", "It can look at everything and change nothing",
        "It can do what you can do with commands"};
    int32 Chosen = static_cast<int32>(Access);
    if (LUILibrary::Segmented("Assistants.Access", LAssistantAccessLibrary::Names, Chosen, Tips))
    {
        SetAccess(static_cast<EAssistantAccess>(Chosen));
    }
    if (!Host.GetProblem().IsEmpty())
    {
        LUILibrary::Message(EUITone::Warning, Host.GetProblem());
        return;
    }
    static constexpr FStringView Meanings[] = {"Off. No program can connect.",
        "Read. Programs that you start on this computer can see the entities, values, assets, settings and log of this project. What they "
        "read can go to the company behind the AI.",
        "Full. Programs that you start on this computer can also change this project as you can: its entities, its files, its settings and "
        "its builds. Edits of a scene are in Edit > Undo History. What they read can go to the company behind the AI."};
    LUILibrary::TextWrapped(Meanings[static_cast<int32>(Access)], EUITone::Muted);
}

void MAssistantTool::DrawSetup()
{
    LUILibrary::SectionLabel("Connect a program");
    if (LUILibrary::Button("Copy Setup for Claude Code", EUIButton::Primary, EUIIcon::Copy))
    {
        LUILibrary::CopyToClipboard(LAssistantSetupLibrary::GetClaudeCodeLine(ContentDirectory));
        LUILibrary::Notify(EUINotify::Success, "Copied. Paste it into a terminal and press Enter.");
    }
    LUILibrary::Tooltip("A line for the terminal that adds this project to Claude Code");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Copy as JSON", EUIButton::Secondary, EUIIcon::Copy))
    {
        LUILibrary::CopyToClipboard(LAssistantSetupLibrary::GetJson(ContentDirectory));
        LUILibrary::Notify(EUINotify::Success, "Copied. Paste it into the settings of your AI program.");
    }
    LUILibrary::Tooltip("For other AI programs that know the Model Context Protocol");
}

void MAssistantTool::DrawNow()
{
    if (!Work.IsValid())
    {
        return;
    }
    const FAssistantCall& Call = Work->GetCall();
    LUILibrary::Badge("Running", EUITone::Special);
    LUILibrary::SameLine();
    LUILibrary::Text(Call.Request);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Stop", EUIIcon::Square));
    const bool bStop = LUILibrary::Button("Stop", EUIButton::Outline, EUIIcon::Square);
    LUILibrary::Tooltip("End this request before its next command. What it changed so far stays, and can be undone");
    LUILibrary::Text(FString::Format("{} \xC2\xB7 {:.0f} s", Work->GetStatus(), Work->GetSeconds()), EUITone::Muted);
    LUILibrary::Space();
    if (bStop)
    {
        StopWork("The person stopped this. Ask them before you try again.");
    }
}

bool MAssistantTool::IsShown(const FAssistantCall& Call) const
{
    return Filter == 0 || (Filter == 1 ? Call.bChanges : !Call.bWorked);
}

void MAssistantTool::DrawCalls()
{
    LUILibrary::SectionLabel("Activity");
    DrawNow();
    if (Calls.IsEmpty() && Work.IsValid())
    {
        return;
    }
    if (Calls.IsEmpty())
    {
        LUILibrary::TextWrapped("Nothing yet. What AI programs do in this project shows here.", EUITone::Muted);
        return;
    }
    static constexpr FStringView Filters[] = {"All", "Changes", "Problems"};
    static constexpr FStringView Tips[] = {"Everything that was asked", "What ran commands that can change something", "What went wrong, was refused or was stopped"};
    LUILibrary::Segmented("Assistants.Filter", Filters, Filter, Tips);
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Time", 64.0f), FUIColumn::Fixed("Program", 100.0f), FUIColumn::Fixed("", 66.0f),
        FUIColumn::Stretched("What"), FUIColumn::Fixed("Took", 54.0f)};
    const bool bOneOpen = Calls.IsValidIndex(OpenCall) && IsShown(Calls[OpenCall]);
    const float Height = LUILibrary::GetAvailableSize().Y * (bOneOpen ? 0.45f : 1.0f);
    if (LUILibrary::BeginTable("Assistants.Calls", Columns, Height, true))
    {
        for (int32 Index = Calls.Num() - 1; Index >= 0; --Index)
        {
            if (IsShown(Calls[Index]))
            {
                DrawCall(Index);
            }
        }
        LUILibrary::EndTable();
    }
    if (bOneOpen && Calls.IsValidIndex(OpenCall))
    {
        DrawOpenCall(Calls[OpenCall]);
    }
}

void MAssistantTool::DrawCall(int32 Index)
{
    const FAssistantCall& Call = Calls[Index];
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(FString::Format("Call{}", Index), OpenCall == Index))
    {
        OpenCall = OpenCall == Index ? IndexNone : Index;
    }
    LUILibrary::Text(Call.Time, EUITone::Muted);
    LUILibrary::TableColumn();
    LUILibrary::Text(Call.Client.IsEmpty() ? FStringView("unknown") : Call.Client.View(), EUITone::Muted);
    LUILibrary::TableColumn();
    if (Call.bStopped)
    {
        LUILibrary::Badge("Stopped", EUITone::Warning);
    }
    else if (!Call.bWorked)
    {
        LUILibrary::Badge("Problem", EUITone::Error);
    }
    else if (!Call.UndoTimes.IsEmpty())
    {
        LUILibrary::Badge("Edited", EUITone::Special);
    }
    else
    {
        LUILibrary::Badge(Call.bChanges ? "Ran" : "Read", Call.bChanges ? EUITone::Accent : EUITone::Muted);
    }
    LUILibrary::TableColumn();
    LUILibrary::Text(Call.Request);
    LUILibrary::TableColumn();
    LUILibrary::Text(Call.Seconds < 0.1 ? FString("< 0.1 s") : FString::Format("{:.1f} s", Call.Seconds), EUITone::Muted);
}

void MAssistantTool::DrawOpenCall(const FAssistantCall& Call)
{
    const EAssistantUndo Undo = LAssistantUndoLibrary::GetState(Editor.GetTransactions(), Call.UndoTimes);
    const int32 UndoCount = Call.UndoTimes.Num();
    bool bUndo = false;
    if (Undo != EAssistantUndo::Nothing)
    {
        const bool bReady = Undo == EAssistantUndo::Ready && Editor.GetCommands().CanRun("edit.undo");
        {
            const MUIDisabledScope Disabled(!bReady);
            bUndo = LUILibrary::Button("Undo This", EUIButton::Outline, EUIIcon::Undo);
        }
        LUILibrary::Tooltip(bReady ? "Take back what this request changed in the scene"
            : Undo == EAssistantUndo::Covered ? "Something was changed after it. Undo that first, in Edit > Undo History"
                                              : "Stop the game to undo");
    }
    LUILibrary::BeginLog("Assistants.Answer", LUILibrary::GetAvailableSize());
    static constexpr FStringView Notes[] = {"  (did not run)", "", "  (failed)", "  (taken back)"};
    static constexpr EUITone Tones[] = {EUITone::Faint, EUITone::Code, EUITone::Error, EUITone::Warning};
    for (const FAssistantStep& Step : Call.Steps)
    {
        const int32 State = static_cast<int32>(Step.State);
        LUILibrary::LogLine(FString::Format("> {}{}", Step.Line, Notes[State]), Tones[State]);
    }
    if (!Call.Steps.IsEmpty())
    {
        LUILibrary::LogLine("");
    }
    for (const FString& Line : Call.Answer.Split("\n"))
    {
        LUILibrary::LogLine(Line);
    }
    LUILibrary::EndLog(false);
    for (int32 Index = 0; bUndo && Index < UndoCount; ++Index)
    {
        (void)Editor.RunCommand("edit.undo");
    }
}

void MAssistantTool::DrawStatusItem()
{
    if (Access == EAssistantAccess::Off)
    {
        return;
    }
    LUILibrary::SameLine(10.0f);
    const bool bLit = AnsweredAt != 0 && LSystemLibrary::GetSecondsSince(AnsweredAt) < LitSeconds;
    const FString Label = FString::Format("AI: {}", LAssistantAccessLibrary::Names[static_cast<int32>(Access)]);
    const FUIChipColors Colors = LUIStylesLibrary::GetChipColors(LUILibrary::GetStyle(), bLit || Work.IsValid() ? EUITone::Special : Access == EAssistantAccess::Full ? EUITone::Warning : EUITone::Muted);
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
    const FStringView Meaning = Access == EAssistantAccess::Full ? "AI programs can change this project" : "AI programs can look into this project";
    LUILibrary::Tooltip(Work.IsValid() ? FString::Format("{}\nNow: {}", Meaning, Work->GetCall().Request)
        : Calls.IsEmpty() ? FString(Meaning) : FString::Format("{}\nLast: {} at {}", Meaning, Calls.Last().Request, Calls.Last().Time));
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
