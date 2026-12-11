#include "Scripts/MScriptsTool.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "Scripts/Library/FEditorScripts.h"
#include "UI/MUIContext.h"

MScriptsTool::MScriptsTool(MEditor& InEditor)
    : MEditorTool(InEditor.GetApplication().GetUI().GetPanels()), Editor(InEditor)
{
    FEditorScripts::Register(Editor);
}

void MScriptsTool::Update()
{
    FEditorScripts::Update(Editor);
}
