#include "CommandsPanel/UI/CommandsPanel.h"

#include "Common/Library/EditorText.h"
#include "CommandsPanel/Library/RecentCommands.h"

#include "Application/Application.h"
#include "Commands.h"
#include "Editor.h"
#include "Profiling/Trace.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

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
    const TArray<FCommandRecord>& Runs = Editor.GetCommands().GetRecentRuns();
    const FUIColumn Columns[] = {
        {.Label = "When", .Width = 56.0f},
        {.Label = "Who", .Width = 70.0f},
        {.Label = "Command", .Width = 0.0f},
        {.Label = "Result", .Width = 0.0f},
    };
    if (SUI::BeginTable("Commands.Runs", Columns, SUI::GetAvailableSize().Y - SUI::GetLineHeight(EUIFont::Small) - SUI::Scaled(8.0f), false))
    {
        for (int32 Index = Runs.Num() - 1; Index >= 0; --Index)
        {
            const FCommandRecord& Run = Runs[Index];
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(FEditorText::FormatAge(Run.Time), EUIFont::MonoSmall, EUITone::Faint);
            SUI::TableColumn();
            SUI::Tag(Run.Source == EChangeSource::Console ? FStringView("Console") : FStringView("You"), Run.Source == EChangeSource::Console ? EUITone::Prefab : EUITone::Accent);
            SUI::TableColumn();
            SUI::TextInFont(Run.Line, EUIFont::MonoSmall, EUITone::Normal);
            SUI::TableColumn();
            SUI::TextInFont(Run.Result, EUIFont::Small, Run.bSucceeded ? EUITone::Muted : EUITone::Error);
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
        Editor.GetApplication().GetUI().FocusPanel("Scene.History");
    }
}
