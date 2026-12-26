#include "Application/DeveloperTools/Libraries/LDeveloperToolsLibrary.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Objects/MApplication.h"
    #include "Core/Commands/Types/FCommandArguments.h"
    #include "Core/Commands/Registries/MCommandRegistry.h"
    #include "Input/Subsystems/SInputSubsystem.h"
    #include "UI/Objects/MUIContext.h"
    #include "UI/Libraries/LUILibrary.h"

void LDeveloperToolsLibrary::Update(FDeveloperToolsData& Data, MApplication& Application)
{
    MUIContext& UI = Application.GetUI();
    if (Data.ToggleKey.IsSet() && Application.GetSubsystem<SInputSubsystem>().WasKeyPressed(Data.ToggleKey.GetValue()))
    {
        UI.SetPanelsVisible(!UI.ArePanelsVisible());
    }

    // The overlay runs command keys such as Ctrl Shift C
    if (!Data.ToggleKey.IsSet())
    {
        return;
    }
    MCommandRegistry& Commands = Application.GetRegistries().GetRegistry<MCommandRegistry>();
    if (const FCommandDesc* const Command = LUILibrary::FindPressedCommand(Commands))
    {
        const TResult<FCommandResult> Result = Commands.Run(Command->Id, FCommandArguments(), EChangeSource::Editor);
        if (Result.IsError())
        {
            LUILibrary::Notify(EUINotify::Warning, Result.GetError().Message);
        }
        else if (!Result.GetValue().Message.IsEmpty())
        {
            LUILibrary::Notify(EUINotify::Info, Result.GetValue().Message);
        }
    }
}

bool LDeveloperToolsLibrary::IsMenuBarShown(const FDeveloperToolsData& Data, MApplication& Application)
{
    return Data.ToggleKey.IsSet() && Application.GetUI().ArePanelsVisible();
}

#endif
