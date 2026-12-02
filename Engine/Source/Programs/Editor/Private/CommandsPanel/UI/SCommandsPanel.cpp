#include "CommandsPanel/UI/SCommandsPanel.h"

#include "CommandsPanel/Library/FRecentCommands.h"

#include "Application/MApplication.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Profiling/Library/FTrace.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"

static constexpr FStringView CommandsPanelId = "Agent.Commands";

SCommandsPanel::SCommandsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SCommandsPanel::Start()
{
    // Its tab counts the runs since it last showed
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(CommandsPanelId),
        .Title = "Commands",
        .Group = "Scene",
        .Icon = EUIIcon::Terminal,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
        .GetCount = [this]()
        {
            return FRecentCommands::CountNew(Data, Editor);
        },
    });
}

void SCommandsPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(CommandsPanelId);
}

void SCommandsPanel::Draw()
{
    // The newest first: when, who, the command, what it did
    const TArray<FCommandRunView> Runs = FRecentCommands::GetRuns(Editor);
    const FUIColumn Columns[] = {
        {.Label = "When", .Width = 56.0f},
        {.Label = "Who", .Width = 70.0f},
        {.Label = "Command", .Width = 0.0f},
        {.Label = "Result", .Width = 0.0f},
    };
    if (SUI::BeginTable("Commands.Runs", Columns, SUI::GetAvailableSize().Y - SUI::GetLineHeight(EUIFont::Small) - SUI::Scaled(8.0f), false))
    {
        for (const FCommandRunView& Run : Runs)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(Run.Age, EUIFont::MonoSmall, EUITone::Faint);
            SUI::TableColumn();
            SUI::Tag(Run.Who, Run.WhoTone);
            SUI::TableColumn();
            SUI::TextInFont(Run.Line, EUIFont::MonoSmall, EUITone::Normal);
            SUI::TableColumn();
            SUI::TextInFont(Run.Result, EUIFont::Small, Run.ResultTone);
        }
        SUI::EndTable();
    }
    if (Runs.IsEmpty())
    {
        SUI::TextInFont("No command ran yet.", EUIFont::Small, EUITone::Faint);
    }
    FRecentCommands::MarkSeen(Data, Editor);
    SUI::TextInFont("Every change is a command, whoever made it.", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Full History \xE2\x80\xBA", EUIButton::Ghost))
    {
        FRecentCommands::ShowHistory(Editor);
    }
}
