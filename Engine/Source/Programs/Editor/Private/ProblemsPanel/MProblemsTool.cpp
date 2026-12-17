#include "ProblemsPanel/MProblemsTool.h"

#include "MEditor.h"
#include "ProblemsPanel/Library/FProblems.h"
#include "UI/Data/FUIPanelGroups.h"

MProblemsTool::MProblemsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Panel(InEditor)
{
    // Its tab counts the problems
    FUIPanelDesc ProblemsPanel(FEditorPanels::Problems, "Problems");
    ProblemsPanel.Group = FUIPanelGroups::Scene;
    ProblemsPanel.bMainSection = true;
    ProblemsPanel.MenuOrder = 50;
    ProblemsPanel.Icon = EUIIcon::TriangleAlert;
    ProblemsPanel.DefaultDock = EUIDock::Bottom;
    ProblemsPanel.bOpenByDefault = true;
    ProblemsPanel.Draw = [this]()
    {
        Panel.Draw();
    };
    ProblemsPanel.GetCount = [&InEditor]()
    {
        return FProblems::Count(InEditor);
    };
    RegisterPanel(MoveTemp(ProblemsPanel));
}
