#include "Editor/MainWindow/Tools/MMainWindowTool.h"

#include "Editor/Objects/MEditor.h"

MMainWindowTool::MMainWindowTool(MEditor& InEditor)
    : MEditorTool(InEditor), Toolbar(InEditor)
{
}

void MMainWindowTool::DrawOverlay()
{
    Toolbar.Draw();
}
