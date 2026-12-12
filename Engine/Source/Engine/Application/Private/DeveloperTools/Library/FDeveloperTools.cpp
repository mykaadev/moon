#include "DeveloperTools/Library/FDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Commands/MCommandArguments.h"
    #include "Commands/MCommands.h"
    #include "Input/MInput.h"
    #include "UI/MUIContext.h"
    #include "UI/Widgets/SUI.h"

void FDeveloperTools::Update(FDeveloperToolsData& Data, MApplication& Application)
{
    MUIContext& UI = Application.GetUI();
    if (Data.ToggleKey.IsSet() && Application.GetSubsystem<MInput>().WasKeyPressed(Data.ToggleKey.GetValue()))
    {
        UI.SetPanelsVisible(!UI.ArePanelsVisible());
    }

    // The overlay runs the keys of commands, such as Ctrl Shift C for a UI pick; a program with docked tools runs its own
    if (!Data.ToggleKey.IsSet())
    {
        return;
    }
    MCommands& Commands = Application.GetRegistries().GetRegistry<MCommands>();
    if (const FCommandDesc* const Command = SUI::FindPressedCommand(Commands))
    {
        const TResult<FCommandResult> Result = Commands.Run(Command->Id, MCommandArguments(), EChangeSource::Editor);
        if (Result.IsError())
        {
            SUI::Notify(EUINotify::Warning, Result.GetError().Message);
        }
        else if (!Result.GetValue().Message.IsEmpty())
        {
            SUI::Notify(EUINotify::Info, Result.GetValue().Message);
        }
    }
}

bool FDeveloperTools::IsMenuBarShown(const FDeveloperToolsData& Data, MApplication& Application)
{
    return Data.ToggleKey.IsSet() && Application.GetUI().ArePanelsVisible();
}

#endif
