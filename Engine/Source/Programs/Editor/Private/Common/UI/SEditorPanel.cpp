#include "Common/UI/SEditorPanel.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "UI/MUIContext.h"

void SEditorPanel::Start()
{
    OnStart();
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    for (FUIPanelDesc& Tab : MakeTabs())
    {
        TabIds.Add(Tab.Id);
        Panels.Register(MoveTemp(Tab));
    }
}

void SEditorPanel::Stop()
{
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    for (const FString& Id : TabIds)
    {
        Panels.Unregister(Id);
    }
    TabIds.SetNum(0);
    OnStop();
}
