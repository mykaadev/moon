#include "MFlowTool.h"

#include "Library/FFlowCommands.h"

MFlowTool::MFlowTool(MEditorContext& Editor)
    : MEditorTool(Editor)
{
    for (FCommandDesc& Command : FFlowCommands::Make(Editor))
    {
        RegisterCommand(MoveTemp(Command));
    }
}
