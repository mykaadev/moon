#include "CommandsPanel.h"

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
            return FMath::Max(Editor.GetCommands().GetRecentRuns().Num() - SeenRuns, 0);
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
            SUI::TextInFont(FormatAge(Run.Time), EUIFont::MonoSmall, EUITone::Faint);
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
    SeenRuns = Runs.Num();
    SUI::TextInFont("Every change is a command, whoever made it.", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Full History \xE2\x80\xBA", EUIButton::Ghost))
    {
        Editor.GetApplication().GetUI().FocusPanel("Scene.History");
    }
}

FString SCommandsPanel::FormatAge(double Time)
{
    const double Seconds = static_cast<double>(FTrace::Now()) * 1.0e-9 - Time;
    if (Seconds < 60.0)
    {
        return FString("now");
    }
    if (Seconds < 3600.0)
    {
        return FString::Format("{} min", static_cast<int32>(Seconds / 60.0));
    }
    return FString::Format("{} h", static_cast<int32>(Seconds / 3600.0));
}
