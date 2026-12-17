#include "Panels/MEditorTool.h"

#include "Application/MApplication.h"
#include "Commands/MCommands.h"
#include "EditorContext/MEditorContext.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"

MEditorTool::MEditorTool(MEditorContext& InEditor)
    : Panels(InEditor.GetApplication().GetUI().GetPanels()), Commands(InEditor.GetCommands())
{
}

MEditorTool::~MEditorTool()
{
    for (const FString& Id : CommandIds)
    {
        Commands.Unregister(Id);
    }
    for (const FName Id : PanelIds)
    {
        Panels.Unregister(Id);
    }
}

void MEditorTool::RegisterCommand(FCommandDesc Desc)
{
    CommandIds.Add(Desc.Id);
    Commands.Register(MoveTemp(Desc));
}

void MEditorTool::RegisterPanel(FUIPanelDesc Desc)
{
    Desc.Id = Panels.KeepId(Desc.Id);
    PanelIds.Add(Desc.Id);
    Panels.Register(MoveTemp(Desc));
}

void MEditorTool::UnregisterPanel(FName Id)
{
    PanelIds.Remove(Id);
    Panels.Unregister(Id);
}
