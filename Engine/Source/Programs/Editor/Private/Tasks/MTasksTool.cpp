#include "Tasks/MTasksTool.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/MUIContext.h"

MTasksTool::MTasksTool(MEditor& InEditor)
    : MEditorTool(InEditor.GetApplication().GetUI().GetPanels()), Editor(InEditor)
{
    FEditorTasks::Register(Editor);
}

MTasksTool::~MTasksTool()
{
    FEditorTasks::CancelAll(Data);
}

void MTasksTool::Update()
{
    FEditorTasks::Update(Editor);
}
