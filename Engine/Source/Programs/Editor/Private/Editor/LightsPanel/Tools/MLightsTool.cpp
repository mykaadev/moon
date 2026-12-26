#include "Editor/LightsPanel/Tools/MLightsTool.h"

#include "Editor/Objects/MEditor.h"

MLightsTool::MLightsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::Lights, "Lights");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Star;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(820.0f, 360.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}
