#include "ProblemsPanel/UI/SProblemsPanel.h"

#include "ProblemsPanel/Library/FProblems.h"

#include "MEditor.h"
#include "UI/Widgets/SUI.h"

SProblemsPanel::SProblemsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SProblemsPanel::Draw()
{
    const TArray<FProblemView> Problems = FProblems::GetViews(Editor);
    if (Problems.IsEmpty())
    {
        SUI::Text("No problems.", EUITone::Faint);
        return;
    }
    for (const FProblemView& Problem : Problems)
    {
        SUI::Icon(EUIIcon::TriangleAlert, EUITone::Warning);
        SUI::SameLine();
        SUI::TextInFont(Problem.Name, EUIFont::Strong);
        SUI::SameLine(4.0f);
        SUI::Text(Problem.Detail, EUITone::Muted);
        SUI::SameLine();
        if (SUI::Button(FString::Format("Select Entity##Problem{}", Problem.Index), EUIButton::Ghost))
        {
            FProblems::Select(Editor, Problem.Index);
        }
        SUI::Tooltip(FString::Format("Select Entity\nSelects {} so you can fix it.", Problem.Name));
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
            SUI::Tooltip(FString::Format("{}\nFixes it with the command {}", Problem.FixLabel, Problem.FixLine));
        }
    }
}
