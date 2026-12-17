#include "PlayChanges/MPlayChangesTool.h"

#include "MEditor.h"
#include "PlayChanges/Library/FPlayChanges.h"

MPlayChangesTool::MPlayChangesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FPlayChanges::RegisterCommands(*this, Editor);
}

void MPlayChangesTool::Update()
{
    FPlayChanges::Update(Editor);
}
