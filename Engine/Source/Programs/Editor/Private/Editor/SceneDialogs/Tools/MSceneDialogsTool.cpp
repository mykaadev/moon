#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"

#include "Editor/Objects/MEditor.h"

MSceneDialogsTool::MSceneDialogsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Dialogs(InEditor)
{
}

void MSceneDialogsTool::DrawOverlay()
{
    Dialogs.Draw();
}
