#include "Editor/DebugDrawPanel/Tools/MDebugDrawTool.h"

#include "Editor/Objects/MEditor.h"

MDebugDrawTool::MDebugDrawTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::DebugDraw, "Debug Draw");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::Eye;
    Panel.DefaultDock = EUIDock::Right;
    Panel.DefaultSize = FVector2(300.0f, 460.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}
