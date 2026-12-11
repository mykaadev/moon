#include "Panels/UI/SEditorPanel.h"

#include "Application/MApplication.h"
#include "EditorContext/MEditorContext.h"
#include "UI/MUIContext.h"

void SEditorPanel::Start()
{
    OnStart();
    MUIPanelRegistry& Panels = EditorContext.GetApplication().GetUI().GetPanels();
    for (FUIPanelDesc& Tab : MakeTabs())
    {
        TabIds.Add(Tab.Id);
        Panels.Register(MoveTemp(Tab));
    }
}

void SEditorPanel::Stop()
{
    MUIPanelRegistry& Panels = EditorContext.GetApplication().GetUI().GetPanels();
    for (const FString& Id : TabIds)
    {
        Panels.Unregister(Id);
    }
    TabIds.SetNum(0);
    OnStop();
}
