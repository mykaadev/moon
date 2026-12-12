#include "Developer/FUIDeveloper.h"

#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "Developer/UIInspector/Library/FUIInspector.h"
#include "Developer/UIInspector/MUIInspectorTool.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/Data/FUIPanels.h"
#include "UI/MUIPanelRegistry.h"

void FUIDeveloper::Register(MRegistries& Registries)
{
    // The panel and the commands share the tool, so it lives as long as the last of them
    MUIPanelRegistry& Panels = Registries.GetRegistry<MUIPanelRegistry>();
    const TSetting<FString> CodeEditor = Registries.GetRegistry<MSettings>().Register<FString>(
        {
            .Name = FString(FUIInspector::CodeEditorSetting),
            .Description = "The code editor that opens a widget's line of code: a command line where {File} and {Line} stand for the line",
            .Section = "Appearance",
            .bPreference = true,
        },
        FString("code --goto {File}:{Line}"));
    const TSharedPtr<MUIInspectorTool> Tool = MakeShared<MUIInspectorTool>(Panels, CodeEditor);

    Panels.Register({
        .Id = FUIPanels::Inspector,
        .Title = "UI Inspector",
        .Group = FUIPanelGroups::Debug,
        .MenuOrder = 50,
        .ToggleCommand = FString(InspectCommand),
        .Icon = EUIIcon::MousePointer,
        .DefaultDock = EUIDock::Floating,
        .DefaultSize = {560.0f, 640.0f},
        .Draw = [Tool]()
    {
        Tool->Draw();
    },
    });
    MCommands& Commands = Registries.GetRegistry<MCommands>();
    Commands.Register({
        .Id = FString(InspectCommand),
        .Title = "UI Inspector",
        .Category = "UI",
        .Description = "Opens or closes the UI inspector, which records every widget drawn while it is open. With --at, "
                       "picks the widget at that point in the last frame and describes it and every container that holds it.",
        .Inputs =
            {
                {.Name = "at", .Type = "x,y", .Description = "A point of the window, in pixels; left out: open or close"},
                {.Name = "file", .Type = "path", .Description = "With --at: writes the description to this file"},
            },
        .Run = [Tool](const MCommandArguments& Arguments)
    {
        return Tool->RunInspect(Arguments);
    },
    });
    Commands.Register({
        .Id = "ui.pick",
        .Title = "Pick a Widget",
        .Category = "UI",
        .Description = "Opens the UI inspector and starts a pick: the widget under the mouse shows, a click picks it, Esc "
                       "ends the pick. Run again to end it.",
        .Shortcut = "Ctrl Shift C",
        .Run = [Tool](const MCommandArguments&)
    {
        return Tool->RunPick();
    },
    });
    Commands.Register({
        .Id = "ui.code",
        .Title = "Open Code",
        .Category = "UI",
        .Description = "Opens the line of the file that lays out the widget the open UI inspector shows, else the line of code "
                       "that drew it, in the code editor that the setting ui.CodeEditor names.",
        .Shortcut = "Ctrl Shift O",
        .Run = [Tool](const MCommandArguments&)
    {
        return Tool->RunCode();
    },
    });
    Commands.Register({
        .Id = "ui.style",
        .Title = "Change a Style Token",
        .Category = "UI",
        .Description = "Changes a style token of the UI, such as Accent or FramePadding, until it is reset; the theme stays as it "
                       "is. With a token and no value, puts that token back; with neither, puts every token back.",
        .Inputs =
            {
                {.Name = "token", .Type = "name", .Description = "The token, such as Accent; left out: reset every token"},
                {.Name = "value", .Type = "text", .Description = "The new value, such as #FF66AA, 8, 6 or 3; left out: reset the token"},
            },
        .Run = [Tool](const MCommandArguments& Arguments)
    {
        return Tool->RunStyle(Arguments);
    },
    });
}
