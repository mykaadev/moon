#include "Editor/PrefabInstancesPanel/Tools/MPrefabInstancesTool.h"

#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

MPrefabInstancesTool::MPrefabInstancesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc InstancesPanel(FEditorPanels::PrefabInstances, "Prefab Instances");
    InstancesPanel.Group = FUIPanelGroups::Scene;
    InstancesPanel.bMainSection = true;
    InstancesPanel.bListed = false;
    InstancesPanel.Icon = EUIIcon::Layers;
    InstancesPanel.DefaultDock = EUIDock::Bottom;
    InstancesPanel.DefaultSize = FVector2(820.0f, 360.0f);
    InstancesPanel.bOpenByDefault = false;
    InstancesPanel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(InstancesPanel));
}
