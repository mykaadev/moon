#include "Developer/ConsoleVariables/MConsoleVariablesTool.h"

#include "Application/Data/FApplicationPanels.h"
#include "Commands/MCommands.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

void MConsoleVariablesTool::Initialize(MSession& Session)
{
    MSettings* const Settings = Session.FindSubsystem<MSettings>();
    Panels = Settings != nullptr ? Session.FindSubsystem<MUIPanelRegistry>() : nullptr;
    if (Panels == nullptr)
    {
        return;
    }
    FUIPanelDesc Variables(FApplicationPanels::ConsoleVariables, "Console Variables");
    Variables.Group = FUIPanelGroups::Debug;
    Variables.MenuOrder = 30;
    Variables.Icon = EUIIcon::Settings;
    Variables.DefaultDock = EUIDock::Bottom;
    Variables.bOpenByDefault = false;
    Variables.Draw = [this, Settings]()
    {
        Panel.Draw(*Settings);
    };
    Panels->Register(MoveTemp(Variables));
    Commands = Session.FindSubsystem<MCommands>();
    if (Commands != nullptr)
    {
        RegisterCommands(*Settings);
    }
}

void MConsoleVariablesTool::RegisterCommands(MSettings& Settings)
{
    FCommandDesc List("setting.list", "List Settings");
    List.Category = "Setting";
    List.Description = "Lists the settings of the project, the engine and the person: name, value, default, where the value comes from "
        "and what it does.";
    List.bReadsOnly = true;
    List.bAnswersList = true;
    List.Run = [&Settings](const MCommandArguments&)
    {
        return ListSettings(Settings);
    };
    Commands->Register(MoveTemp(List));

    FCommandDesc Set("setting.set", "Change Setting");
    Set.Category = "Setting";
    Set.Description = "Changes a setting until the program closes, as a line in the console does. No file changes.";
    Set.Inputs = {
        FCommandInput::MakeRequired("setting", "setting", "Its name, such as r.VSync"),
        FCommandInput::MakeRequired("value", "text", "The new value"),
    };
    Set.Run = [&Settings](const MCommandArguments& Arguments)
    {
        return SetSetting(Settings, Arguments);
    };
    Commands->Register(MoveTemp(Set));
}

TResult<FCommandResult> MConsoleVariablesTool::ListSettings(const MSettings& Settings)
{
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Name", "Value", "Default", "From", "Description"};
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        Table.Rows.Add({Setting.Name, Setting.Value, Setting.DefaultValue, FString(MSettings::GetLayerName(Setting.Source)),
            Setting.Description});
    }
    return Result;
}

TResult<FCommandResult> MConsoleVariablesTool::SetSetting(MSettings& Settings, const MCommandArguments& Arguments)
{
    const FString& Name = Arguments.GetArgument("setting");
    const TOptional<FSettingInfo> Setting = Settings.FindSetting(Name);
    if (!Setting.IsSet())
    {
        return MakeError("There is no setting '{}'.", Name);
    }
    ENGINE_RETURN_IF_ERROR(Settings.SetValue(Setting->Name, Arguments.GetArgument("value"), ESettingLayer::Console));
    return FCommandResult(FString::Format("{} = {}", Setting->Name, Settings.FindSetting(Setting->Name)->Value));
}

void MConsoleVariablesTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::ConsoleVariables);
        Panels = nullptr;
    }
    if (Commands != nullptr)
    {
        Commands->Unregister("setting.list");
        Commands->Unregister("setting.set");
        Commands = nullptr;
    }
}
