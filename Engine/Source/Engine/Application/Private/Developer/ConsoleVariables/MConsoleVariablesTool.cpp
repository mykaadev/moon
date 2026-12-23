#include "Developer/ConsoleVariables/MConsoleVariablesTool.h"

#include "Application/Data/FApplicationPanels.h"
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
}

void MConsoleVariablesTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::ConsoleVariables);
        Panels = nullptr;
    }
}
