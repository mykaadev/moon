#include "McpEditor/AssistantPanel/Widgets/WAssistantPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "McpEditor/AssistantPanel/Tools/MAssistantTool.h"
#include "McpEditor/Assistants/Libraries/LAssistantAccessLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantSetupLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantUndoLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

WAssistantPanelWidget::WAssistantPanelWidget(IEditorContext& InEditor, FAssistantData& InData, const MAssistantHost& InHost, MAssistantTool& InTool)
    : Editor(InEditor), Data(InData), Host(InHost), Tool(InTool)
{
}

void WAssistantPanelWidget::Draw()
{
    DrawAccess();
    if (Data.Access != EAssistantAccess::Off)
    {
        LUILibrary::Space();
        DrawSetup();
    }
    LUILibrary::Space();
    DrawCalls();
}

void WAssistantPanelWidget::DrawAccess()
{
    LUILibrary::TextWrapped("An AI program, such as Claude Code, can look into this open project, answer questions about it and, when you allow it, work in it.");
    LUILibrary::Space();
    static constexpr FStringView Tips[] = {"No program can connect", "It can look at everything and change nothing",
        "It can do what you can do with commands"};
    int32 Chosen = static_cast<int32>(Data.Access);
    if (LUILibrary::Segmented("Assistants.Access", LAssistantAccessLibrary::Names, Chosen, Tips))
    {
        Tool.SetAccess(static_cast<EAssistantAccess>(Chosen));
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
    LUILibrary::TextWrapped(Meanings[static_cast<int32>(Data.Access)], EUITone::Muted);
}

void WAssistantPanelWidget::DrawSetup()
{
    LUILibrary::SectionLabel("Connect a program");
    if (LUILibrary::Button("Copy Setup for Claude Code", EUIButton::Primary, EUIIcon::Copy))
    {
        LUILibrary::CopyToClipboard(LAssistantSetupLibrary::GetClaudeCodeLine(Data.ContentDirectory));
        LUILibrary::Notify(EUINotify::Success, "Copied. Paste it into a terminal and press Enter.");
    }
    LUILibrary::Tooltip("A line for the terminal that adds this project to Claude Code");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Copy as JSON", EUIButton::Secondary, EUIIcon::Copy))
    {
        LUILibrary::CopyToClipboard(LAssistantSetupLibrary::GetJson(Data.ContentDirectory));
        LUILibrary::Notify(EUINotify::Success, "Copied. Paste it into the settings of your AI program.");
    }
    LUILibrary::Tooltip("For other AI programs that know the Model Context Protocol");
}

void WAssistantPanelWidget::DrawNow()
{
    if (!Data.Work.IsValid())
    {
        return;
    }
    const FAssistantCall& Call = Data.Work->GetCall();
    LUILibrary::Badge("Running", EUITone::Special);
    LUILibrary::SameLine();
    LUILibrary::Text(Call.Request);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Stop", EUIIcon::Square));
    const bool bStop = LUILibrary::Button("Stop", EUIButton::Outline, EUIIcon::Square);
    LUILibrary::Tooltip("End this request before its next command. What it changed so far stays, and can be undone");
    LUILibrary::Text(FString::Format("{} \xC2\xB7 {:.0f} s", Data.Work->GetStatus(), Data.Work->GetSeconds()), EUITone::Muted);
    LUILibrary::Space();
    if (bStop)
    {
        Tool.StopWork("The person stopped this. Ask them before you try again.");
    }
}

bool WAssistantPanelWidget::IsShown(const FAssistantCall& Call) const
{
    return Filter == 0 || (Filter == 1 ? Call.bChanges : !Call.bWorked);
}

void WAssistantPanelWidget::DrawCalls()
{
    LUILibrary::SectionLabel("Activity");
    DrawNow();
    if (Data.Calls.IsEmpty() && Data.Work.IsValid())
    {
        return;
    }
    if (Data.Calls.IsEmpty())
    {
        LUILibrary::TextWrapped("Nothing yet. What AI programs do in this project shows here.", EUITone::Muted);
        return;
    }
    static constexpr FStringView Filters[] = {"All", "Changes", "Problems"};
    static constexpr FStringView Tips[] = {"Everything that was asked", "What ran commands that can change something", "What went wrong, was refused or was stopped"};
    LUILibrary::Segmented("Assistants.Filter", Filters, Filter, Tips);
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Time", 64.0f), FUIColumn::Fixed("Program", 100.0f), FUIColumn::Fixed("", 66.0f),
        FUIColumn::Stretched("What"), FUIColumn::Fixed("Took", 54.0f)};
    const bool bOneOpen = Data.Calls.IsValidIndex(Data.OpenCall) && IsShown(Data.Calls[Data.OpenCall]);
    const float Height = LUILibrary::GetAvailableSize().Y * (bOneOpen ? 0.45f : 1.0f);
    if (LUILibrary::BeginTable("Assistants.Calls", Columns, Height, true))
    {
        for (int32 Index = Data.Calls.Num() - 1; Index >= 0; --Index)
        {
            if (IsShown(Data.Calls[Index]))
            {
                DrawCall(Index);
            }
        }
        LUILibrary::EndTable();
    }
    if (bOneOpen && Data.Calls.IsValidIndex(Data.OpenCall))
    {
        DrawOpenCall(Data.Calls[Data.OpenCall]);
    }
}

void WAssistantPanelWidget::DrawCall(int32 Index)
{
    const FAssistantCall& Call = Data.Calls[Index];
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(FString::Format("Call{}", Index), Data.OpenCall == Index))
    {
        Data.OpenCall = Data.OpenCall == Index ? IndexNone : Index;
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

void WAssistantPanelWidget::DrawOpenCall(const FAssistantCall& Call)
{
    const TArray<MHistory*> Histories = Editor.GetHistories();
    const EAssistantUndo Undo = LAssistantUndoLibrary::GetState(Histories, Call.UndoTimes);
    bool bUndo = false;
    if (Undo != EAssistantUndo::Nothing)
    {
        const bool bReady = Undo == EAssistantUndo::Ready && !Editor.IsPlaying();
        {
            const MUIDisabledScope Disabled(!bReady);
            bUndo = LUILibrary::Button("Undo This", EUIButton::Outline, EUIIcon::Undo);
        }
        LUILibrary::Tooltip(bReady ? "Take back what this request changed"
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
    if (bUndo)
    {
        const TResult<void> Undone = LAssistantUndoLibrary::Undo(Histories, Call.UndoTimes);
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().PollSoon();
        if (Undone.IsError())
        {
            LUILibrary::Notify(EUINotify::Warning, Undone.GetError().Message);
        }
    }
}
