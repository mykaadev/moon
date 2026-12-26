#include "FlowEditor/Tools/MFlowTool.h"

#include "FlowEditor/Libraries/LFlowCommandsLibrary.h"

MFlowTool::MFlowTool(IEditorContext& Editor)
    : MEditorTool(Editor)
{
    for (FCommandDesc& Command : LFlowCommandsLibrary::Make(Editor))
    {
        RegisterCommand(MoveTemp(Command));
    }
}
