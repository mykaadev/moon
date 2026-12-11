#include "Panels/MEditorTool.h"

#include "UI/MUIPanelRegistry.h"

MEditorTool::~MEditorTool()
{
    for (const FName Id : PanelIds)
    {
        Panels.Unregister(Id);
    }
}

void MEditorTool::RegisterPanel(FUIPanelDesc Desc)
{
    PanelIds.Add(Desc.Id);
    Panels.Register(MoveTemp(Desc));
}
