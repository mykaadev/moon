#include "SceneDialogs/MSceneDialogsTool.h"

#include "MEditor.h"

MSceneDialogsTool::MSceneDialogsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Dialogs(InEditor)
{
}

void MSceneDialogsTool::DrawOverlay()
{
    Dialogs.Draw();
}
