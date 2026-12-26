#include "Editor/Builds/Tools/MShareGameTool.h"

#include "Editor/Objects/MEditor.h"

MShareGameTool::MShareGameTool(MEditor& InEditor)
    : MEditorTool(InEditor), Widget(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::ShareGame, "Zip Project");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Package;
    Panel.DefaultSize = FVector2(720.0f, 380.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}
