#include "UI/Libraries/LUIDeveloperLibrary.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Libraries/LCodeEditorLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "UI/Types/FUIPanels.h"
#include "UI/UIInspector/Libraries/LUIInspectorLibrary.h"
#include "UI/UIInspector/Tools/MUIInspectorTool.h"

void LUIDeveloperLibrary::Register(MRegistries& Registries)
{
    // The panel and the commands share the tool, so it lives as long as the last of them
    MUIPanelRegistry& Panels = Registries.GetRegistry<MUIPanelRegistry>();
    MSettingRegistry& Settings = Registries.GetRegistry<MSettingRegistry>();
    LCodeEditorLibrary::Register(Settings);
    const TSharedPtr<MUIInspectorTool> Tool = MakeShared<MUIInspectorTool>(Panels, Settings);

    FUIPanelDesc Panel = FUIPanelDesc(FUIPanels::Inspector, "UI Inspector");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.MenuOrder = 50;
    Panel.ToggleCommand = FString(InspectCommand);
    Panel.Icon = EUIIcon::MousePointer;
    Panel.DefaultDock = EUIDock::Floating;
    Panel.DefaultSize = FVector2(560.0f, 640.0f);
    Panel.Draw = [Tool]()
    {
        Tool->Draw();
    };
    Panels.Register(Panel);
    MCommandRegistry& Commands = Registries.GetRegistry<MCommandRegistry>();

    const FCommandInput At =
        FCommandInput::MakeOptional("at", "x,y", "A point of the window, in pixels; left out: open or close");
    const FCommandInput File =
        FCommandInput::MakeOptional("file", "path", "With --at: writes the description to this file");
    FCommandDesc Inspect = FCommandDesc(InspectCommand, "UI Inspector");
    Inspect.Category = "UI";
    Inspect.Description = "Opens or closes the UI inspector, which records every widget drawn while it is open.";
    Inspect.Inputs = {At, File};
    Inspect.Run = [Tool](const FCommandArguments& Arguments)
    {
        return Tool->RunInspect(Arguments);
    };
    Commands.Register(Inspect);

    FCommandDesc Pick = FCommandDesc("ui.pick", "Pick a Widget");
    Pick.Category = "UI";
    Pick.Description = "Opens the UI inspector and starts a pick: the widget under the mouse shows, a click picks it, Esc "
                       "ends the pick. Run again to end it.";
    Pick.Shortcut = "Ctrl Shift C";
    Pick.Run = [Tool](const FCommandArguments&)
    {
        return Tool->RunPick();
    };
    Commands.Register(Pick);

    FCommandDesc Code = FCommandDesc("ui.code", "Open Code");
    Code.Category = "UI";
    Code.Description = "Opens the line of the file that lays out the widget the open UI inspector shows, else the line of code "
                       "that drew it, in your code editor.";
    Code.Shortcut = "Ctrl Shift O";
    Code.Run = [Tool](const FCommandArguments&)
    {
        return Tool->RunCode();
    };
    Commands.Register(Code);

    const FCommandInput Token =
        FCommandInput::MakeOptional("token", "name", "The token, such as Accent; left out: reset every token");
    const FCommandInput Value =
        FCommandInput::MakeOptional("value", "text", "The new value, such as #FF66AA, 8, 6 or 3; left out: reset the token");
    FCommandDesc Style = FCommandDesc("ui.style", "Change a Style Token");
    Style.Category = "UI";
    Style.Description = "Changes a style token of the UI, such as Accent or FramePadding, until it is reset; the theme stays as it "
                        "is. With a token and no value, puts that token back; with neither, puts every token back.";
    Style.Inputs = {Token, Value};
    Style.Run = [Tool](const FCommandArguments& Arguments)
    {
        return Tool->RunStyle(Arguments);
    };
    Commands.Register(Style);
}
