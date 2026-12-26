#include "Editor/PlayChanges/Tools/MPlayChangesTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/PlayChanges/Libraries/LPlayChangesLibrary.h"

MPlayChangesTool::MPlayChangesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LPlayChangesLibrary::RegisterCommands(*this, Editor);
}

void MPlayChangesTool::Update()
{
    LPlayChangesLibrary::Update(Editor);
}
