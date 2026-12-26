#include "Application/ConsoleVariables/Subsystems/SConsoleVariablesToolSubsystem.h"

#include "Application/Types/FApplicationPanels.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "World/Objects/MSession.h"

void SConsoleVariablesToolSubsystem::Initialize(MSession& Session)
{
    MSettingRegistry* const Settings = Session.FindSubsystem<MSettingRegistry>();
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
    Commands = Session.FindSubsystem<MCommandRegistry>();
    if (Commands != nullptr)
    {
        RegisterCommands(*Settings);
    }
}

void SConsoleVariablesToolSubsystem::RegisterCommands(MSettingRegistry& Settings)
{
    FCommandDesc List("setting.list", "List Settings");
    List.Category = "Setting";
    List.Description = "Lists the settings of the project, the engine and the person: name, value, default, where the value comes from "
        "and what it does.";
    List.bReadsOnly = true;
    List.bAnswersList = true;
    List.Run = [&Settings](const FCommandArguments&)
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
    Set.Run = [&Settings](const FCommandArguments& Arguments)
    {
        return SetSetting(Settings, Arguments);
    };
    Commands->Register(MoveTemp(Set));
}

TResult<FCommandResult> SConsoleVariablesToolSubsystem::ListSettings(const MSettingRegistry& Settings)
{
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Name", "Value", "Default", "From", "Description"};
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        Table.Rows.Add({Setting.Name, Setting.Value, Setting.DefaultValue, FString(MSettingRegistry::GetLayerName(Setting.Source)),
            Setting.Description});
    }
    return Result;
}

TResult<FCommandResult> SConsoleVariablesToolSubsystem::SetSetting(MSettingRegistry& Settings, const FCommandArguments& Arguments)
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

void SConsoleVariablesToolSubsystem::Deinitialize()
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
