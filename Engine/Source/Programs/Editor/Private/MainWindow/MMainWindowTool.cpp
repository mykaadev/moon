#include "MainWindow/MMainWindowTool.h"

#include "MEditor.h"

MMainWindowTool::MMainWindowTool(MEditor& InEditor)
    : MEditorTool(InEditor), Toolbar(InEditor)
{
}

void MMainWindowTool::DrawOverlay()
{
    Toolbar.Draw();
}
