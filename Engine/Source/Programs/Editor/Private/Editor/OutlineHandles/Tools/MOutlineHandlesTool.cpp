#include "Editor/OutlineHandles/Tools/MOutlineHandlesTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/OutlineHandles/Libraries/LOutlineHandlesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Types/DebugTypes.h"

MOutlineHandlesTool::MOutlineHandlesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
}

bool MOutlineHandlesTool::HandleViewInput(const FToolViewInput& Input)
{
    return LOutlineHandlesLibrary::HandleInput(Data, Editor, Input);
}

void MOutlineHandlesTool::AddViewShapes(TArray<FDebugShape>& Out) const
{
    LOutlineHandlesLibrary::AddShapes(Data, Editor, LUILibrary::GetStyle().Colors.Accent, Out);
}
