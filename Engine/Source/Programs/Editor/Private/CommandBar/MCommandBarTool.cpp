#include "CommandBar/MCommandBarTool.h"

#include "Application/MApplication.h"
#include "CommandBar/UI/SCommandBar.h"
#include "Commands/MCommands.h"
#include "MEditor.h"

MCommandBarTool::MCommandBarTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Source(InEditor)
{
    SCommandBar* const Bar = Editor.GetApplication().GetCommandBar();
    if (Bar == nullptr)
    {
        return;
    }
    Bar->AddSource(Source);
    Bar->SetSettingRows(false);
    Bar->SetInPlace(true);
    Bar->SetKeyUsed(false);
    Bar->SetCommands(&Editor.GetCommands(), [this](const FCommandDesc& Command)
    {
        return FString(Editor.IsPlaying() && Command.bUndoable ? FStringView("Not while the game plays: Stop first.") : FStringView());
    });
}

MCommandBarTool::~MCommandBarTool()
{
    if (SCommandBar* const Bar = Editor.GetApplication().GetCommandBar())
    {
        Bar->RemoveSource(Source);
        Bar->SetCommands(nullptr);
        Bar->SetSettingRows(true);
        Bar->SetInPlace(false);
        Bar->SetKeyUsed(true);
    }
}

void MCommandBarTool::Open(FStringView Query)
{
    if (SCommandBar* const Bar = Editor.GetApplication().GetCommandBar())
    {
        Bar->Open(Query);
    }
}

void MCommandBarTool::DrawField(float Width)
{
    if (SCommandBar* const Bar = Editor.GetApplication().GetCommandBar())
    {
        Bar->DrawField(Width);
    }
}
