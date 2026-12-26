#include "Editor/Scripts/Tools/MScriptsTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/Scripts/Libraries/LEditorScriptsLibrary.h"

MScriptsTool::MScriptsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LEditorScriptsLibrary::RegisterCommands(*this, Editor);
}

void MScriptsTool::Update()
{
    LEditorScriptsLibrary::Update(Editor);
}
