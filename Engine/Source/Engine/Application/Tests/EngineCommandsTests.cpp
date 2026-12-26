#include "Application/Console/Libraries/LEngineCommandsLibrary.h"
#include "Application/Console/Objects/MConsole.h"
#include "Application/Types/FApplicationDesc.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("-Exec can end with the command that clears the console")
{
    const char* const Arguments[] = {"Game", "-Exec=help;clear"};
    FApplicationDesc Desc;
    Desc.CommandLine = FCommandLine::Parse(2, Arguments);
    MSettingRegistry Settings;
    MConsole Console(Settings);
    LEngineCommandsLibrary::RunStartCommands(Console, Desc);

    // Both commands ran: help printed, and clear took it away
    CHECK(Console.GetPrintCount() > 1);
    CHECK(Console.GetLines().IsEmpty());
}
