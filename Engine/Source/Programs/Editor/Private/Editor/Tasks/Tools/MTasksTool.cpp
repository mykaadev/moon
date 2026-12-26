#include "Editor/Tasks/Tools/MTasksTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"

MTasksTool::MTasksTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LEditorTasksLibrary::RegisterCommands(*this, Editor);
}

MTasksTool::~MTasksTool()
{
    LEditorTasksLibrary::CancelAll(Data);
}

void MTasksTool::Update()
{
    LEditorTasksLibrary::Update(Editor);
}
