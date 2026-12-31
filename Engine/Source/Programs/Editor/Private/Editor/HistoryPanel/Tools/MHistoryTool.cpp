#include "Editor/HistoryPanel/Tools/MHistoryTool.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"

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
    HistoryPanel.DefaultSize = FVector2(480.0f, 420.0f);
    HistoryPanel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(HistoryPanel));

    FCommandDesc HistoryCommand("edit.history", "Undo History");
    HistoryCommand.Category = "Edit";
    HistoryCommand.Description = "Shows every change of the document in front, to go back to one.";
    HistoryCommand.Shortcut = "Ctrl H";
    HistoryCommand.Run = [&InEditor](const FCommandArguments&)
    {
        InEditor.GetApplication().GetUI().FocusPanel(FEditorPanels::History);
        return FCommandResult();
    };
    RegisterCommand(MoveTemp(HistoryCommand));
}
