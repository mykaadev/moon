#include "Editor/DetailsPanel/Tools/MDetailsTool.h"

#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

MDetailsTool::MDetailsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor, Data)
{
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::Details, "Details");
    Panel.bSceneOnly = true;
    Panel.OldIds = {"Level.Details", "Scene.WorldSettings", "Level.WorldSettings"};
    Panel.Group = FUIPanelGroups::Scene;
    Panel.bMainSection = true;
    Panel.MenuOrder = 30;
    Panel.Icon = EUIIcon::Settings;
    Panel.DefaultDock = EUIDock::RightBottom;
    Panel.bOpenByDefault = true;
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void MDetailsTool::OpenAddMenu()
{
    Data.bOpenAddMenu = true;
}
