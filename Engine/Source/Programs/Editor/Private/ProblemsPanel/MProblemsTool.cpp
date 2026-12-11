#include "ProblemsPanel/MProblemsTool.h"

#include "MEditor.h"
#include "ProblemsPanel/Library/FProblems.h"
#include "UI/Data/FUIPanelGroups.h"

MProblemsTool::MProblemsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Panel(InEditor)
{
    // Its tab counts the problems
    RegisterPanel({
        .Id = FEditorPanels::Problems,
        .Title = "Problems",
        .Group = FUIPanelGroups::Scene,
        .bMainSection = true,
        .MenuOrder = 50,
        .Icon = EUIIcon::TriangleAlert,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        Panel.Draw();
    },
        .GetCount = [&InEditor]()
    {
        return FProblems::Count(InEditor);
    },
    });
}
