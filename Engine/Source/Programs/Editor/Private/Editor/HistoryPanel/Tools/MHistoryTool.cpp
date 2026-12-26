#include "Editor/HistoryPanel/Tools/MHistoryTool.h"

#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

MHistoryTool::MHistoryTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc HistoryPanel(FEditorPanels::History, "History");
    HistoryPanel.OldIds = {"Level.History"};
    HistoryPanel.Group = FUIPanelGroups::Scene;
    HistoryPanel.bMainSection = true;
    HistoryPanel.bListed = false;
    HistoryPanel.Icon = EUIIcon::History;
    HistoryPanel.DefaultDock = EUIDock::RightBottom;
    HistoryPanel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(HistoryPanel));
}
