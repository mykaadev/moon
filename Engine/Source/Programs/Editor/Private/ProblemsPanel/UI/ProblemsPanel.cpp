#include "ProblemsPanel/UI/ProblemsPanel.h"

#include "ProblemsPanel/Library/Problems.h"

#include "Application/Application.h"
#include "Commands.h"
#include "Editor.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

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
            return FProblems::Get(Editor).Num();
        },
    });
}

void SProblemsPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(ProblemsPanelId);
}

void SProblemsPanel::Draw()
{
    const TArray<FSceneProblem> Found = FProblems::Get(Editor);
    if (Found.IsEmpty())
    {
        SUI::Message(EUITone::Ok, "No problems: every reference points at something that exists.");
        return;
    }
    for (int32 Index = 0; Index < Found.Num(); ++Index)
    {
        const FSceneProblem& Problem = Found[Index];
        if (!Problem.Entity.IsValid())
        {
            continue;
        }
        SUI::Icon(EUIIcon::Warning, EUITone::Warning);
        SUI::SameLine();
        SUI::TextInFont(Problem.Entity.GetName(), EUIFont::Strong);
        SUI::SameLine(4.0f);
        SUI::Text(FString::Format("\xC2\xB7 {} {}", Problem.Path, Problem.Message), EUITone::Muted);
        SUI::SameLine();
        if (SUI::Button(FString::Format("Select##Problem{}", Index), EUIButton::Ghost))
        {
            FProblems::Select(Editor, Problem);
        }
        if (!Problem.FixLine.IsEmpty())
        {
            SUI::SameLine();
            if (SUI::Button(FString::Format("{}##Problem{}", Problem.FixLabel, Index), EUIButton::Outline))
            {
                if (const TOptional<FString> Error = FProblems::Fix(Editor, Problem))
                {
                    SUI::Notify(EUINotify::Warning, Error.GetValue());
                }
            }
            SUI::Tooltip(Problem.FixLine);
        }
    }
}
