#include "Editor/CommandBar/Tools/MCommandBarTool.h"

#include "Application/CommandBar/Widgets/WCommandBarWidget.h"
#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"

MCommandBarTool::MCommandBarTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Source(InEditor)
{
    FCommandDesc BarCommand("bar.open", "Search or Run");
    BarCommand.Category = "Edit";
    BarCommand.Description = "Opens the command bar, which finds assets, commands, settings, panels and entities.";
    BarCommand.Inputs.Add(FCommandInput::MakeOptional("search", "text", "What to search for, such as \"@Crate\""));
    BarCommand.Run = [this](const FCommandArguments& Arguments)
    {
        Open(Arguments.GetArgumentOr("search", ""));
        return FCommandResult();
    };
    RegisterCommand(MoveTemp(BarCommand));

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
