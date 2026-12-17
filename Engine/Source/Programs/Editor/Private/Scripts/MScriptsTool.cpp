#include "Scripts/MScriptsTool.h"

#include "MEditor.h"
#include "Scripts/Library/FEditorScripts.h"

MScriptsTool::MScriptsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FEditorScripts::RegisterCommands(*this, Editor);
}

void MScriptsTool::Update()
{
    FEditorScripts::Update(Editor);
}
