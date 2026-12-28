#include "EditorFramework/Panels/Tools/MEditorTool.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

MEditorTool::MEditorTool(IEditorContext& InEditor)
    : Context(InEditor), Panels(InEditor.GetApplication().GetUI().GetPanels()), Commands(InEditor.GetCommands())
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

void MEditorTool::RegisterEditCommand(FCommandDesc Desc)
{
    Desc.RunsWhen = "while the game is stopped";
    Desc.CanRun = [this]()
    {
        return !Context.IsPlaying();
    };
    RegisterCommand(MoveTemp(Desc));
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
