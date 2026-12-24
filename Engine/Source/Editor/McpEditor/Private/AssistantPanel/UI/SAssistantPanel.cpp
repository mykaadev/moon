#include "AssistantPanel/UI/SAssistantPanel.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Assistants/Library/FAssistantAccess.h"
#include "Assistants/Library/FAssistantCalls.h"
#include "Assistants/Library/FAssistantSetup.h"
#include "Assistants/Library/FAssistantUndo.h"
#include "Commands/MCommandArguments.h"
#include "EditorContext/MEditorContext.h"
#include "Misc/Library/FSystem.h"
#include "Platform/MWindow.h"
#include "Transactions/MTransactions.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

/** The argument that chooses the access for one run, such as -McpAccess=Read */
static constexpr FStringView AccessArgument = "McpAccess";

/** How long the chip stays lit after an answer, in seconds, so that a short one is seen */
static constexpr double LitSeconds = 1.0;

/** The menu of the chip in the status bar */
static constexpr FStringView ChipMenu = "Assistants.Chip";

SAssistantPanel::SAssistantPanel(MEditorContext& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
    , ContentDirectory(InEditor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory())
    , Host(ContentDirectory)
{
    const MApplication& Application = Editor.GetApplication();
    bOnlyNow = Application.IsAutomated();
    if (const TOptional<FString> Given = Application.GetCommandLine().GetValue(AccessArgument))
    {
        const TOptional<EAssistantAccess> Found = FAssistantAccess::Find(Given.GetValue());
        Access = Found.IsSet() ? Found.GetValue() : EAssistantAccess::Off;
        bOnlyNow = true;
    }
    else if (!bOnlyNow)
    {
        Access = FAssistantAccess::Load(ContentDirectory);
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

void SAssistantPanel::Update()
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
    const TOptional<double> Before = FAssistantUndo::FindLastChange(Editor.GetTransactions());
    const bool bEnded = Work->Update(
        Editor.GetApplication().IsLoading(), Editor.GetApplication().GetSubsystem<MWindow>().IsQueuedButtonHeld());

    // An older change shows after an undo, so only a newer one is of this request
    const TOptional<double> After = FAssistantUndo::FindLastChange(Editor.GetTransactions());
    if (After.IsSet() && (!Before.IsSet() || After.GetValue() > Before.GetValue()))
    {
        UndoTimes.Add(After.GetValue());
    }
    if (bEnded)
    {
        Host.Answer(FAssistantCalls::GetReply(Work->GetCall()));
        KeepCall(Work->GetCall());
        Work.Reset();
    }
}

void SAssistantPanel::StopWork(FStringView Reason)
{
    if (!Work.IsValid())
    {
        return;
    }
    Work->Stop(Reason);
    if (Host.IsWaiting())
    {
        Host.Answer(FAssistantCalls::GetReply(Work->GetCall()));
    }
    KeepCall(Work->GetCall());
    Work.Reset();
}

void SAssistantPanel::KeepCall(FAssistantCall Call)
{
    const FLocalTime Time = FSystem::ToLocalTime(FSystem::GetUnixSeconds());
    Call.Time = FString::Format("{:02}:{:02}:{:02}", Time.Hour, Time.Minute, Time.Second);
    Call.UndoTimes = MoveTemp(UndoTimes);
    UndoTimes.Clear();

    // The program has the pictures, and nothing that it held down stays down
    Call.Pictures.Clear();
    Editor.GetApplication().GetSubsystem<MWindow>().QueueReleases();
    AnsweredAt = FSystem::GetMonotonicNanoseconds();
    if (Calls.Num() == MaxCalls)
    {
        Calls.RemoveAt(0);
        OpenCall = OpenCall > 0 ? OpenCall - 1 : IndexNone;
    }
    Calls.Add(MoveTemp(Call));
}

void SAssistantPanel::SetAccess(EAssistantAccess InAccess)
{
    Access = InAccess;

    // What was asked for under the old choice ends here, and Off keeps the pipe closed, also when the choice cannot be written
    StopWork("The person changed what AI programs may do.");
    Host.Update(false);
    if (bOnlyNow)
    {
        return;
    }
    if (const TResult<void> Saved = FAssistantAccess::Save(ContentDirectory, Access); Saved.IsError())
    {
        SUI::Notify(EUINotify::Warning, FString::Format("The choice holds only until the editor closes. {}", Saved.GetError().Message));
    }
}

void SAssistantPanel::Draw()
{
    DrawAccess();
    if (Access != EAssistantAccess::Off)
    {
        SUI::Space();
        DrawSetup();
    }
    SUI::Space();
    DrawCalls();
}

void SAssistantPanel::DrawAccess()
{
    SUI::TextWrapped("An AI program, such as Claude Code, can look into this open project, answer questions about it and, when you allow it, work in it.");
    SUI::Space();
    static constexpr FStringView Tips[] = {"No program can connect", "It can look at everything and change nothing",
        "It can do what you can do with commands"};
    int32 Chosen = static_cast<int32>(Access);
    if (SUI::Segmented("Assistants.Access", FAssistantAccess::Names, Chosen, Tips))
    {
        SetAccess(static_cast<EAssistantAccess>(Chosen));
    }
    if (!Host.GetProblem().IsEmpty())
    {
        SUI::Message(EUITone::Warning, Host.GetProblem());
        return;
    }
    static constexpr FStringView Meanings[] = {"Off. No program can connect.",
        "Read. Programs that you start on this computer can see the entities, values, assets, settings and log of this project. What they "
        "read can go to the company behind the AI.",
        "Full. Programs that you start on this computer can also change this project as you can: its entities, its files, its settings and "
        "its builds. Edits of a scene are in Edit > Undo History. What they read can go to the company behind the AI."};
    SUI::TextWrapped(Meanings[static_cast<int32>(Access)], EUITone::Muted);
}

void SAssistantPanel::DrawSetup()
{
    SUI::SectionLabel("Connect a program");
    if (SUI::Button("Copy Setup for Claude Code", EUIButton::Primary, EUIIcon::Copy))
    {
        SUI::CopyToClipboard(FAssistantSetup::GetClaudeCodeLine(ContentDirectory));
        SUI::Notify(EUINotify::Success, "Copied. Paste it into a terminal and press Enter.");
    }
    SUI::Tooltip("A line for the terminal that adds this project to Claude Code");
    SUI::SameLine();
    if (SUI::Button("Copy as JSON", EUIButton::Secondary, EUIIcon::Copy))
    {
        SUI::CopyToClipboard(FAssistantSetup::GetJson(ContentDirectory));
        SUI::Notify(EUINotify::Success, "Copied. Paste it into the settings of your AI program.");
    }
    SUI::Tooltip("For other AI programs that know the Model Context Protocol");
}

void SAssistantPanel::DrawNow()
{
    if (!Work.IsValid())
    {
        return;
    }
    const FAssistantCall& Call = Work->GetCall();
    SUI::Badge("Running", EUITone::Special);
    SUI::SameLine();
    SUI::Text(Call.Request);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Stop", EUIIcon::Square));
    const bool bStop = SUI::Button("Stop", EUIButton::Outline, EUIIcon::Square);
    SUI::Tooltip("End this request before its next command. What it changed so far stays, and can be undone");
    SUI::Text(FString::Format("{} \xC2\xB7 {:.0f} s", Work->GetStatus(), Work->GetSeconds()), EUITone::Muted);
    SUI::Space();
    if (bStop)
    {
        StopWork("The person stopped this. Ask them before you try again.");
    }
}

bool SAssistantPanel::IsShown(const FAssistantCall& Call) const
{
    return Filter == 0 || (Filter == 1 ? Call.bChanges : !Call.bWorked);
}

void SAssistantPanel::DrawCalls()
{
    SUI::SectionLabel("Activity");
    DrawNow();
    if (Calls.IsEmpty() && Work.IsValid())
    {
        return;
    }
    if (Calls.IsEmpty())
    {
        SUI::TextWrapped("Nothing yet. What AI programs do in this project shows here.", EUITone::Muted);
        return;
    }
    static constexpr FStringView Filters[] = {"All", "Changes", "Problems"};
    static constexpr FStringView Tips[] = {"Everything that was asked", "What ran commands that can change something", "What went wrong, was refused or was stopped"};
    SUI::Segmented("Assistants.Filter", Filters, Filter, Tips);
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Time", 64.0f), FUIColumn::Fixed("Program", 100.0f), FUIColumn::Fixed("", 66.0f),
        FUIColumn::Stretched("What"), FUIColumn::Fixed("Took", 54.0f)};
    const bool bOneOpen = Calls.IsValidIndex(OpenCall) && IsShown(Calls[OpenCall]);
    const float Height = SUI::GetAvailableSize().Y * (bOneOpen ? 0.45f : 1.0f);
    if (SUI::BeginTable("Assistants.Calls", Columns, Height, true))
    {
        for (int32 Index = Calls.Num() - 1; Index >= 0; --Index)
        {
            if (IsShown(Calls[Index]))
            {
                DrawCall(Index);
            }
        }
        SUI::EndTable();
    }
    if (bOneOpen && Calls.IsValidIndex(OpenCall))
    {
        DrawOpenCall(Calls[OpenCall]);
    }
}

void SAssistantPanel::DrawCall(int32 Index)
{
    const FAssistantCall& Call = Calls[Index];
    SUI::TableRow();
    SUI::TableColumn();
    if (SUI::SelectableRow(FString::Format("Call{}", Index), OpenCall == Index))
    {
        OpenCall = OpenCall == Index ? IndexNone : Index;
    }
    SUI::Text(Call.Time, EUITone::Muted);
    SUI::TableColumn();
    SUI::Text(Call.Client.IsEmpty() ? FStringView("unknown") : Call.Client.View(), EUITone::Muted);
    SUI::TableColumn();
    if (Call.bStopped)
    {
        SUI::Badge("Stopped", EUITone::Warning);
    }
    else if (!Call.bWorked)
    {
        SUI::Badge("Problem", EUITone::Error);
    }
    else if (!Call.UndoTimes.IsEmpty())
    {
        SUI::Badge("Edited", EUITone::Special);
    }
    else
    {
        SUI::Badge(Call.bChanges ? "Ran" : "Read", Call.bChanges ? EUITone::Accent : EUITone::Muted);
    }
    SUI::TableColumn();
    SUI::Text(Call.Request);
    SUI::TableColumn();
    SUI::Text(Call.Seconds < 0.1 ? FString("< 0.1 s") : FString::Format("{:.1f} s", Call.Seconds), EUITone::Muted);
}

void SAssistantPanel::DrawOpenCall(const FAssistantCall& Call)
{
    const EAssistantUndo Undo = FAssistantUndo::GetState(Editor.GetTransactions(), Call.UndoTimes);
    const int32 UndoCount = Call.UndoTimes.Num();
    bool bUndo = false;
    if (Undo != EAssistantUndo::Nothing)
    {
        const bool bReady = Undo == EAssistantUndo::Ready && Editor.GetCommands().CanRun("edit.undo");
        {
            const SUIDisabledScope Disabled(!bReady);
            bUndo = SUI::Button("Undo This", EUIButton::Outline, EUIIcon::Undo);
        }
        SUI::Tooltip(bReady ? "Take back what this request changed in the scene"
            : Undo == EAssistantUndo::Covered ? "Something was changed after it. Undo that first, in Edit > Undo History"
                                              : "Stop the game to undo");
    }
    SUI::BeginLog("Assistants.Answer", SUI::GetAvailableSize());
    static constexpr FStringView Notes[] = {"  (did not run)", "", "  (failed)", "  (taken back)"};
    static constexpr EUITone Tones[] = {EUITone::Faint, EUITone::Code, EUITone::Error, EUITone::Warning};
    for (const FAssistantStep& Step : Call.Steps)
    {
        const int32 State = static_cast<int32>(Step.State);
        SUI::LogLine(FString::Format("> {}{}", Step.Line, Notes[State]), Tones[State]);
    }
    if (!Call.Steps.IsEmpty())
    {
        SUI::LogLine("");
    }
    for (const FString& Line : Call.Answer.Split("\n"))
    {
        SUI::LogLine(Line);
    }
    SUI::EndLog(false);
    for (int32 Index = 0; bUndo && Index < UndoCount; ++Index)
    {
        (void)Editor.RunCommand("edit.undo");
    }
}

void SAssistantPanel::DrawStatusItem()
{
    if (Access == EAssistantAccess::Off)
    {
        return;
    }
    SUI::SameLine(10.0f);
    const bool bLit = AnsweredAt != 0 && FSystem::GetSecondsSince(AnsweredAt) < LitSeconds;
    const FString Label = FString::Format("AI: {}", FAssistantAccess::Names[static_cast<int32>(Access)]);
    const FUIChipColors Colors = FUIStyles::GetChipColors(SUI::GetStyle(), bLit || Work.IsValid() ? EUITone::Special : Access == EAssistantAccess::Full ? EUITone::Warning : EUITone::Muted);
    const float LineHeight = SUI::GetLineHeight(EUIFont::Small);
    {
        const SUIFontScope Font(EUIFont::Small);
        const SUICanvas Canvas("Assistants.Status", FVector2(SUI::MeasureText(Label, EUIFont::Small) + SUI::Scaled(14.0f), LineHeight + SUI::Scaled(3.0f)));
        const FVector2 Size = Canvas.GetSize();
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Background, SUI::Scaled(3.0f));
        Canvas.Text(FVector2(SUI::Scaled(7.0f), (Size.Y - LineHeight) * 0.5f), Label, Colors.Text);
        if (Canvas.WasClicked())
        {
            SUI::OpenPopupMenu(ChipMenu);
        }
    }
    const FStringView Meaning = Access == EAssistantAccess::Full ? "AI programs can change this project" : "AI programs can look into this project";
    SUI::Tooltip(Work.IsValid() ? FString::Format("{}\nNow: {}", Meaning, Work->GetCall().Request)
        : Calls.IsEmpty() ? FString(Meaning) : FString::Format("{}\nLast: {} at {}", Meaning, Calls.Last().Request, Calls.Last().Time));
    if (SUI::BeginPopupMenu(ChipMenu))
    {
        if (SUI::MenuItem("Open AI Assistants"))
        {
            (void)Editor.RunCommand("panel.show", MCommandArguments().SetArgument("panel", ToolId.GetText()));
        }
        if (SUI::MenuItem("Turn Off"))
        {
            SetAccess(EAssistantAccess::Off);
        }
        SUI::EndPopupMenu();
    }
}
