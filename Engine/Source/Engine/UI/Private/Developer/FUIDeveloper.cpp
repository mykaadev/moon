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
    FSettingDesc CodeEditorDesc;
    CodeEditorDesc.Name = FString(FUIInspector::CodeEditorSetting);
    CodeEditorDesc.Description = "The code editor that opens a widget's line of code: a command line where {File} and {Line} stand for the line";
    CodeEditorDesc.Section = "Appearance";
    CodeEditorDesc.bPreference = true;
    const TSetting<FString> CodeEditor = Registries.GetRegistry<MSettings>().Register<FString>(CodeEditorDesc, FString("code --goto {File}:{Line}"));
    const TSharedPtr<MUIInspectorTool> Tool = MakeShared<MUIInspectorTool>(Panels, CodeEditor);

    FUIPanelDesc Panel{};
    Panel.Id = FUIPanels::Inspector;
    Panel.Title = "UI Inspector";
    Panel.Group = FUIPanelGroups::Debug;
    Panel.MenuOrder = 50;
    Panel.ToggleCommand = FString(InspectCommand);
    Panel.Icon = EUIIcon::MousePointer;
    Panel.DefaultDock = EUIDock::Floating;
    Panel.DefaultSize = {560.0f, 640.0f};
    Panel.Draw = [Tool]()
    {
        Tool->Draw();
    };
    Panels.Register(Panel);
    MCommands& Commands = Registries.GetRegistry<MCommands>();

    FCommandInput At;
    At.Name = "at";
    At.Type = "x,y";
    At.Description = "A point of the window, in pixels; left out: open or close";
    FCommandInput File;
    File.Name = "file";
    File.Type = "path";
    File.Description = "With --at: writes the description to this file";
    FCommandDesc Inspect;
    Inspect.Id = FString(InspectCommand);
    Inspect.Title = "UI Inspector";
    Inspect.Category = "UI";
    Inspect.Description = "Opens or closes the UI inspector, which records every widget drawn while it is open. With --at, "
                          "picks the widget at that point in the last frame and describes it and every container that holds it.";
    Inspect.Inputs = {At, File};
    Inspect.Run = [Tool](const MCommandArguments& Arguments)
    {
        return Tool->RunInspect(Arguments);
    };
    Commands.Register(Inspect);

    FCommandDesc Pick;
    Pick.Id = "ui.pick";
    Pick.Title = "Pick a Widget";
    Pick.Category = "UI";
    Pick.Description = "Opens the UI inspector and starts a pick: the widget under the mouse shows, a click picks it, Esc "
                       "ends the pick. Run again to end it.";
    Pick.Shortcut = "Ctrl Shift C";
    Pick.Run = [Tool](const MCommandArguments&)
    {
        return Tool->RunPick();
    };
    Commands.Register(Pick);

    FCommandDesc Code;
    Code.Id = "ui.code";
    Code.Title = "Open Code";
    Code.Category = "UI";
    Code.Description = "Opens the line of the file that lays out the widget the open UI inspector shows, else the line of code "
                       "that drew it, in the code editor that the setting ui.CodeEditor names.";
    Code.Shortcut = "Ctrl Shift O";
    Code.Run = [Tool](const MCommandArguments&)
    {
        return Tool->RunCode();
    };
    Commands.Register(Code);

    FCommandInput Token;
    Token.Name = "token";
    Token.Type = "name";
    Token.Description = "The token, such as Accent; left out: reset every token";
    FCommandInput Value;
    Value.Name = "value";
    Value.Type = "text";
    Value.Description = "The new value, such as #FF66AA, 8, 6 or 3; left out: reset the token";
    FCommandDesc Style;
    Style.Id = "ui.style";
    Style.Title = "Change a Style Token";
    Style.Category = "UI";
    Style.Description = "Changes a style token of the UI, such as Accent or FramePadding, until it is reset; the theme stays as it "
                        "is. With a token and no value, puts that token back; with neither, puts every token back.";
    Style.Inputs = {Token, Value};
    Style.Run = [Tool](const MCommandArguments& Arguments)
    {
        return Tool->RunStyle(Arguments);
    };
    Commands.Register(Style);
}
