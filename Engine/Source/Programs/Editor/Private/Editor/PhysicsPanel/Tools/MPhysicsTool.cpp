#include "Editor/PhysicsPanel/Tools/MPhysicsTool.h"

#include "Editor/Objects/MEditor.h"

MPhysicsTool::MPhysicsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::Physics, "Physics");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::Move;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(820.0f, 360.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}
