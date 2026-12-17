#include "Tasks/MTasksTool.h"

#include "MEditor.h"
#include "Tasks/Library/FEditorTasks.h"

MTasksTool::MTasksTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FEditorTasks::RegisterCommands(*this, Editor);
}

MTasksTool::~MTasksTool()
{
    FEditorTasks::CancelAll(Data);
}

void MTasksTool::Update()
{
    FEditorTasks::Update(Editor);
}
