#include "ProblemsPanel/UI/SProblemsPanel.h"

#include "ProblemsPanel/Library/FProblems.h"

#include "Application/MApplication.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"

static constexpr FStringView ProblemsPanelId = "Debug.Problems";

SProblemsPanel::SProblemsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SProblemsPanel::Start()
{
    // Its tab counts the problems
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(ProblemsPanelId),
        .Title = "Problems",
        .Group = "Scene",
        .Icon = EUIIcon::Warning,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
        .GetCount = [this]()
        {
            return FProblems::Count(Editor);
        },
    });
}

void SProblemsPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(ProblemsPanelId);
}

void SProblemsPanel::Draw()
{
    const TArray<FProblemView> Problems = FProblems::GetViews(Editor);
    if (Problems.IsEmpty())
    {
        SUI::Message(EUITone::Ok, "No problems: every reference points at something that exists.");
        return;
    }
    for (const FProblemView& Problem : Problems)
    {
        SUI::Icon(EUIIcon::Warning, EUITone::Warning);
        SUI::SameLine();
        SUI::TextInFont(Problem.Name, EUIFont::Strong);
        SUI::SameLine(4.0f);
        SUI::Text(Problem.Detail, EUITone::Muted);
        SUI::SameLine();
        if (SUI::Button(FString::Format("Select##Problem{}", Problem.Index), EUIButton::Ghost))
        {
            FProblems::Select(Editor, Problem.Index);
        }
        if (!Problem.FixLine.IsEmpty())
        {
            SUI::SameLine();
            if (SUI::Button(FString::Format("{}##Problem{}", Problem.FixLabel, Problem.Index), EUIButton::Outline))
            {
                if (const TOptional<FString> Error = FProblems::Fix(Editor, Problem.Index))
                {
                    SUI::Notify(EUINotify::Warning, Error.GetValue());
                }
            }
            SUI::Tooltip(Problem.FixLine);
        }
    }
}
