#include "ProblemsPanel/UI/SProblemsPanel.h"

#include "ProblemsPanel/Library/FProblems.h"

#include "Application/MApplication.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Panels/FEditorPanels.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

SProblemsPanel::SProblemsPanel(MEditor& InEditor)
    : SEditorPanel(InEditor), Editor(InEditor)
{
}

TArray<FUIPanelDesc> SProblemsPanel::MakeTabs()
{
    // Its tab counts the problems
    return {FUIPanelDesc{
        .Id = FEditorPanels::Problems,
        .Title = "Problems",
        .Group = FString(FEditorMenus::Scene.GetText()),
        .MenuOrder = 50,
        .Icon = EUIIcon::TriangleAlert,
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
    }};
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
