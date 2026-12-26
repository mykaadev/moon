#include "Editor/CommandBar/Tools/MCommandBarTool.h"

#include "Application/CommandBar/Widgets/WCommandBarWidget.h"
#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Editor/Objects/MEditor.h"

MCommandBarTool::MCommandBarTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Source(InEditor)
{
    WCommandBarWidget* const Bar = Editor.GetApplication().GetCommandBar();
    if (Bar == nullptr)
    {
        return;
    }
    Bar->AddSource(Source);
    Bar->SetSettingRows(false);
    Bar->SetInPlace(true);
    Bar->SetKeyUsed(false);
    Bar->SetCommands(&Editor.GetCommands());
}

MCommandBarTool::~MCommandBarTool()
{
    if (WCommandBarWidget* const Bar = Editor.GetApplication().GetCommandBar())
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
    if (WCommandBarWidget* const Bar = Editor.GetApplication().GetCommandBar())
    {
        Bar->Open(Query);
    }
}

void MCommandBarTool::DrawField(float Width)
{
    if (WCommandBarWidget* const Bar = Editor.GetApplication().GetCommandBar())
    {
        Bar->DrawField(Width);
    }
}
