#include "BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.h"

#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutDraftsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Libraries/LBlockoutEditsLibrary.h"
#include "BlockoutEditor/BlockoutPanel/Tools/MBlockoutTool.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Types/DebugTypes.h"

MBlockoutMode::MBlockoutMode(IEditorContext& InEditor, FBlockoutPanelData& InData) : MEditorMode(InEditor, ModeId), Data(InData) {}

void MBlockoutMode::Leave()
{
    LBlockoutEditsLibrary::EndDrag(Data, Editor, false);
    Data.Draft = FBlockoutDraft();
    Data.Hover = FBlockoutParts();
    Data.Next.Reset();
    Data.Action = EBlockoutAction::Select;
}

void MBlockoutMode::Update()
{
    // Working on whole objects is what the gizmo is for, so then the button stays with the viewport
    const bool bOwn = Data.Action != EBlockoutAction::Select || Data.Part != EBlockoutPart::Object;
    if (bOwn && Editor.GetViewTool().IsEmpty())
    {
        Editor.SetViewTool(MBlockoutTool::ToolId);
    }
    else if (!bOwn && Editor.GetViewTool() == MBlockoutTool::ToolId)
    {
        Editor.SetViewTool(FName());
    }
}

bool MBlockoutMode::HandleViewInput(const FToolViewInput& Input)
{
    if (Editor.GetViewTool() != MBlockoutTool::ToolId || Editor.IsPlaying())
    {
        // What was pulled so far stays, as when the button is let go
        LBlockoutEditsLibrary::EndDrag(Data, Editor, false);
        return false;
    }
    if (Data.Action == EBlockoutAction::Shape || Data.Action == EBlockoutAction::Outline)
    {
        return LBlockoutDraftsLibrary::HandleInput(Data, Editor, Input);
    }
    if (Input.bOver && !Data.Selected.Faces.IsEmpty() && !Data.Drag.bOn)
    {
        // Over the picture, Delete takes the faces away, not their entity
        LUILibrary::HoldShortcut("Del");
        if (LUILibrary::IsShortcutPressed("Del"))
        {
            (void)Editor.RunCommand("blockout.deleteFaces");
            return true;
        }
    }
    return LBlockoutEditsLibrary::HandleInput(Data, Editor, Input);
}

void MBlockoutMode::AddViewShapes(TArray<FDebugShape>& Out) const
{
    if (!Editor.IsPlaying())
    {
        const FUIColors& Colors = LUILibrary::GetStyle().Colors;
        LBlockoutEditsLibrary::AddShapes(Data, Colors.Accent, Colors.Error, Out);
    }
}
